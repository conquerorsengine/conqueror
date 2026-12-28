#include "Renderer/ContentChanges.h"

#include <atomic>

namespace Conqueror::ContentChanges
{
    namespace
    {
        std::atomic<uint32_t> s_Count{ 0 };
    }

    void Note() { s_Count.fetch_add(1, std::memory_order_relaxed); }
    uint32_t Count() { return s_Count.load(std::memory_order_relaxed); }
}
