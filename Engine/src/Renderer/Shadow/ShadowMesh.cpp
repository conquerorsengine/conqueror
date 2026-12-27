#include "ShadowMesh.h"

#include "Core/Utils/Threads.h"
#include "Core/Profiling/FrameProfiler.h"
#include "Renderer/PassSplit.h"
#include "Renderer/RHI/RendererAPI.h"
#include "Renderer/RHI/VertexArray.h"
#include "Renderer/Utilities/Renderer3D/Mesh.h"

#include <glad/glad.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <future>
#include <unordered_map>

namespace Conqueror
{
    namespace
    {
        // Below this the vertices and triangles saved cost less than the extra draws
        constexpr uint32_t kLeastTriangles = 200;
        // Below this all the groups are drawn: too few triangles in each
        constexpr uint32_t kLeastFacingTriangles = 2000;

        struct Entry
        {
            std::weak_ptr<VertexArray> Source;   // the mesh's own vertex array: gone when the mesh is
            uint32_t Version = 0;
            uint64_t Asked = 0;                  // the Update after which it was looked at
            bool Changes = false;                // its vertices changed after it was made (cloth, a terrain brush): left alone
            // The way to the result, a part a frame where it is large: the mesh is copied, built on another thread, uploaded
            std::vector<glm::vec3> Positions;
            std::vector<uint32_t> Indices;
            std::future<ShadowMesh::Geometry> Job;
            ShadowMesh::Geometry Made;
            size_t Uploaded = 0;                 // bytes
            std::unique_ptr<ShadowMesh> Coming, Result;
        };
        std::unordered_map<const Mesh*, Entry>& Entries()
        {
            static std::unordered_map<const Mesh*, Entry> entries;
            return entries;
        }
        // Small meshes one behind the other in one vertex array: to change it for every part of a car took the driver longer than to draw the part. The meshes hold it: it goes
        // with the last of them, places in between are not used again
        struct Shelf
        {
            static constexpr uint32_t kCorners = 1 << 16, kIndices = 3 << 17;   // 0.75 + 1.5 MB
            std::shared_ptr<VertexArray> Array;
            uint32_t Corners = 0, Indices = 0;
        };
        Shelf& OpenShelf()
        {
            static Shelf shelf;
            return shelf;
        }
        std::shared_ptr<VertexArray> MakeArray(uint32_t corners, uint32_t indices)
        {
            auto array = VertexArray::Create();
            auto buffer = VertexBuffer::Create((uint32_t)(corners * sizeof(glm::vec3)));
            buffer->SetLayout({ { ShaderDataType::Float3, "a_Position" } });
            array->AddVertexBuffer(buffer);   // (binds the vertex array: the index buffer below belongs to it)
            array->SetIndexBuffer(IndexBuffer::Create(nullptr, indices));
            return array;
        }
        // What a frame may copy or upload, in bytes: a mesh of a million triangles must not hold up the frame it appears in (about 0.3 ms)
        constexpr size_t kBytesPerFrame = 1 << 20;
        size_t s_Left = 0;
        uint64_t s_Updates = 1;

        // Which of the 96 directions: the face of the cube and the 4 x 4 square on it (equal angles). Neighbours in a row are neighbours in number
        int GroupOf(const glm::vec3& n)
        {
            const glm::vec3 a = glm::abs(n);
            const int axis = a.x >= a.y ? (a.x >= a.z ? 0 : 2) : (a.y >= a.z ? 1 : 2);
            const auto cell = [&](float v) { return std::clamp((int)((std::atan(v / a[axis]) / 0.785398163f + 1.0f) * 2.0f), 0, 3); };
            const int u = cell(n[(axis + 1) % 3]), v = cell(n[(axis + 2) % 3]);
            return ((axis * 2 + (n[axis] < 0.0f ? 1 : 0)) * 4 + u) * 4 + ((u & 1) ? 3 - v : v);
        }

        // The triangles in an order that shades a shared corner once (Sander et al. 2007, "Fast Triangle Reordering for Vertex Locality": k entries kept)
        void OrderForCache(uint32_t* indices, uint32_t count, std::vector<uint32_t>& local)
        {
            constexpr int k = 14;
            // The corners of this group numbered from 0
            std::vector<uint32_t> global;
            std::vector<uint32_t> ix(count);
            for (uint32_t i = 0; i < count; ++i)
            {
                uint32_t& number = local[indices[i]];
                if (number == UINT32_MAX)
                {
                    number = (uint32_t)global.size();
                    global.push_back(indices[i]);
                }
                ix[i] = number;
            }
            const uint32_t vertices = (uint32_t)global.size(), triangles = count / 3;
            std::vector<uint32_t> first(vertices + 1, 0), of(count), left(vertices, 0), out;
            for (uint32_t v : ix)
                ++left[v];
            for (uint32_t v = 0; v < vertices; ++v)
                first[v + 1] = first[v] + left[v];
            {
                std::vector<uint32_t> at(first.begin(), first.end() - 1);
                for (uint32_t i = 0; i < triangles * 3; ++i)
                    of[at[ix[i]]++] = i / 3;
            }
            std::vector<int> stamp(vertices, 0);
            std::vector<uint8_t> done(triangles, 0);
            std::vector<uint32_t> recent, ring;
            out.reserve(count);
            int now = k + 1;
            uint32_t next = 0;
            int64_t fan = vertices ? 0 : -1;
            while (fan >= 0)
            {
                ring.clear();
                for (uint32_t a = first[fan]; a < first[fan + 1]; ++a)
                {
                    const uint32_t t = of[a];
                    if (done[t])
                        continue;
                    done[t] = 1;
                    for (int c = 0; c < 3; ++c)
                    {
                        const uint32_t v = ix[t * 3 + c];
                        out.push_back(v);
                        recent.push_back(v);
                        ring.push_back(v);
                        --left[v];
                        if (now - stamp[v] > k)
                            stamp[v] = now++;
                    }
                }
                fan = -1;
                int best = -1;
                for (uint32_t v : ring)
                    if (left[v] > 0)
                    {
                        const int age = now - stamp[v], score = age + 2 * (int)left[v] <= k ? age : 0;
                        if (score > best)
                        {
                            best = score;
                            fan = v;
                        }
                    }
                while (fan < 0 && !recent.empty())
                {
                    const uint32_t v = recent.back();
                    recent.pop_back();
                    if (left[v] > 0)
                        fan = v;
                }
                for (; fan < 0 && next < vertices; ++next)
                    if (left[next] > 0)
                        fan = next;
            }
            for (uint32_t i = 0; i < (uint32_t)out.size(); ++i)
                indices[i] = global[out[i]];
            for (uint32_t v : global)
                local[v] = UINT32_MAX;
        }
    }

    ShadowMesh::Geometry ShadowMesh::Build(const std::vector<glm::vec3>& positions, const std::vector<uint32_t>& indices)
    {
        Geometry g;
        // One corner per position
        struct Key { uint32_t X, Y, Z; bool operator==(const Key& o) const { return X == o.X && Y == o.Y && Z == o.Z; } };
        struct Hash { size_t operator()(const Key& k) const { return (size_t)(k.X * 73856093u) ^ (size_t)(k.Y * 19349663u) ^ (size_t)(k.Z * 83492791u); } };
        std::unordered_map<Key, uint32_t, Hash> seen;
        seen.reserve(positions.size());
        std::vector<uint32_t> corner(positions.size());
        std::vector<glm::vec3> merged;
        for (size_t i = 0; i < positions.size(); ++i)
        {
            Key key;
            std::memcpy(&key, &positions[i], sizeof(key));
            const auto [it, added] = seen.try_emplace(key, (uint32_t)merged.size());
            if (added)
                merged.push_back(positions[i]);
            corner[i] = it->second;
        }

        // The groups. A triangle without an area has no direction: with the first group, which is then always drawn
        const size_t triangles = indices.size() / 3;
        std::vector<uint8_t> group(triangles, UINT8_MAX);
        std::vector<glm::vec3> normal(triangles, glm::vec3(0.0f));
        std::array<uint32_t, kGroups> count{};
        std::array<bool, kGroups> any{};
        const bool facing = triangles >= kLeastFacingTriangles;
        for (size_t t = 0; t < triangles; ++t)
        {
            const uint32_t a = indices[t * 3], b = indices[t * 3 + 1], c = indices[t * 3 + 2];
            if (a >= corner.size() || b >= corner.size() || c >= corner.size() || corner[a] == corner[b] || corner[b] == corner[c] || corner[a] == corner[c])
                continue;   // no surface at all
            const glm::dvec3 pa(positions[a]), pb(positions[b]), pc(positions[c]);
            const glm::dvec3 n = glm::cross(pb - pa, pc - pa);
            const double length = glm::length(n);
            int which = 0;
            if (facing && length > 1e-30 && std::isfinite(length))
            {
                normal[t] = glm::vec3(n / length);
                which = GroupOf(normal[t]);
            }
            else
                any[0] = true;
            group[t] = (uint8_t)which;
            ++count[which];
        }
        uint32_t total = 0;
        for (int i = 0; i < kGroups; ++i)
        {
            g.Groups[i].First = total;
            g.Groups[i].Count = count[i] * 3;
            total += count[i] * 3;
        }
        g.Indices.resize(total);
        std::array<uint32_t, kGroups> at{};
        for (size_t t = 0; t < triangles; ++t)
        {
            if (group[t] == UINT8_MAX)
                continue;
            Geometry::Group& to = g.Groups[group[t]];
            uint32_t* out = &g.Indices[to.First + at[group[t]]];
            at[group[t]] += 3;
            for (int c = 0; c < 3; ++c)
                out[c] = corner[indices[t * 3 + c]];
            to.Axis += normal[t];
        }
        // The cone around the directions of each group
        std::array<float, kGroups> least;
        least.fill(1.0f);
        for (Geometry::Group& to : g.Groups)
        {
            const float length = glm::length(to.Axis);
            to.Axis = length > 1e-6f ? to.Axis / length : glm::vec3(0.0f);
        }
        for (size_t t = 0; t < triangles; ++t)
            if (group[t] != UINT8_MAX)
                least[group[t]] = std::min(least[group[t]], glm::dot(g.Groups[group[t]].Axis, normal[t]));
        for (int i = 0; i < kGroups; ++i)
            g.Groups[i].Spread = any[i] || least[i] <= 0.0f ? 1.0f : std::sqrt(std::max(1.0f - least[i] * least[i], 0.0f));

        std::vector<uint32_t> local(merged.size(), UINT32_MAX);
        for (const Geometry::Group& to : g.Groups)
            if (to.Count)
                OrderForCache(&g.Indices[to.First], to.Count, local);
        // The corners in the order of their first use
        g.Positions.reserve(merged.size());
        for (uint32_t& v : g.Indices)
        {
            if (local[v] == UINT32_MAX)
            {
                local[v] = (uint32_t)g.Positions.size();
                g.Positions.push_back(merged[v]);
            }
            v = local[v];
        }
        return g;
    }

    const ShadowMesh* ShadowMesh::Find(const Mesh& mesh)
    {
        if (mesh.GetIndexCount() < kLeastTriangles * 3 || !Threads::Available)
            return nullptr;
        auto& entries = Entries();
        const auto [it, added] = entries.try_emplace(&mesh);
        Entry& e = it->second;
        if (e.Asked == s_Updates && e.Result)   // (nothing changes a mesh between two cascades)
            return e.Result.get();
        e.Asked = s_Updates;
        if (!added && e.Source.lock() != mesh.GetVertexArray())   // another mesh at the same address
        {
            if (e.Job.valid())
                return nullptr;   // (Update lets it go when it is finished)
            e = Entry{};
        }
        if (added || e.Source.expired())
        {
            e.Source = mesh.GetVertexArray();
            e.Version = mesh.GetVersion();
        }
        if (e.Changes || e.Version != mesh.GetVersion())
        {
            e.Changes = true;
            e.Result.reset();
            e.Coming.reset();
            e.Made = {};
            e.Positions = {};
            e.Indices = {};
            return nullptr;
        }
        if (e.Result)
            return e.Result.get();
        if (!e.Job.valid() && !e.Coming && s_Left > 0)
        {
            const std::vector<Vertex>& vertices = mesh.GetVertices();
            const std::vector<uint32_t>& indices = mesh.GetIndices();
            const size_t corners = std::min(s_Left / sizeof(Vertex) + 1, vertices.size() - std::min(e.Positions.size(), vertices.size()));
            e.Positions.reserve(vertices.size());
            for (size_t i = 0, at = e.Positions.size(); i < corners; ++i)
                e.Positions.push_back(vertices[at + i].Position);
            s_Left -= std::min(s_Left, corners * sizeof(Vertex));
            const size_t more = std::min(s_Left / sizeof(uint32_t), indices.size() - std::min(e.Indices.size(), indices.size()));
            e.Indices.reserve(indices.size());
            e.Indices.insert(e.Indices.end(), indices.begin() + e.Indices.size(), indices.begin() + e.Indices.size() + more);
            s_Left -= std::min(s_Left, more * sizeof(uint32_t));
            if (e.Positions.size() == vertices.size() && e.Indices.size() == indices.size())
            {
                e.Job = Threads::Async([p = std::move(e.Positions), ix = std::move(e.Indices)]() { return Build(p, ix); });
                e.Positions = {};
                e.Indices = {};
            }
        }
        return nullptr;
    }

    void ShadowMesh::Update()
    {
        s_Left = kBytesPerFrame;
        ++s_Updates;
        auto& entries = Entries();
        for (auto it = entries.begin(); it != entries.end();)
        {
            Entry& e = it->second;
            const bool gone = e.Source.expired();
            const bool running = e.Job.valid() && e.Job.wait_for(std::chrono::seconds(0)) != std::future_status::ready;
            if (gone && !running)
            {
                it = entries.erase(it);
                continue;
            }
            if (e.Job.valid() && !running)
            {
                e.Made = e.Job.get();
                if (e.Made.Indices.empty())
                    e.Changes = true;   // nothing to draw: leave it to the mesh itself
                else if (!e.Changes)
                {
                    e.Coming = std::make_unique<ShadowMesh>();
                    const uint32_t corners = (uint32_t)e.Made.Positions.size(), indices = (uint32_t)e.Made.Indices.size();
                    // (the other graphics systems have no call for several draws: there is nothing to gain)
                    if (RendererAPI::GetBackend() == RendererAPI::Backend::OpenGL && corners <= Shelf::kCorners / 4 && indices <= Shelf::kIndices / 4)
                    {
                        Shelf& shelf = OpenShelf();
                        if (!shelf.Array || shelf.Corners + corners > Shelf::kCorners || shelf.Indices + indices > Shelf::kIndices)
                            shelf = { MakeArray(Shelf::kCorners, Shelf::kIndices), 0, 0 };
                        e.Coming->m_VertexArray = shelf.Array;
                        e.Coming->m_FirstCorner = shelf.Corners;
                        e.Coming->m_FirstIndex = shelf.Indices;
                        for (uint32_t& index : e.Made.Indices)
                            index += shelf.Corners;
                        shelf.Corners += corners;
                        shelf.Indices += indices;
                    }
                    else
                        e.Coming->m_VertexArray = MakeArray(corners, indices);
                    e.Coming->SetGroups(e.Made.Groups, (uint32_t)e.Made.Indices.size() / 3);
                    e.Uploaded = 0;
                }
                if (e.Changes)
                    e.Made = {};
            }
            if (e.Coming && s_Left > 0)
            {
                CQ_PROFILE_SAMPLE("Shadow Mesh.Upload", Rendering);
                const size_t positions = e.Made.Positions.size() * sizeof(glm::vec3), all = positions + e.Made.Indices.size() * sizeof(uint32_t);
                if (e.Uploaded < positions)
                {
                    const size_t part = std::min(s_Left, positions - e.Uploaded);
                    e.Coming->m_VertexArray->GetVertexBuffers()[0]->SetSubData((const char*)e.Made.Positions.data() + e.Uploaded,
                                                                                   (uint32_t)(e.Coming->m_FirstCorner * sizeof(glm::vec3) + e.Uploaded), (uint32_t)part);
                    e.Uploaded += part;
                    s_Left -= part;
                }
                if (e.Uploaded >= positions && s_Left > 0)
                {
                    const size_t part = std::min(s_Left, all - e.Uploaded);
                    e.Coming->m_VertexArray->Bind();
                    glBufferSubData(GL_ELEMENT_ARRAY_BUFFER, (GLintptr)(e.Coming->m_FirstIndex * sizeof(uint32_t) + e.Uploaded - positions), (GLsizeiptr)part,
                                    (const char*)e.Made.Indices.data() + (e.Uploaded - positions));
                    e.Uploaded += part;
                    s_Left -= part;
                }
                if (e.Uploaded >= all)
                {
                    e.Result = std::move(e.Coming);
                    e.Made = {};
                }
            }
            ++it;
        }
        if (OpenShelf().Array && OpenShelf().Array.use_count() == 1)   // (none of its meshes is left)
            OpenShelf() = {};
    }

    void ShadowMesh::Shutdown()
    {
        Entries().clear();
        OpenShelf() = {};
    }

    void ShadowMesh::SetGroups(const Geometry::Group* groups, uint32_t triangles)
    {
        m_Triangles = triangles;
        m_Used = 0;
        for (int i = 0; i < kGroups; ++i)
        {
            const Geometry::Group& g = groups[i];
            if (!g.Count)
                continue;
            m_First[m_Used] = m_FirstIndex + g.First;
            m_Count[m_Used] = g.Count;
            m_AxisX[m_Used] = g.Axis.x;
            m_AxisY[m_Used] = g.Axis.y;
            m_AxisZ[m_Used] = g.Axis.z;
            // (a little more than the cone: the corners of a small triangle move to the grid of the rasterizer, which turns it a little)
            m_Least[m_Used++] = g.Spread >= 1.0f ? -4.0f : -g.Spread - 0.05f;
        }
    }

    const ShadowMesh::Part& ShadowMesh::PartFor(const glm::mat4& world, const glm::vec3& towardLight) const
    {
        const glm::mat3 turn(world);
        for (size_t i = 0, at = m_LastPart + 1; i < m_Parts.size(); ++i, ++at)
        {
            at = at < m_Parts.size() ? at : 0;
            if (m_Directions[at].Turn == turn && m_Directions[at].Light == towardLight)
            {
                m_LastPart = at;
                return m_Parts[at];
            }
        }
        if (m_Parts.size() < kParts)
        {
            m_Parts.reserve(kParts);   // (their addresses are kept, Known)
            m_Parts.emplace_back();
            m_Directions.emplace_back();
        }
        m_LastPart = m_NextPart++ % kParts;
        Part& part = m_Parts[m_LastPart];
        part.Made = m_NextPart;
        m_Directions[m_LastPart] = { turn, towardLight };
        // The front of a triangle in the light's view: (world e1 x world e2) . L = det(world) (e1 x e2) . (inverse(world) L), so the light's direction in
        // the object is the adjugate times L (its sign turns with a mirrored object, as the winding does)
        const glm::vec3 light(glm::dot(glm::cross(turn[1], turn[2]), towardLight), glm::dot(glm::cross(turn[2], turn[0]), towardLight),
                              glm::dot(glm::cross(turn[0], turn[1]), towardLight));
        const float length = glm::length(light);
        const bool known = HasGroups() && length > 1e-20f && std::isfinite(length);
        const glm::vec3 to = known ? light / length : glm::vec3(0.0f);
        const float all = known ? 0.0f : 8.0f;   // every group
        for (int i = 0; i < kGroups; ++i)
            part.On.On[i] = m_AxisX[i] * to.x + m_AxisY[i] * to.y + m_AxisZ[i] * to.z + all > m_Least[i];
        MakeRuns(part);
        return part;
    }

    void ShadowMesh::MakeRuns(Part& part) const
    {
        // Groups side by side in the index buffer are one draw; a gap this short is cheaper drawn than skipped
        constexpr uint32_t kGap = 3 * 256;
        int runs = -1;
        uint32_t end = 0;
        for (int i = 0; i < m_Used; ++i)
        {
            if (!part.On.On[i])
                continue;
            if (runs < 0 || m_First[i] > end + kGap)
            {
                ++runs;
                part.Counts[runs] = 0;
                part.Offsets[runs] = (const void*)(uintptr_t)(m_First[i] * sizeof(uint32_t));
                end = m_First[i];
            }
            part.Counts[runs] += (int32_t)(m_First[i] + m_Count[i] - end);
            end = m_First[i] + m_Count[i];
        }
        part.Runs = runs + 1;
    }

    uint32_t ShadowMesh::CountTriangles(const Facing& facing) const
    {
        uint32_t n = 0;
        for (int i = 0; i < m_Used; ++i)
            n += facing.On[i] ? m_Count[i] / 3 : 0;
        return n;
    }

    bool ShadowMesh::HasGroups() const { return m_Triangles >= kLeastFacingTriangles; }

    namespace
    {
        void DrawRuns(const int32_t* counts, const void* const* offsets, int runs)
        {
            if (runs == 0)
                return;
            PassSplit::BeforeDraw(nullptr, runs);
            if (runs > 1 && RendererAPI::GetBackend() == RendererAPI::Backend::OpenGL)   // (the other graphics systems have no such call)
                glMultiDrawElements(GL_TRIANGLES, counts, GL_UNSIGNED_INT, offsets, runs);
            else
                for (int i = 0; i < runs; ++i)
                    glDrawElements(GL_TRIANGLES, counts[i], GL_UNSIGNED_INT, offsets[i]);
        }
    }

    const ShadowMesh::Part& ShadowMesh::PartFor(const glm::mat4& world, const glm::vec3& towardLight, Known* known) const
    {
        const Part& part = known && known->Of && known->Of->Made == known->Made ? *known->Of : PartFor(world, towardLight);
        if (known)
            *known = { &part, part.Made };
        return part;
    }

    void ShadowMesh::DrawFacing(const glm::mat4& world, const glm::vec3& towardLight, Known* known) const
    {
        if (!HasGroups())
            return DrawAll();
        const Part& part = PartFor(world, towardLight, known);
        DrawRuns(part.Counts, part.Offsets, part.Runs);
    }

    void ShadowMesh::AddFacing(Batch& batch, const glm::mat4& world, const glm::vec3& towardLight, Known* known) const
    {
        if (batch.Array != m_VertexArray.get() || batch.Counts.size() >= kGroups)
        {
            batch.Flush();
            batch.Array = m_VertexArray.get();
        }
        const auto add = [&](int32_t count, const void* offset)
        {
            if (!batch.Counts.empty() && (const char*)batch.Offsets.back() + batch.Counts.back() * sizeof(uint32_t) == offset)
                batch.Counts.back() += count;
            else
            {
                batch.Counts.push_back(count);
                batch.Offsets.push_back(offset);
            }
        };
        if (!HasGroups())
            return add((int32_t)(m_Triangles * 3), (const void*)(uintptr_t)(m_FirstIndex * sizeof(uint32_t)));
        const Part& part = PartFor(world, towardLight, known);
        for (int i = 0; i < part.Runs; ++i)
            add(part.Counts[i], part.Offsets[i]);
    }

    void ShadowMesh::Batch::Flush()
    {
        if (!Counts.empty())
        {
            Array->Bind();
            DrawRuns(Counts.data(), Offsets.data(), (int)Counts.size());
        }
        Counts.clear();
        Offsets.clear();
    }

    void ShadowMesh::DrawAll(uint32_t instances) const
    {
        PassSplit::BeforeDraw(nullptr, 1);
        if (instances > 0)
            glDrawElementsInstanced(GL_TRIANGLES, (GLsizei)(m_Triangles * 3), GL_UNSIGNED_INT, (const void*)(uintptr_t)(m_FirstIndex * sizeof(uint32_t)), (GLsizei)instances);
        else
            glDrawElements(GL_TRIANGLES, (GLsizei)(m_Triangles * 3), GL_UNSIGNED_INT, (const void*)(uintptr_t)(m_FirstIndex * sizeof(uint32_t)));
    }

    void ShadowMesh::Draw(const Facing& facing, uint32_t instances) const
    {
        static Part part;
        part.On = facing;
        MakeRuns(part);
        if (part.Runs == 0)
            return;
        PassSplit::BeforeDraw(nullptr, part.Runs);
        for (int i = 0; i < part.Runs; ++i)
            glDrawElementsInstanced(GL_TRIANGLES, part.Counts[i], GL_UNSIGNED_INT, part.Offsets[i], (GLsizei)instances);
    }
}
