#pragma once

#include <cstddef>
#include <cstdint>

// Tint bridge (TintBridge.cpp): SPIR-V words -> WGSL text. On success 1 and *wgsl (released with cq_tint_free), on error 0 and
// *error. Combined texture + samplers are split: the texture keeps its SPIR-V binding, the sampler gets samplerOffset + binding
// (combinedBindings: the combined sampler bindings in set 0; so that the vertex and fragment stages use the same number).
extern "C"
{
    int cq_tint_spirv_to_wgsl(const uint32_t* words, size_t count, const uint32_t* combinedBindings, size_t combinedCount,
                              uint32_t samplerOffset, char** wgsl, char** error);
    void cq_tint_free(char* p);
}
