#include "ARFloor.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <future>
#include <system_error>
#if defined(CQ_FLOOR_TUNING)
    #include <cstdio>
#endif

#if defined(__linux__)
#include <sys/resource.h>
#elif defined(__APPLE__)
#include <pthread.h>
#include <pthread/qos.h>
#endif

namespace Conqueror::ARCore
{
    namespace
    {
        constexpr int kSide = 320;            // cells: 19 m
        constexpr float kCell = FloorFinder::kCell;
        constexpr int kLevels = 48;           // heights looked at
        constexpr float kStep = 0.05f;        // m between them
#if !defined(CQ_FLOOR_WINDOW)
    #define CQ_FLOOR_WINDOW 4
#endif
        constexpr int kWindow = CQ_FLOOR_WINDOW;            // pixels to each side of a compared patch
        constexpr size_t kPictures = 28;

        // The picture of one place, in two sizes
        struct View
        {
            GreyPicture Full, Half;
            float Sharpness = 0.0f;
        };

        GreyPicture Halve(const GreyPicture& p)
        {
            GreyPicture h = p;
            h.Width = p.Width / 2;
            h.Height = p.Height / 2;
            h.FocalX *= 0.5f;
            h.FocalY *= 0.5f;
            h.CenterX = p.CenterX * 0.5f - 0.25f;
            h.CenterY = p.CenterY * 0.5f - 0.25f;
            h.Pixels.resize((size_t)h.Width * h.Height);
            for (int y = 0; y < h.Height; ++y)
            {
                const uint8_t* a = &p.Pixels[(size_t)(y * 2) * p.Width];
                const uint8_t* b = a + p.Width;
                for (int x = 0; x < h.Width; ++x)
                    h.Pixels[(size_t)y * h.Width + x] = (uint8_t)((a[x * 2] + a[x * 2 + 1] + b[x * 2] + b[x * 2 + 1] + 2) >> 2);
            }
            return h;
        }

        float SharpnessOf(const GreyPicture& p)
        {
            int64_t sum = 0;
            for (int y = 1; y < p.Height; y += 2)
                for (int x = 1; x < p.Width; x += 2)
                {
                    const uint8_t* at = &p.Pixels[(size_t)y * p.Width + x];
                    sum += std::abs(at[0] - at[-1]) + std::abs(at[0] - at[-p.Width]);
                }
            return (float)sum / (float)std::max(p.Width * p.Height / 4, 1);
        }

        // Sums over a square window around every pixel (0 at the rim where the window does not fit)
        void BoxSum(const std::vector<int32_t>& in, int w, int h, std::vector<int32_t>& out, std::vector<int32_t>& column)
        {
            constexpr int r = kWindow;
            column.assign((size_t)w, 0);
            std::fill(out.begin(), out.end(), 0);
            for (int y = 0; y < h; ++y)
            {
                const int32_t* add = &in[(size_t)y * w];
                if (y > 2 * r)
                {
                    const int32_t* sub = &in[(size_t)(y - 2 * r - 1) * w];
                    for (int x = 0; x < w; ++x)
                        column[(size_t)x] += add[x] - sub[x];
                }
                else
                    for (int x = 0; x < w; ++x)
                        column[(size_t)x] += add[x];
                if (y < 2 * r)
                    continue;
                int32_t* to = &out[(size_t)(y - r) * w];
                int32_t sum = 0;
                for (int x = 0; x < 2 * r; ++x)
                    sum += column[(size_t)x];
                for (int x = r; x < w - r; ++x)
                {
                    sum += column[(size_t)(x + r)];
                    to[x] = sum;
                    sum -= column[(size_t)(x - r)];
                }
            }
        }

        // Compares picture b, laid onto a horizontal plane, with picture a
        class Sweep
        {
        public:
            Sweep(const GreyPicture& a, const GreyPicture& b) : m_A(a), m_B(b)
            {
                const size_t n = (size_t)a.Width * a.Height;
                m_Plain.resize(n);
                m_Product.resize(n);
                m_SumA.resize(n);
                m_SumAA.resize(n);
                for (size_t i = 0; i < n; ++i)
                {
                    m_Plain[i] = a.Pixels[i];
                    m_Product[i] = m_Plain[i] * m_Plain[i];
                }
                BoxSum(m_Plain, a.Width, a.Height, m_SumA, m_Column);
                BoxSum(m_Product, a.Width, a.Height, m_SumAA, m_Column);
            }

            float TextureA(size_t i) const
            {
                const float n = (float)kCount, mean = (float)m_SumA[i] / n;
                return std::sqrt(std::max((float)m_SumAA[i] / n - mean * mean, 0.0f));
            }

            // Where does a pixel of a, if it shows a point of this height, lie in b?
            glm::mat3 Homography(float height) const
            {
                const glm::mat3 relative = m_B.Rotation * glm::transpose(m_A.Rotation);
                const glm::vec3 offset = m_B.Rotation * (m_A.Position - m_B.Position);
                const glm::vec3 up = m_A.Rotation * glm::vec3(0.0f, 1.0f, 0.0f);
                const float distance = height - m_A.Position.y;     // up . X = distance for the points of the plane, in a's axes
                const glm::mat3 h = relative + glm::outerProduct(offset, up) * (1.0f / distance);
                const glm::mat3 ka(1.0f / m_A.FocalX, 0.0f, 0.0f, 0.0f, 1.0f / m_A.FocalY, 0.0f, -m_A.CenterX / m_A.FocalX, -m_A.CenterY / m_A.FocalY, 1.0f);
                const glm::mat3 kb(m_B.FocalX, 0.0f, 0.0f, 0.0f, m_B.FocalY, 0.0f, m_B.CenterX, m_B.CenterY, 1.0f);
                return kb * h * ka;
            }

            // How alike the patches are, -1..1; -2: nothing can be said there. rows = 2: only every second row is looked at, the others keep what they had.
            // All in one pass from top to bottom, with the sums of the window's columns: a phone does this for every picture
            void Compare(float height, std::vector<float>& score, int rows = 1)
            {
                constexpr int r = kWindow, side = 2 * r + 1;
                const int w = m_A.Width, h = m_A.Height;
                const glm::mat3 H = Homography(height);
                const uint8_t* const pixels = m_B.Pixels.data();
                const float limitX = (float)(m_B.Width - 1) - 0.01f, limitY = (float)(m_B.Height - 1) - 0.01f;
                // Only the pixels below the horizon meet the plane
                const glm::vec3 down = m_A.Rotation * glm::vec3(0.0f, -1.0f, 0.0f);
                score.assign((size_t)w * h, -2.0f);
                m_Ring.assign((size_t)w * side, 0);
                m_RingValid.assign((size_t)w * side, 0);
                for (std::vector<int32_t>* sums : { &m_Valid, &m_B1, &m_BB, &m_AB })
                    sums->assign((size_t)w, 0);
                for (std::vector<int32_t>* sums : { &m_RowValid, &m_RowB, &m_RowBB, &m_RowAB })
                    sums->resize((size_t)w);
                int32_t* const valid = m_Valid.data();
                int32_t* const sumB = m_B1.data();
                int32_t* const sumBB = m_BB.data();
                int32_t* const sumAB = m_AB.data();
                int any = 0;                    // rows of the window with a pixel that meets both pictures
                std::array<uint8_t, (size_t)side> filled{};
                for (int y = 0; y < h; ++y)
                {
                    int32_t* const row = &m_Ring[(size_t)(y % side) * w];
                    int32_t* const rowValid = &m_RingValid[(size_t)(y % side) * w];
                    // The row that leaves the window
                    if (y >= side && filled[(size_t)(y % side)])
                    {
                        const int32_t* const plain = &m_Plain[(size_t)(y - side) * w];
                        for (int x = 0; x < w; ++x)
                        {
                            valid[x] -= rowValid[x];
                            sumB[x] -= row[x];
                            sumBB[x] -= row[x] * row[x];
                            sumAB[x] -= row[x] * plain[x];
                        }
                        --any;
                    }
                    // The part of the row that meets the plane and the other picture
                    glm::vec3 q = H * glm::vec3(0.0f, (float)y, 1.0f);
                    const glm::vec3 step = H[0];
                    const float below = down.y * (((float)y - m_A.CenterY) / m_A.FocalY) + down.z - down.x * m_A.CenterX / m_A.FocalX, along = down.x / m_A.FocalX;
                    bool some = false;
                    for (int x = 0; x < w; ++x, q += step)
                    {
                        row[x] = 0;
                        rowValid[x] = 0;
                        if (q.z <= 0.02f || below + along * (float)x < 0.09f)
                            continue;
                        const float inverse = 1.0f / q.z, u = q.x * inverse, v = q.y * inverse;
                        if (!(u >= 0.0f && v >= 0.0f && u < limitX && v < limitY))
                            continue;
                        const int iu = (int)u, iv = (int)v, fu = (int)((u - (float)iu) * 256.0f), fv = (int)((v - (float)iv) * 256.0f);
                        const uint8_t* p = pixels + (size_t)iv * m_B.Width + iu;
                        const int top = p[0] * (256 - fu) + p[1] * fu, low = p[m_B.Width] * (256 - fu) + p[m_B.Width + 1] * fu;
                        row[x] = (top * (256 - fv) + low * fv + 32768) >> 16;
                        rowValid[x] = 1;
                        some = true;
                    }
                    filled[(size_t)(y % side)] = some ? 1 : 0;
                    if (some)
                    {
                        const int32_t* const plain = &m_Plain[(size_t)y * w];
                        for (int x = 0; x < w; ++x)
                        {
                            valid[x] += rowValid[x];
                            sumB[x] += row[x];
                            sumBB[x] += row[x] * row[x];
                            sumAB[x] += row[x] * plain[x];
                        }
                        ++any;
                    }
                    const int middle = y - r;
                    if (any < side || middle % rows != 0)
                        continue;
                    Across(m_Valid, m_RowValid);
                    Across(m_B1, m_RowB);
                    Across(m_BB, m_RowBB);
                    Across(m_AB, m_RowAB);
                    const size_t at = (size_t)middle * w;
                    float* const out = &score[at];
                    const int32_t* const sumA = &m_SumA[at];
                    const int32_t* const sumAA = &m_SumAA[at];
                    constexpr float inverse = 1.0f / (float)kCount;
                    for (int x = r; x < w - r; ++x)
                    {
                        const float ma = (float)sumA[x] * inverse, mb = (float)m_RowB[(size_t)x] * inverse;
                        const float va = (float)sumAA[x] * inverse - ma * ma, vb = (float)m_RowBB[(size_t)x] * inverse - mb * mb;
                        const float alike = ((float)m_RowAB[(size_t)x] * inverse - ma * mb) / std::sqrt((va > 1.0f ? va : 1.0f) * (vb > 1.0f ? vb : 1.0f));
                        out[x] = m_RowValid[(size_t)x] == kCount ? alike : -2.0f;
                    }
                }
            }

        private:
            // The sums of the window's columns -> those of the window, for the pixels where it fits into the row
            static void Across(const std::vector<int32_t>& columns, std::vector<int32_t>& out)
            {
                static_assert(kWindow == 4);
                const int w = (int)columns.size();
                const int32_t* const c = columns.data();
                int32_t* const to = out.data();
                for (int x = 4; x < w - 4; ++x)
                    to[x] = c[x - 4] + c[x - 3] + c[x - 2] + c[x - 1] + c[x] + c[x + 1] + c[x + 2] + c[x + 3] + c[x + 4];
            }

            static constexpr int kCount = (2 * kWindow + 1) * (2 * kWindow + 1);
            const GreyPicture& m_A;
            const GreyPicture& m_B;
            std::vector<int32_t> m_Plain, m_Product, m_SumA, m_SumAA, m_Column, m_Ring, m_RingValid, m_Valid, m_B1, m_BB, m_AB, m_RowValid, m_RowB, m_RowBB, m_RowAB;
        };

        struct Cell
        {
            uint16_t Yes = 0, No = 0;   // pictures that agree with the floor here / that show something else
        };

        float Setting(const char* name, float value)
        {
#if defined(CQ_FLOOR_TUNING)
            if (const char* text = std::getenv(name))
                return (float)std::atof(text);
#endif
            (void)name;
            return value;
        }
    }

    namespace
    {
        // Grey levels: a patch with less says nothing
        const float kTexture = Setting("TEXTURE", 2.6f);
    }

    // What the search works on; only its own thread touches it while it runs
    struct FloorFinder::State
    {
        std::deque<std::shared_ptr<const View>> Views;
        std::vector<Cell> Cells = std::vector<Cell>((size_t)kSide * kSide);
        std::vector<uint8_t> Volume = std::vector<uint8_t>((size_t)kLevels * kSide * kSide);   // how often each height was seen above each cell
        std::vector<uint8_t> Been = std::vector<uint8_t>((size_t)kSide * kSide);               // the device was above this cell
        bool Placed = false;
        glm::vec2 Origin{ 0.0f };      // of the cells (world x, z)
        float Lowest = 0.0f;           // the height of level 0
        Result Found;
        float Usual = 0.0f;            // the usual sharpness of a picture
        int LowX = kSide, HighX = -1, LowZ = kSide, HighZ = -1;   // the cells of the volume in use
        int Swept = 0;
        bool Told = false;             // planes and feature points measure the floor's height
        float Trust = 0.0f;            // how much has been measured of the floor's height

        std::future<void> Work;
        glm::vec3 LastPosition{ 0.0f };
        glm::mat3 LastRotation{ 1.0f };
        double Cost = 0.0;           // how long the last picture took (s)
        int Quiet = 0;               // pictures in a row that have changed nothing
        double LastTime = -1e9;

        int CellAt(float x, float z) const
        {
            const int cx = (int)std::floor((x - Origin.x) / kCell), cz = (int)std::floor((z - Origin.y) / kCell);
            return cx < 0 || cz < 0 || cx >= kSide || cz >= kSide ? -1 : cz * kSide + cx;
        }
        void Place(const glm::vec3& camera);
        void Search(std::shared_ptr<View> view, bool guessed, float guess);
        void SweepHeights(const View& a, const View& b);
        bool FindHeight(float& height) const;
        void SweepFloor(const View& a, const View& b);
        void BuildResult(const glm::vec3& camera);
    };

    // The cells lie around the device; when it walks far away they move along
    void FloorFinder::State::Place(const glm::vec3& camera)
    {
        const float half = kSide * kCell * 0.5f;
        const glm::vec2 at(camera.x, camera.z);
        if (Placed && std::max(std::abs(at.x - Origin.x - half), std::abs(at.y - Origin.y - half)) < half * 0.5f)
            return;
        const glm::vec2 origin = glm::floor((at - half) / kCell) * kCell;
        if (Placed)
        {
            const int dx = (int)std::lround((origin.x - Origin.x) / kCell), dz = (int)std::lround((origin.y - Origin.y) / kCell);
            const auto move = [dx, dz](auto& cells, size_t offset) {
                auto old = std::vector(cells.begin() + (std::ptrdiff_t)offset, cells.begin() + (std::ptrdiff_t)(offset + (size_t)kSide * kSide));
                for (int z = 0; z < kSide; ++z)
                    for (int x = 0; x < kSide; ++x)
                    {
                        const int ox = x + dx, oz = z + dz;
                        cells[offset + (size_t)z * kSide + x] = ox >= 0 && oz >= 0 && ox < kSide && oz < kSide ? old[(size_t)oz * kSide + ox] : typename std::decay_t<decltype(cells)>::value_type{};
                    }
            };
            move(Cells, 0);
            move(Been, 0);
            for (int level = 0; level < kLevels; ++level)
                move(Volume, (size_t)level * kSide * kSide);
            LowX = LowZ = 0;
            HighX = HighZ = kSide - 1;
        }
        else
            Lowest = camera.y - 0.25f - kLevels * kStep;
        Origin = origin;
        Placed = true;
    }

    // At which height do the places of the picture lie? Every height is tried
    void FloorFinder::State::SweepHeights(const View& a, const View& b)
    {
        const GreyPicture& p = a.Half;
        Sweep sweep(p, b.Half);
        const int top = std::min(kLevels - 1, (int)((std::min(a.Half.Position.y, b.Half.Position.y) - 0.3f - Lowest) / kStep));
        std::vector<std::vector<float>> scores((size_t)std::max(top + 1, 0));
        const int low = std::max(0, (int)((p.Position.y - 2.3f - Lowest) / kStep));     // nobody holds it higher above the floor
        for (int l = low; l <= top; ++l)
            sweep.Compare(Lowest + (float)l * kStep, scores[(size_t)l]);
        const glm::mat3 toWorld = glm::transpose(p.Rotation);
        std::vector<glm::mat3> places;
        for (int l = 0; l <= top; ++l)
            places.push_back(sweep.Homography(Lowest + (float)l * kStep));
        const auto apart = [&places](int l, int m, int x, int y) {
            const glm::vec3 at((float)x, (float)y, 1.0f), a = places[(size_t)l] * at, b = places[(size_t)m] * at;
            return glm::distance(glm::vec2(a) / a.z, glm::vec2(b) / b.z);
        };
        const float clear = Setting("CLEAR", 1.0f), steep = Setting("STEEP", 0.25f);
        // Blocks of the picture vote, not single patches: on a plain carpet one patch fits many heights almost equally well, a hundred together do not
        constexpr int kBlock = 12, kHop = 6;
        const float fits = Setting("FITS", 0.72f), lead = Setting("LEAD", 0.05f);
        std::array<double, kLevels> sum;
        for (int by = kWindow; by + kBlock <= p.Height - kWindow; by += kHop)
            for (int bx = kWindow; bx + kBlock <= p.Width - kWindow; bx += kHop)
            {
                const int cx = bx + kBlock / 2, cy = by + kBlock / 2;
                const glm::vec3 middle = toWorld * glm::vec3(((float)cx - p.CenterX) / p.FocalX, ((float)cy - p.CenterY) / p.FocalY, 1.0f);
                // Nearly level with the device: a pixel more or less is a metre there
                if (-middle.y < steep * glm::length(middle))
                    continue;
                sum.fill(0.0);
                int count = 0, lost = 0;
                for (int y = by; y < by + kBlock; ++y)
                    for (int x = bx; x < bx + kBlock; ++x)
                    {
                        const size_t i = (size_t)y * p.Width + x;
                        if (sweep.TextureA(i) < kTexture)
                            continue;
                        bool whole = true;
                        for (int l = low; l <= top; ++l)
                            whole = whole && scores[(size_t)l][i] > -1.5f;
                        if (!whole)
                        {
                            ++lost;
                            continue;
                        }
                        ++count;
                        for (int l = low; l <= top; ++l)
                            sum[(size_t)l] += scores[(size_t)l][i];
                    }
                if (count < kBlock * kBlock / 4 || lost > count)
                    continue;
                int at = low;
                for (int l = low; l <= top; ++l)
                    if (sum[(size_t)l] > sum[(size_t)at])
                        at = l;
                if (at >= top - 1 || at <= low || sum[(size_t)at] < fits * count)     // the best of what was tried is the highest: it lies higher still
                    continue;
                double other = -1e9;
                for (int l = low; l <= top; ++l)
                    if (std::abs(l - at) > 3)
                        other = std::max(other, sum[(size_t)l]);
                if (sum[(size_t)at] < other + lead * count || apart(at, at >= 2 ? at - 2 : at + 2, cx, cy) < clear)
                    continue;
                for (int y = by + 1; y < by + kBlock; y += 3)
                    for (int x = bx + 1; x < bx + kBlock; x += 3)
                    {
                        const glm::vec3 d = toWorld * glm::vec3(((float)x - p.CenterX) / p.FocalX, ((float)y - p.CenterY) / p.FocalY, 1.0f);
                        const glm::vec3 hit = p.Position + d * ((Lowest + (float)at * kStep - p.Position.y) / d.y);
                        if (const int cell = CellAt(hit.x, hit.z); cell >= 0)
                        {
                            uint8_t& votes = Volume[(size_t)at * kSide * kSide + (size_t)cell];
                            votes = (uint8_t)std::min(votes + 1, 255);
                            LowX = std::min(LowX, cell % kSide);
                            HighX = std::max(HighX, cell % kSide);
                            LowZ = std::min(LowZ, cell / kSide);
                            HighZ = std::max(HighZ, cell / kSide);
                        }
                    }
            }
        ++Swept;
    }

    // The lowest height at which a piece of a surface was seen
    bool FloorFinder::State::FindHeight(float& height) const
    {
        const float need = Setting("NEED", 0.2f), share = Setting("HILL", 0.25f);    // m2
        const int around = (int)Setting("AROUND", 10.0f);
        // One height for each cell, the one seen there most often, and only where the cells around it say the same: a horizontal surface. The places of a wall
        // lie at every height, one behind the other
        std::vector<int8_t> top((size_t)kSide * kSide, -1);
        for (int z = LowZ; z <= HighZ; ++z)
            for (int x = LowX; x <= HighX; ++x)
            {
                const size_t c = (size_t)z * kSide + x;
                // The device's idea of its own movement is a little wrong in every pair of pictures, the heights scatter by a few centimetres
                int most = 5;
                constexpr size_t kLayer = (size_t)kSide * kSide;
                for (int l = 2; l + 2 < kLevels; ++l)
                {
                    const size_t at = (size_t)l * kLayer + c;
                    const int votes = 3 * Volume[at] + 2 * (Volume[at - kLayer] + Volume[at + kLayer]) + Volume[at - 2 * kLayer] + Volume[at + 2 * kLayer];
                    if (votes > most)
                    {
                        most = votes;
                        top[c] = (int8_t)l;
                    }
                }
            }
        std::array<float, kLevels> area{};
        for (int z = std::max(LowZ, 2); z <= std::min(HighZ, kSide - 3); ++z)
            for (int x = std::max(LowX, 2); x <= std::min(HighX, kSide - 3); ++x)
            {
                const int l = top[(size_t)z * kSide + x];
                if (l < 0)
                    continue;
                int same = 0;
                for (int dz = -2; dz <= 2; ++dz)
                    for (int dx = -2; dx <= 2; ++dx)
                    {
                        const int o = top[(size_t)(z + dz) * kSide + x + dx];
                        same += o >= 0 && std::abs(o - l) <= 2 ? 1 : 0;
                    }
                if (same >= around)
                    area[(size_t)l] += kCell * kCell;
            }
#if defined(CQ_FLOOR_TUNING)
        if (std::getenv("LEVELS") && Swept % 4 == 0)
        {
            std::printf("swept %d:", Swept);
            for (int l = 0; l < kLevels; ++l)
                std::printf(" %.2f:%.2f", Lowest + (float)l * kStep, area[(size_t)l]);
            std::printf("\n");
        }
#endif
        // A surface is a hill among the heights: what was compared wrongly is spread over all of them
        std::array<float, kLevels> hill{};
        float highest = 0.0f;
        for (int l = 0; l < kLevels; ++l)
        {
            hill[(size_t)l] = area[(size_t)l] + 0.5f * ((l > 0 ? area[(size_t)l - 1] : 0.0f) + (l + 1 < kLevels ? area[(size_t)l + 1] : 0.0f));
            highest = std::max(highest, hill[(size_t)l]);
        }
        for (int l = 1; l + 1 < kLevels; ++l)
        {
            const float here = hill[(size_t)l];
            if (here < need || here < share * highest)
                continue;
            int at = l;
            for (int m = l; m < std::min(l + 5, kLevels - 1); ++m)
                if (hill[(size_t)m] > hill[(size_t)at])
                    at = m;
            if (at == l + 4 && at + 1 < kLevels - 1 && hill[(size_t)at + 1] > hill[(size_t)at])
                continue;     // still going up
            float sum = 0.0f, weight = 0.0f;
            for (int m = at - 1; m <= at + 1; ++m)
            {
                sum += area[(size_t)m] * (Lowest + (float)m * kStep);
                weight += area[(size_t)m];
            }
            height = sum / weight;
            return true;
        }
        return false;
    }

    // Which places of the picture lie on the floor?
    void FloorFinder::State::SweepFloor(const View& a, const View& b)
    {
        const GreyPicture& p = a.Full;
        const glm::mat3 toWorld = glm::transpose(p.Rotation);
        // The device's idea of how it moved between the two pictures is a little wrong; for this pair the floor then seems to lie somewhat higher or lower.
        // At which height do the places known as floor (at first: all) agree best?
        const float known = Found.Height;
        float height = known;
        {
            const GreyPicture& h = a.Half;
            Sweep coarse(h, b.Half);
            constexpr int kTries = 9;
            std::array<std::vector<float>, kTries> tries;
            for (int k = 0; k < kTries; ++k)
                coarse.Compare(known + (float)(k - kTries / 2) * 0.05f, tries[(size_t)k]);
            std::array<double, kTries> sum{};
            double count = 0.0;
            const bool home = Found.Area > 0.3f;
            for (int y = kWindow; y < h.Height - kWindow; y += 2)
                for (int x = kWindow; x < h.Width - kWindow; x += 2)
                {
                    const size_t i = (size_t)y * h.Width + x;
                    float most = -1.0f, least = 1.0f;
                    for (const auto& t : tries)
                    {
                        most = std::max(most, t[i]);
                        least = std::min(least, t[i]);
                    }
                    if (most < 0.75f || least < -1.5f || most - least < 0.05f || coarse.TextureA(i) < kTexture)
                        continue;
                    if (home)
                    {
                        const glm::vec3 d = toWorld * glm::vec3(((float)x - h.CenterX) / h.FocalX, ((float)y - h.CenterY) / h.FocalY, 1.0f);
                        const glm::vec3 hit = h.Position + d * ((known - h.Position.y) / d.y);
                        if (!FloorFinder::Inside(Found, hit.x, hit.z))
                            continue;
                    }
                    for (int k = 0; k < kTries; ++k)
                        sum[(size_t)k] += tries[(size_t)k][i];
                    count += 1.0;
                }
            if (count > 40.0)
            {
                const int best = (int)(std::max_element(sum.begin(), sum.end()) - sum.begin());
                float to = (float)best;
                if (best > 0 && best + 1 < kTries)
                {
                    const double bend = sum[(size_t)best - 1] + sum[(size_t)best + 1] - 2.0 * sum[(size_t)best];
                    if (bend < -1e-6)
                        to += (float)(0.5 * (sum[(size_t)best - 1] - sum[(size_t)best + 1]) / bend);
                }
                height = known + (to - (float)(kTries / 2)) * 0.05f;
            }
        }
        Sweep sweep(p, b.Full);
        const std::array<float, 5> others{ 0.12f, 0.27f, 0.5f, 0.85f, -0.15f };
        std::vector<float> floor, lower, upper;
        std::array<std::vector<float>, 5> scores;
        sweep.Compare(height, floor, 2);
        sweep.Compare(height - 0.035f, lower, 2);
        sweep.Compare(height + 0.035f, upper, 2);
        for (size_t i = 0; i < others.size(); ++i)
            if (height + others[i] < std::min(p.Position.y, b.Full.Position.y) - 0.2f)
                sweep.Compare(height + others[i], scores[i], 2);
        const glm::mat3 onFloor = sweep.Homography(height), above = sweep.Homography(height + others[0]);
        struct Vote { uint16_t Yes = 0, No = 0; };
        std::vector<Vote> votes((size_t)kSide * kSide);
        std::vector<int> touched;
        double shift = 0.0, weight = 0.0;
        const float noGood = Setting("NOGOOD", 0.75f), noLead = Setting("NOLEAD", 0.2f), noLow = Setting("NOLOW", 0.0f);
        const float good = Setting("GOOD", 0.7f), margin = Setting("MARGIN", 0.06f), apart = Setting("APART", 0.9f);
        // Where the room's up points to in the picture, and to its sides
        const glm::vec3 up = p.Rotation * glm::vec3(0.0f, 1.0f, 0.0f);
        const glm::vec2 far = glm::normalize(glm::vec2(up) + glm::vec2(0.0f, -1e-4f));
        const float edgeStep = 0.5f * Setting("EDGE", 4.0f), edgeTexture = Setting("EDGETEX", 1.0f), edgeGood = Setting("EDGEGOOD", 0.5f);
        std::vector<std::pair<int, int>> beside;
        if (Setting("EDGES", 1.0f) > 0.5f)
            beside.emplace_back(2 * (int)std::lround(far.x * edgeStep), 2 * (int)std::lround(far.y * edgeStep));
        if (Setting("EDGES", 1.0f) > 1.5f)
        {
            beside.emplace_back(2 * (int)std::lround(-far.y * edgeStep), 2 * (int)std::lround(far.x * edgeStep));
            beside.emplace_back(2 * (int)std::lround(far.y * edgeStep), 2 * (int)std::lround(-far.x * edgeStep));
        }
        for (int y = kWindow; y < p.Height - kWindow; y += 2)
            for (int x = kWindow; x < p.Width - kWindow; x += 2)
            {
                const size_t i = (size_t)y * p.Width + x;
                if (floor[i] < -1.5f || sweep.TextureA(i) < kTexture)
                    continue;
                const glm::vec3 d = toWorld * glm::vec3(((float)x - p.CenterX) / p.FocalX, ((float)y - p.CenterY) / p.FocalY, 1.0f);
                if (d.y > -0.05f)
                    continue;
                const glm::vec3 hit = p.Position + d * ((known - p.Position.y) / d.y);
                const int cell = CellAt(hit.x, hit.z);
                if (cell < 0 || glm::distance(hit, p.Position) > 6.0f)
                    continue;
                float other = -1.0f;
                for (const auto& s : scores)
                    if (!s.empty())
                        other = std::max(other, s[i]);
                // The window of a pixel at the foot of a wall still sees the carpet in front of it: its neighbour on the far side has to be floor as well
                bool edge = false;
                for (const auto& [dx, dy] : beside)
                {
                    const int nx = x + dx, ny = y + dy;
                    if (nx < kWindow || ny < kWindow || nx >= p.Width - kWindow || ny >= p.Height - kWindow)
                        continue;
                    const size_t j = (size_t)ny * p.Width + nx;
                    float likes = std::max({ floor[j], lower[j], upper[j] }), otherwise = -1.0f;
                    for (const auto& s : scores)
                        if (!s.empty())
                            otherwise = std::max(otherwise, s[j]);
                    edge = edge || sweep.TextureA(j) < kTexture * edgeTexture || likes < edgeGood || likes < otherwise;
                }
                // Could the difference between the floor and something 12 cm higher be seen here at all?
                const glm::vec3 q0 = onFloor * glm::vec3((float)x, (float)y, 1.0f), q1 = above * glm::vec3((float)x, (float)y, 1.0f);
                const float parallax = glm::distance(glm::vec2(q0) / q0.z, glm::vec2(q1) / q1.z);
                const float best = std::max({ floor[i], lower[i], upper[i] });
                Vote& vote = votes[(size_t)cell];
                if (!vote.Yes && !vote.No)
                    touched.push_back(cell);
                if (!edge && best >= good && best >= other + margin && parallax >= apart)
                {
                    ++vote.Yes;
                    if (lower[i] > -1.5f && upper[i] > -1.5f)
                    {
                        const float bend = lower[i] + upper[i] - 2.0f * floor[i];
                        const float to = bend < -0.004f ? std::clamp(0.5f * (lower[i] - upper[i]) / bend, -1.5f, 1.5f) : lower[i] > upper[i] ? -1.5f : 1.5f;
                        const double k = std::min(parallax * parallax, 25.0f);
                        shift += k * (double)to * 0.035;
                        weight += k;
                    }
                }
                else if ((other >= noGood && other > best + noLead && parallax >= apart) || (best < noLow && other > -1.5f))
                    ++vote.No;
            }
        for (const int cell : touched)
        {
            const Vote& vote = votes[(size_t)cell];
            Cell& c = Cells[(size_t)cell];
            if (c.Yes + c.No >= 60)     // what is seen now counts more than what was seen a minute ago: somebody moves a chair, the device corrects its place
            {
                c.Yes /= 2;
                c.No /= 2;
            }
            if (vote.Yes > vote.No)
                ++c.Yes;
            else if (vote.No > 0)
                ++c.No;
        }
        // Every pair of pictures measures the height too; together they are more exact than each
        if (weight > 60.0 && !Told)
        {
            const float much = (float)std::min(weight / 3000.0, 1.0);
            Trust = std::min(Trust + much, 40.0f);
            Found.Height += (height - known + (float)(shift / weight)) * much / Trust;
        }
    }

    namespace
    {
        // Grows (or, with inside = 0, shrinks) by a radius in cells: the distance to the nearest cell that is set, exact (Felzenszwalb)
        void DistanceSquared(const std::vector<uint8_t>& set, std::vector<float>& out)
        {
            constexpr float kFar = 1e8f;
            out.resize(set.size());
            std::vector<float> f((size_t)kSide), z((size_t)kSide + 1);
            std::vector<int> v((size_t)kSide);
            const auto line = [&](auto get, auto put) {
                for (int i = 0; i < kSide; ++i)
                    f[(size_t)i] = get(i);
                int k = 0;
                v[0] = 0;
                z[0] = -kFar;
                z[1] = kFar;
                for (int q = 1; q < kSide; ++q)
                {
                    float s = 0.0f;
                    while (true)
                    {
                        const int r = v[(size_t)k];
                        s = ((f[(size_t)q] + (float)(q * q)) - (f[(size_t)r] + (float)(r * r))) / (float)(2 * q - 2 * r);
                        if (s > z[(size_t)k] || k == 0)
                            break;
                        --k;
                    }
                    if (s <= z[(size_t)k])
                        v[(size_t)k] = q;
                    else
                    {
                        ++k;
                        v[(size_t)k] = q;
                        z[(size_t)k] = s;
                    }
                    z[(size_t)k + 1] = kFar;
                }
                k = 0;
                for (int q = 0; q < kSide; ++q)
                {
                    while (z[(size_t)k + 1] < (float)q)
                        ++k;
                    const int r = v[(size_t)k];
                    put(q, (float)((q - r) * (q - r)) + f[(size_t)r]);
                }
            };
            for (int x = 0; x < kSide; ++x)
                line([&](int i) { return set[(size_t)i * kSide + x] ? 0.0f : kFar; }, [&](int i, float d) { out[(size_t)i * kSide + x] = d; });
            for (int y = 0; y < kSide; ++y)
                line([&](int i) { return out[(size_t)y * kSide + i]; }, [&](int i, float d) { out[(size_t)y * kSide + i] = d; });
        }

        std::vector<int> Pieces(const std::vector<uint8_t>& set, int& count)
        {
            std::vector<int> piece(set.size(), 0), open;
            count = 0;
            for (int start = 0; start < kSide * kSide; ++start)
            {
                if (!set[(size_t)start] || piece[(size_t)start])
                    continue;
                piece[(size_t)start] = ++count;
                open.assign(1, start);
                while (!open.empty())
                {
                    const int c = open.back(), x = c % kSide, y = c / kSide;
                    open.pop_back();
                    const auto go = [&](int nx, int ny) {
                        const int m = ny * kSide + nx;
                        if (nx >= 0 && ny >= 0 && nx < kSide && ny < kSide && set[(size_t)m] && !piece[(size_t)m])
                        {
                            piece[(size_t)m] = count;
                            open.push_back(m);
                        }
                    };
                    go(x - 1, y);
                    go(x + 1, y);
                    go(x, y - 1);
                    go(x, y + 1);
                }
            }
            return piece;
        }
    }

    namespace
    {
        // The border of the cells as closed lines, the inside on the left; the steps of the cells smoothed away
        std::vector<std::vector<glm::vec2>> Trace(const std::vector<uint8_t>& inside, const glm::vec2& origin)
        {
            const auto in = [&inside](int x, int z) { return x >= 0 && z >= 0 && x < kSide && z < kSide && inside[(size_t)z * kSide + x]; };
            constexpr int kDx[4] = { 1, 0, -1, 0 }, kDz[4] = { 0, 1, 0, -1 };
            // An edge starts at a corner and goes in one of the four directions with a cell of the floor on its left and none on its right
            const auto edge = [&in](int x, int z, int d) {
                switch (d)
                {
                    case 0: return in(x, z) && !in(x, z - 1);
                    case 1: return in(x - 1, z) && !in(x, z);
                    case 2: return in(x - 1, z - 1) && !in(x - 1, z);
                    default: return in(x, z - 1) && !in(x - 1, z - 1);
                }
            };
            std::vector<uint8_t> done((size_t)(kSide + 1) * (kSide + 1));
            std::vector<std::vector<glm::vec2>> loops;
            for (int sz = 0; sz <= kSide; ++sz)
                for (int sx = 0; sx <= kSide; ++sx)
                {
                    if (!edge(sx, sz, 0) || (done[(size_t)sz * (kSide + 1) + sx] & 1))
                        continue;
                    std::vector<glm::vec2> line;
                    int x = sx, z = sz, d = 0;
                    do
                    {
                        done[(size_t)z * (kSide + 1) + x] |= (uint8_t)(1 << d);
                        line.emplace_back((float)x, (float)z);
                        x += kDx[d];
                        z += kDz[d];
                        for (const int turn : { 3, 0, 1 })     // two cells that touch at a corner belong together only if a neighbour joins them
                            if (edge(x, z, (d + 4 - turn) % 4) && !(done[(size_t)z * (kSide + 1) + x] & (1 << ((d + 4 - turn) % 4))))
                            {
                                d = (d + 4 - turn) % 4;
                                break;
                            }
                    } while (!(x == sx && z == sz) && line.size() < 20000);
                    float area = 0.0f;
                    for (size_t i = 0, j = line.size() - 1; i < line.size(); j = i++)
                        area += line[j].x * line[i].y - line[i].x * line[j].y;
                    area *= 0.5f * kCell * kCell;
                    if (area < 0.0f ? area > -0.05f : area < 0.05f)     // a small hole nobody would see as one
                        continue;
                    const size_t n = line.size();
                    std::vector<glm::vec2> soft(n);
                    for (int pass = 0; pass < 4; ++pass)
                    {
                        for (size_t i = 0; i < n; ++i)
                            soft[i] = 0.25f * line[(i + n - 1) % n] + 0.5f * line[i] + 0.25f * line[(i + 1) % n];
                        line.swap(soft);
                    }
                    // Straight parts need two points
                    std::vector<glm::vec2>& out = loops.emplace_back();
                    size_t last = 0;
                    out.push_back(line[0]);
                    for (size_t i = 2; i < n; ++i)
                    {
                        const glm::vec2 a = line[last], b = line[i], along = glm::normalize(b - a + glm::vec2(1e-6f));
                        bool straight = i - last < 24;
                        for (size_t k = last + 1; k < i && straight; ++k)
                            straight = std::abs((line[k].x - a.x) * along.y - (line[k].y - a.y) * along.x) < 0.25f;
                        if (!straight)
                        {
                            last = i - 1;
                            out.push_back(line[last]);
                        }
                    }
                    for (glm::vec2& v : out)
                        v = origin + v * kCell;
                    if (out.size() < 3)
                        loops.pop_back();
                }
            return loops;
        }
    }

    void FloorFinder::State::BuildResult(const glm::vec3& camera)
    {
        const size_t n = (size_t)kSide * kSide;
        std::vector<uint8_t> seen(n), blocked(n);
        const int votes = (int)Setting("VOTES", 2.0f);
        const float share = Setting("SHARE", 0.25f), bridge = Setting("BRIDGE", 0.3f) / kCell;
        for (size_t i = 0; i < n; ++i)
        {
            const Cell& c = Cells[i];
            seen[i] = c.Yes >= votes && (float)c.Yes >= share * (float)c.No;
            blocked[i] = !seen[i] && c.No >= 2 && c.No > c.Yes * 3;
        }
        // The gaps between the places seen with certainty belong to the floor, unless something else was seen there
        std::vector<float> distance;
        DistanceSquared(seen, distance);
        std::vector<uint8_t> outside(n);
        for (size_t i = 0; i < n; ++i)
            outside[i] = distance[i] > bridge * bridge;
        DistanceSquared(outside, distance);
        std::vector<uint8_t> inside(n);
        const float back = std::max(bridge - 1.0f, 0.0f);
        for (size_t i = 0; i < n; ++i)
            inside[i] = seen[i] || (distance[i] > back * back && !blocked[i]);
        // Hanging together by a single cell is not enough
        std::vector<uint8_t> core(n);
        for (int z = 1; z + 1 < kSide; ++z)
            for (int x = 1; x + 1 < kSide; ++x)
            {
                const size_t i = (size_t)z * kSide + x;
                core[i] = inside[i] && inside[i - 1] && inside[i + 1] && inside[i - kSide] && inside[i + kSide];
            }
        for (int z = 1; z + 1 < kSide; ++z)
            for (int x = 1; x + 1 < kSide; ++x)
            {
                const size_t i = (size_t)z * kSide + x;
                inside[i] = inside[i] && (core[i] || core[i - 1] || core[i + 1] || core[i - kSide] || core[i + kSide]);
            }
        // One room: the piece the device is in, or stands nearest to
        int count = 0;
        const std::vector<int> piece = Pieces(inside, count);
        std::vector<int> size((size_t)count + 1);
        std::vector<float> nearest((size_t)count + 1, 1e9f);
        std::vector<uint8_t> been((size_t)count + 1);
        const glm::vec2 at((camera.x - Origin.x) / kCell, (camera.z - Origin.y) / kCell);
        for (int i = 0; i < kSide * kSide; ++i)
            if (const int p = piece[(size_t)i])
            {
                ++size[(size_t)p];
                been[(size_t)p] |= Been[(size_t)i];
                nearest[(size_t)p] = std::min(nearest[(size_t)p], glm::distance(at, glm::vec2((float)(i % kSide), (float)(i / kSide))));
            }
        int home = 0;
        for (int p = 1; p <= count; ++p)
            if ((float)size[(size_t)p] * kCell * kCell > 0.12f && (!home || nearest[(size_t)p] < nearest[(size_t)home]))
                home = p;
        for (size_t i = 0; i < n; ++i)
            inside[i] = piece[i] && (piece[i] == home || been[(size_t)piece[i]]) ? 1 : 0;
        Found.Columns = Found.Rows = kSide;
        Found.Origin = Origin;
        if (inside != Found.Inside || blocked != Found.Blocked)
        {
            Found.Blocked = std::move(blocked);
            ++Found.Version;
            Found.Inside = std::move(inside);
            Found.Outline = Trace(Found.Inside, Origin);
            Found.Area = (float)std::count(Found.Inside.begin(), Found.Inside.end(), (uint8_t)1) * kCell * kCell;
        }
    }

    void FloorFinder::State::Search(std::shared_ptr<View> view, bool guessed, float guess)
    {
        view->Sharpness = SharpnessOf(view->Full);
        Usual = Usual <= 0.0f ? view->Sharpness : glm::mix(Usual, view->Sharpness, 0.1f);
        if (view->Sharpness < Usual * 0.55f)     // smeared by a quick movement
            return;
        view->Half = Halve(view->Full);
        Place(view->Full.Position);
        for (int dz = -4; dz <= 4; ++dz)
            for (int dx = -4; dx <= 4; ++dx)
                if (const int cell = CellAt(view->Full.Position.x + (float)dx * kCell, view->Full.Position.z + (float)dz * kCell); cell >= 0)
                    Been[(size_t)cell] = 1;
        // The partners: seen from far enough apart to tell heights, near enough to look alike
        const float up = std::max(view->Full.Position.y - (Found.HeightKnown ? Found.Height : view->Full.Position.y - 1.3f), 0.5f);
        std::vector<std::pair<float, const View*>> partners;
        for (const auto& other : Views)
        {
            const float base = glm::distance(other->Full.Position, view->Full.Position) / up;
            const float turn = glm::dot(glm::vec3(other->Full.Rotation[0][2], other->Full.Rotation[1][2], other->Full.Rotation[2][2]),
                                        glm::vec3(view->Full.Rotation[0][2], view->Full.Rotation[1][2], view->Full.Rotation[2][2]));
            if (base < 0.05f || base > 0.45f || turn < 0.8f || view->Full.Time - other->Full.Time > 8.0)
                continue;
            partners.emplace_back(std::abs(std::log(base / 0.16f)) + (1.0f - turn), other.get());
        }
        std::sort(partners.begin(), partners.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
        if (partners.size() > 3)
            partners.resize(3);
        if (!partners.empty())
        {
            SweepHeights(*view, *partners.front().second);
            // The pictures see a floor lying lower than what the planes and points take for it (a bed); otherwise the points measure its height better
            float height = 0.0f;
            bool known = FindHeight(height);
            if (guessed && (!known || height > guess - 0.22f))
            {
                known = true;
                height = guess;
            }
            if (known && (!Found.HeightKnown || std::abs(height - Found.Height) > 0.1f))
            {
                // Another surface is the floor: what was seen so far is looked at again
                Found.HeightKnown = true;
                Found.Height = height;
                Trust = 0.5f;
                std::fill(Cells.begin(), Cells.end(), Cell{});
                for (size_t i = 1; i < Views.size(); ++i)
                    for (size_t k = 0; k < i; ++k)
                    {
                        const float base = glm::distance(Views[i]->Full.Position, Views[k]->Full.Position) / std::max(Views[i]->Full.Position.y - height, 0.5f);
                        if (base > 0.1f && base < 0.3f)
                        {
                            SweepFloor(*Views[i], *Views[k]);
                            break;
                        }
                    }
            }
            if (Found.HeightKnown)
            {
                Told = guessed && std::abs(guess - Found.Height) <= 0.1f;
                if (Told)
                    Found.Height = guess;
                for (const auto& [unused, partner] : partners)
                    SweepFloor(*view, *partner);
                BuildResult(view->Full.Position);
            }
        }
        Views.push_back(std::move(view));
        if (Views.size() > kPictures)
            Views.pop_front();
    }

#if defined(CQ_FLOOR_TUNING)
    int FloorFinder::Why(float x, float z) const
    {
        const int cell = m_State->CellAt(x, z);
        if (cell < 0)
            return 0;
        const Cell& c = m_State->Cells[(size_t)cell];
        return c.Yes == 0 && c.No == 0 ? 1 : c.Yes == 0 ? 2 : c.Yes == 1 ? 3 : (float)c.Yes < 0.25f * (float)c.No ? 4 : 5;
    }
#endif
    // The picture on the screen comes first: this thread works when there is time
    static void BehindTheOthers()
    {
#if defined(__linux__)
        ::setpriority(PRIO_PROCESS, 0, 10);     // 0: the calling thread
#elif defined(__APPLE__)
        ::pthread_set_qos_class_self_np(QOS_CLASS_UTILITY, 0);
#endif
    }

    FloorFinder::FloorFinder() : m_State(std::make_unique<State>()) {}
    glm::mat3 PictureRotation(const glm::mat3& orientation)
    {
        const glm::mat3 flip(1.0f, 0.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.0f, -1.0f);
        return flip * glm::transpose(orientation);
    }

    GreyPicture ShrinkPicture(const uint8_t* pixels, int width, int height, int rowBytes, int pixelBytes, const glm::vec2& focal, const glm::vec2& center,
                              const glm::vec3& position, const glm::mat3& orientation, double time)
    {
        GreyPicture out;
        const int factor = std::max((int)std::lround((float)width / 320.0f), 1);
        out.Width = width / factor / 2 * 2;
        out.Height = height / factor / 2 * 2;
        const float scale = 1.0f / (float)factor;
        out.FocalX = focal.x * scale;
        out.FocalY = focal.y * scale;
        out.CenterX = (center.x + 0.5f) * scale - 0.5f;
        out.CenterY = (center.y + 0.5f) * scale - 0.5f;
        out.Position = position;
        out.Rotation = PictureRotation(orientation);
        out.Time = time;
        out.Pixels.resize((size_t)out.Width * out.Height);
        std::vector<uint32_t> row((size_t)out.Width);
        const uint32_t count = (uint32_t)(factor * factor);
        for (int y = 0; y < out.Height; ++y)
        {
            std::fill(row.begin(), row.end(), 0u);
            for (int k = 0; k < factor; ++k)
            {
                const uint8_t* at = pixels + (size_t)(y * factor + k) * rowBytes;
                for (int x = 0; x < out.Width; ++x)
                    for (int i = 0; i < factor; ++i, at += pixelBytes)
                        row[(size_t)x] += *at;
            }
            for (int x = 0; x < out.Width; ++x)
                out.Pixels[(size_t)y * out.Width + x] = (uint8_t)((row[(size_t)x] + count / 2) / count);
        }
        return out;
    }

    FloorFinder::~FloorFinder() { Wait(); }

    void FloorFinder::Wait()
    {
        if (m_State->Work.valid())
            m_State->Work.wait();
    }

    void FloorFinder::Reset()
    {
        Wait();
        const uint32_t version = m_Result.Version + 1;
        m_State = std::make_unique<State>();
        m_State->Found.Version = version;
        m_Result = {};
        m_Result.Version = version;
    }

    bool FloorFinder::Wants(const glm::vec3& position, const glm::mat3& rotation, double time) const
    {
        const State& s = *m_State;
        // At most half of one processor core, and less when the last pictures have shown nothing new
        const double pause = std::max(s.Quiet > 12 ? 0.5 : 0.12, 2.0 * s.Cost * (double)Setting("SLOW", 1.0f));
        if ((time >= s.LastTime && time - s.LastTime < pause) || (s.Work.valid() && s.Work.wait_for(std::chrono::seconds(0)) != std::future_status::ready))
            return false;
        const glm::mat3 turn = rotation * glm::transpose(s.LastRotation);
        return glm::distance(position, s.LastPosition) > 0.035f || (turn[0][0] + turn[1][1] + turn[2][2] - 1.0f) * 0.5f < 0.99f || time < s.LastTime;
    }

    void FloorFinder::Add(GreyPicture&& picture, const float* guess)
    {
        State& s = *m_State;
        if (s.Work.valid() && s.Work.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return;
        Update();
        s.LastPosition = picture.Position;
        s.LastRotation = picture.Rotation;
        s.LastTime = picture.Time;
        auto view = std::make_shared<View>();
        view->Full = std::move(picture);
        try
        {
            s.Work = std::async(std::launch::async, [&s, view = std::move(view), guessed = guess != nullptr, height = guess ? *guess : 0.0f]() mutable {
                BehindTheOthers();
                const auto start = std::chrono::steady_clock::now();
                const uint32_t version = s.Found.Version;
                s.Search(std::move(view), guessed, height);
                s.Quiet = s.Found.Version == version ? s.Quiet + 1 : 0;
                s.Cost = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
            });
        }
        catch (const std::system_error&)   // no thread to be had now
        {
        }
    }

    const FloorFinder::Result& FloorFinder::Update()
    {
        State& s = *m_State;
        if (!s.Work.valid() || s.Work.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
        {
            if (s.Work.valid())
                s.Work.get();
            if (s.Found.Version != m_Result.Version || s.Found.HeightKnown != m_Result.HeightKnown || s.Found.Height != m_Result.Height)
                m_Result = s.Found;
        }
        return m_Result;
    }

    bool FloorFinder::Inside(const Result& result, float x, float z)
    {
        const int cx = (int)std::floor((x - result.Origin.x) / kCell), cz = (int)std::floor((z - result.Origin.y) / kCell);
        return cx >= 0 && cz >= 0 && cx < result.Columns && cz < result.Rows && result.Inside[(size_t)cz * result.Columns + cx];
    }

    bool FloorFinder::Blocked(const Result& result, float x, float z)
    {
        const int cx = (int)std::floor((x - result.Origin.x) / kCell), cz = (int)std::floor((z - result.Origin.y) / kCell);
        return cx >= 0 && cz >= 0 && cx < result.Columns && cz < result.Rows && result.Blocked[(size_t)cz * result.Columns + cx];
    }

    bool FloorFinder::Allows(const Result& result, const glm::vec3& camera, float x, float z)
    {
        if (!result.HeightKnown || result.Inside.empty())
            return false;
        if (Inside(result, x, z))
            return true;
        const float goesOn = Setting("GOESON", 0.1f);
        const glm::vec2 to(x, z), back = glm::vec2(camera.x, camera.z) - to;
        const float length = glm::length(back);
        for (float way = 0.0f; way <= std::min(goesOn, length); way += kCell * 0.5f)
        {
            const glm::vec2 at = to + back * (way / std::max(length, 1e-4f));
            if (Inside(result, at.x, at.y))
                return true;
            if (Blocked(result, at.x, at.y))
                return false;
        }
        return false;
    }
}
