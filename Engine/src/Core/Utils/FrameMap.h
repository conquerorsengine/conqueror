#pragma once

#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace Conqueror
{
    // A map from 64 bit keys that is filled again every frame: the values lie one after the other in the order they came, clear() keeps the memory. A std::unordered_map
    // allocates and frees a node for every object in every frame, and a walk over it jumps through the memory.
    // Like std::vector and unlike std::unordered_map, an insertion moves the values: no reference or iterator stays valid over one. There is no erase
    template<typename Value>
    class FrameMap
    {
    public:
        using Item = std::pair<uint64_t, Value>;
        using iterator = Item*;
        using const_iterator = const Item*;

        iterator begin() { return m_Items.data(); }
        iterator end() { return m_Items.data() + m_Items.size(); }
        const_iterator begin() const { return m_Items.data(); }
        const_iterator end() const { return m_Items.data() + m_Items.size(); }
        bool empty() const { return m_Items.empty(); }
        size_t size() const { return m_Items.size(); }

        void clear()
        {
            if (m_Items.empty())
                return;
            m_Items.clear();
            m_Places.assign(m_Places.size(), 0u);
        }

        iterator find(uint64_t key)
        {
            const uint32_t item = Look(key);
            return item ? begin() + (item - 1) : end();
        }
        const_iterator find(uint64_t key) const
        {
            const uint32_t item = Look(key);
            return item ? begin() + (item - 1) : end();
        }
        size_t count(uint64_t key) const { return Look(key) ? 1 : 0; }

        Value& operator[](uint64_t key)
        {
            if (const uint32_t item = Look(key))
                return m_Items[item - 1].second;
            if ((m_Items.size() + 1) * 2 > m_Places.size())   // at most half full
            {
                m_Places.assign(m_Places.empty() ? 64 : m_Places.size() * 2, 0u);
                for (size_t i = 0; i < m_Items.size(); ++i)
                    Put(m_Items[i].first, (uint32_t)i + 1);
            }
            m_Items.emplace_back(key, Value{});
            Put(key, (uint32_t)m_Items.size());
            return m_Items.back().second;
        }

    private:
        size_t Start(uint64_t key) const
        {
            key ^= key >> 32;
            key *= 0x9E3779B97F4A7C15ull;
            return (size_t)(key >> 32) & (m_Places.size() - 1);
        }
        uint32_t Look(uint64_t key) const   // the item's number from 1, 0: not there
        {
            if (m_Items.empty())
                return 0;
            for (size_t i = Start(key);; i = (i + 1) & (m_Places.size() - 1))
                if (const uint32_t item = m_Places[i]; !item || m_Items[item - 1].first == key)
                    return item;
        }
        void Put(uint64_t key, uint32_t item)
        {
            size_t i = Start(key);
            while (m_Places[i])
                i = (i + 1) & (m_Places.size() - 1);
            m_Places[i] = item;
        }

        std::vector<Item> m_Items;
        std::vector<uint32_t> m_Places;   // open addressing, a power of two: the item's number from 1, 0: free
    };
}
