#include "Renderer/TemporalKernel.h"
#include "Core/Utils/ParallelFor.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace Conqueror
{
    namespace
    {
        constexpr float kReach = 1.5f;        // output pixels: samples farther away take no part
        constexpr float kSoft = 0.05f;        // rounds the variogram |r| at its tip
        constexpr float kNoise = 0.05f;       // samples are not exact: weights of nearly the same place stay equal
        constexpr float kFar = 4.0f;          // above the largest distance of two samples: the matrix is positive definite
        constexpr int kMost = 192;            // samples in reach at the least magnification (16 phases, nine a frame)
        constexpr int kGrid = 48;             // the target's table: steps from 0 to kReach
        // A sample just between two internal pixels (17 cells and phases at the usual scale) belongs to the second of them, here and in the shader (TAAUFragment.glsl adds the same): without it
        // the rounding decided, and where the two differed every weight went to the wrong sample. No other cell and phase comes within 7e-5 of the border
        constexpr float kBetween = 1.0f / 1024.0f;

        float Lanczos2(float x)
        {
            x = std::abs(x);
            if (x >= 2.0f)
                return 0.0f;
            if (x < 1e-4f)
                return 1.0f;
            const float a = 3.14159265f * x;
            return std::sin(a) * std::sin(a * 0.5f) / (a * a * 0.5f);
        }

        // The mean distance of a place to SSAA's samples, by their weights (even in x and y)
        struct Target
        {
            std::array<float, (kGrid + 2) * (kGrid + 2)> Values;

            Target()
            {
                constexpr int kSide = 16;
                std::array<float, kSide> at, weight;
                float sum = 0.0f;
                for (int i = 0; i < kSide; ++i)
                {
                    at[i] = ((float)i + 0.5f) / 4.0f - 2.0f;
                    weight[i] = Lanczos2(at[i]);
                    sum += weight[i];
                }
                for (int y = 0; y < kGrid + 2; ++y)
                    for (int x = 0; x < kGrid + 2; ++x)
                    {
                        const float px = (float)x * kReach / (float)kGrid, py = (float)y * kReach / (float)kGrid;
                        float mean = 0.0f;
                        for (int j = 0; j < kSide; ++j)
                            for (int i = 0; i < kSide; ++i)
                                mean += weight[i] * weight[j] * std::sqrt((px - at[i]) * (px - at[i]) + (py - at[j]) * (py - at[j]) + kSoft * kSoft);
                        Values[(size_t)(y * (kGrid + 2) + x)] = mean / (sum * sum);
                    }
            }

            float At(glm::vec2 p) const
            {
                p = glm::abs(p) * ((float)kGrid / kReach);
                const int x = std::min((int)p.x, kGrid), y = std::min((int)p.y, kGrid);
                const float fx = p.x - (float)x, fy = p.y - (float)y;
                const float* v = &Values[(size_t)(y * (kGrid + 2) + x)];
                return (v[0] * (1.0f - fx) + v[1] * fx) * (1.0f - fy) + (v[kGrid + 2] * (1.0f - fx) + v[kGrid + 3] * fx) * fy;
            }
        };
    }

    TemporalKernel TemporalKernel::Build(const std::vector<glm::vec2>& jitter, float scale)
    {
        // The best weights for a picture whose difference between two places grows with their distance (straight edges everywhere): with g the distance of two samples and t a sample's mean
        // distance to SSAA's, sum(w) = 1 and the least w' (-g) w + 2 w' t. (-g + kFar) is positive definite: Cholesky, for t and for the sum
        static const Target target;
        TemporalKernel out;
        out.Phases = (int)jitter.size();
        out.Cells = out.Phases <= 24 ? 48 : 32;
        out.Texels.assign((size_t)(3 * out.Cells) * (size_t)(out.Cells * out.Phases), glm::vec4(0.0f));
        const auto solveCell = [&](glm::ivec2 c, std::vector<float>& matrix)
        {
            std::array<float, kMost> px, py, x, y;
            std::array<int, kMost> phase, sample;
            const glm::vec2 place = glm::vec2(c) / (float)out.Cells;
            int n = 0;
            for (int k = 0; k < out.Phases; ++k)
            {
                const glm::vec2 at = place + jitter[(size_t)k], base = glm::floor(at + kBetween);
                for (int s = 0; s < 9 && n < kMost; ++s)
                {
                    const glm::vec2 d = (base + glm::vec2((float)(s % 3) - 0.5f, (float)(s / 3) - 0.5f) - at) * scale;
                    if (glm::dot(d, d) >= kReach * kReach)
                        continue;
                    px[n] = d.x;
                    py[n] = d.y;
                    phase[n] = k;
                    sample[n] = s;
                    ++n;
                }
            }
            if (n == 0)
                return;
            for (int i = 0; i < n; ++i)
            {
                float* row = &matrix[(size_t)i * kMost];
                for (int j = i; j < n; ++j)
                    row[j] = kFar - std::sqrt((px[i] - px[j]) * (px[i] - px[j]) + (py[i] - py[j]) * (py[i] - py[j]) + kSoft * kSoft);
                row[i] += kNoise;
                x[i] = kFar - target.At({ px[i], py[i] });
                y[i] = 1.0f;
            }
            // U' U, both right sides along with it
            for (int i = 0; i < n; ++i)
            {
                float* row = &matrix[(size_t)i * kMost];
                const float inverse = 1.0f / std::sqrt(std::max(row[i], 1e-6f));
                for (int j = i; j < n; ++j)
                    row[j] *= inverse;
                x[i] *= inverse;
                y[i] *= inverse;
                for (int l = i + 1; l < n; ++l)
                {
                    float* below = &matrix[(size_t)l * kMost];
                    const float f = row[l];
                    for (int j = l; j < n; ++j)
                        below[j] -= f * row[j];
                    x[l] -= f * x[i];
                    y[l] -= f * y[i];
                }
            }
            float sumX = 0.0f, sumY = 0.0f;
            for (int i = n - 1; i >= 0; --i)
            {
                const float* row = &matrix[(size_t)i * kMost];
                for (int j = i + 1; j < n; ++j)
                {
                    x[i] -= row[j] * x[j];
                    y[i] -= row[j] * y[j];
                }
                x[i] /= row[i];
                y[i] /= row[i];
                sumX += x[i];
                sumY += y[i];
            }
            const float rest = (sumX - 1.0f) / sumY, unit = 0.4f * (float)out.Phases;
            for (int i = 0; i < n; ++i)
            {
                const size_t texel = (size_t)(phase[i] * out.Cells + c.y) * (size_t)(3 * out.Cells) + (size_t)(3 * c.x + sample[i] / 3);
                out.Texels[texel][sample[i] % 3] = (x[i] - rest * y[i]) * unit;
            }
        };
        Threads::ParallelFor((size_t)out.Cells, [&](size_t row)
        {
            std::vector<float> matrix((size_t)kMost * kMost);
            for (int x = 0; x < out.Cells; ++x)
                solveCell({ x, (int)row }, matrix);
        });
        return out;
    }
}
