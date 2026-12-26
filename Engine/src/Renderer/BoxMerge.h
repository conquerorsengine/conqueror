#pragma once

#include <glm/glm.hpp>

#include <cstddef>
#include <limits>
#include <utility>
#include <vector>

namespace Conqueror
{
    // Joins boxes until few enough are left, always the two whose union adds the least volume (of equal pairs the first one). Comparing every pair before every join
    // took 0.7 ms a frame with a hundred walking characters; here each box remembers its cheapest partner among those behind it, and a join asks again only
    // where it changed something. The same pairs in the same order
    class BoxMerge
    {
    public:
        void Clear()
        {
            m_Boxes.clear();
            m_Known = false;
        }
        void Add(const glm::vec3& lo, const glm::vec3& hi) { m_Boxes.push_back({ lo, hi, Volume(lo, hi), 0.0f, 0 }); }
        size_t Count() const { return m_Boxes.size(); }
        const glm::vec3& Lo(size_t i) const { return m_Boxes[i].Lo; }
        const glm::vec3& Hi(size_t i) const { return m_Boxes[i].Hi; }

        // The pair to join, the smaller index first. At least two boxes
        std::pair<size_t, size_t> Cheapest()
        {
            if (!m_Known)
                for (size_t i = 0; i < m_Boxes.size(); ++i)
                    Ask(i);
            m_Known = true;
            std::pair<size_t, size_t> best(0, 1);
            float cost = std::numeric_limits<float>::max();
            for (size_t i = 0; i + 1 < m_Boxes.size(); ++i)
                if (m_Boxes[i].Cost < cost)
                {
                    cost = m_Boxes[i].Cost;
                    best = { i, m_Boxes[i].Partner };
                }
            return best;
        }

        // a (< b) becomes the union. inOrder: the boxes behind b move up by one; otherwise the last one takes b's place
        void Join(size_t a, size_t b, bool inOrder)
        {
            Box& to = m_Boxes[a];
            to.Lo = glm::min(to.Lo, m_Boxes[b].Lo);
            to.Hi = glm::max(to.Hi, m_Boxes[b].Hi);
            to.Volume = Volume(to.Lo, to.Hi);
            const size_t last = m_Boxes.size() - 1;
            if (inOrder)
                m_Boxes.erase(m_Boxes.begin() + (std::ptrdiff_t)b);
            else
            {
                m_Boxes[b] = m_Boxes[last];
                m_Boxes.pop_back();
            }
            if (!m_Known)
                return;
            for (size_t i = 0; i < m_Boxes.size(); ++i)
            {
                Box& box = m_Boxes[i];
                if (i == a || (!inOrder && (i == b || box.Partner == last)) || box.Partner == a || box.Partner == b)
                {
                    Ask(i);
                    continue;
                }
                if (inOrder && box.Partner > b)
                    --box.Partner;
                if (i < a)
                    Offer(i, a);
                if (!inOrder && i < b && b < m_Boxes.size())
                    Offer(i, b);
            }
        }

    private:
        struct Box { glm::vec3 Lo, Hi; float Volume, Cost; size_t Partner; };
        static float Volume(const glm::vec3& lo, const glm::vec3& hi)
        {
            const glm::vec3 d = glm::max(hi - lo, glm::vec3(0.05f));
            return d.x * d.y * d.z;
        }
        float CostOf(size_t i, size_t k) const
        {
            return Volume(glm::min(m_Boxes[i].Lo, m_Boxes[k].Lo), glm::max(m_Boxes[i].Hi, m_Boxes[k].Hi)) - m_Boxes[i].Volume - m_Boxes[k].Volume;
        }
        void Ask(size_t i)
        {
            float cost = std::numeric_limits<float>::max();
            size_t partner = i + 1;
            for (size_t k = i + 1; k < m_Boxes.size(); ++k)
                if (const float c = CostOf(i, k); c < cost)
                {
                    cost = c;
                    partner = k;
                }
            m_Boxes[i].Cost = cost;
            m_Boxes[i].Partner = partner;
        }
        void Offer(size_t i, size_t k)
        {
            const float c = CostOf(i, k);
            if (c < m_Boxes[i].Cost || (c == m_Boxes[i].Cost && k < m_Boxes[i].Partner))
            {
                m_Boxes[i].Cost = c;
                m_Boxes[i].Partner = k;
            }
        }
        std::vector<Box> m_Boxes;
        bool m_Known = false;
    };
}
