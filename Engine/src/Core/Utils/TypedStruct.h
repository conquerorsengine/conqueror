#pragma once

namespace Conqueror
{
    // A Vulkan / OpenXR structure with its type field set and everything else zero:  VkSubmitInfo si = TypedStruct<VkSubmitInfo>(VK_STRUCTURE_TYPE_SUBMIT_INFO);
    // The short form VkSubmitInfo si{ VK_STRUCTURE_TYPE_SUBMIT_INFO } means the same, but compilers warn about every field it leaves out
    template<typename T, typename TypeEnum>
    constexpr T TypedStruct(TypeEnum type)
    {
        T s{};
        if constexpr (requires { s.sType; })
            s.sType = type;
        else
            s.type = type;
        return s;
    }
}
