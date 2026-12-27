// SPIR-V -> WGSL (Google Tint, Apache 2.0; built from the Dawn source tree, CQ_DAWN_DIR). The rest of the engine does not see Tint's
// internal headers: only this C interface (TintBridge.h). Built as a separate small library (CQTintBridge) with Tint's include paths.

#include "TintBridge.h"

#include "src/tint/lang/core/ir/module.h"
#include "src/tint/lang/spirv/reader/reader.h"
#include "src/tint/lang/wgsl/writer/writer.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <sstream>
#include <string>
#include <vector>

namespace
{
    char* Dup(const std::string& s)
    {
        char* p = static_cast<char*>(std::malloc(s.size() + 1));
        if (p)
            std::memcpy(p, s.c_str(), s.size() + 1);
        return p;
    }

    // WGSL has no infinity and no NaN. One as a constant (a shader's 1.0 / 0.0, also in a branch that never runs) ends the whole program inside Tint: the
    // greatest number, or 0 for NaN, in its place
    void FiniteConstants(std::vector<uint32_t>& spirv)
    {
        constexpr uint32_t kTypeFloat = 22, kConstant = 43, kSpecConstant = 50;
        std::vector<uint32_t> singles, halves;   // the ids of the types
        for (size_t i = 5; i < spirv.size();)
        {
            const uint32_t length = spirv[i] >> 16, op = spirv[i] & 0xffffu;
            if (length == 0 || i + length > spirv.size())
                return;
            const auto of = [&](const std::vector<uint32_t>& types) { return std::find(types.begin(), types.end(), spirv[i + 1]) != types.end(); };
            if (op == kTypeFloat && length >= 3)
                (spirv[i + 2] == 32 ? singles : halves).push_back(spirv[i + 1]);
            else if ((op == kConstant || op == kSpecConstant) && length == 4)
            {
                uint32_t& v = spirv[i + 3];
                if (of(singles) && (v & 0x7f800000u) == 0x7f800000u)
                    v = (v & 0x007fffffu) ? 0u : (v & 0x80000000u) | 0x7f7fffffu;
                else if (of(halves) && (v & 0x7c00u) == 0x7c00u)
                    v = (v & 0x03ffu) ? 0u : (v & 0xffff8000u) | 0x7bffu;
            }
            i += length;
        }
    }
}

extern "C" int cq_tint_spirv_to_wgsl(const uint32_t* words, size_t count, const uint32_t* combinedBindings, size_t combinedCount,
                                     uint32_t samplerOffset, char** wgsl, char** error)
{
    *wgsl = nullptr;
    *error = nullptr;
    std::vector<uint32_t> spirv(words, words + count);
    FiniteConstants(spirv);
    tint::spirv::reader::Options readerOptions;
    for (size_t i = 0; i < combinedCount; ++i)
        readerOptions.sampler_mappings.insert({ tint::BindingPoint{ 0, combinedBindings[i] }, tint::BindingPoint{ 0, samplerOffset + combinedBindings[i] } });
    auto ir = tint::spirv::reader::ReadIR(spirv, readerOptions);
    if (ir != tint::Success)
    {
        std::stringstream ss;
        ss << ir.Failure();
        *error = Dup("SPIR-V: " + ss.str());
        return 0;
    }
    tint::wgsl::writer::Options writerOptions;
    // Uses the GLSL derivative functions in non-uniform control flow too (WGSL's uniformity check
    // would reject it)
    writerOptions.allow_non_uniform_derivatives = true;
    auto out = tint::wgsl::writer::WgslFromIR(ir.Get(), writerOptions);
    if (out != tint::Success)
    {
        std::stringstream ss;
        ss << out.Failure();
        *error = Dup("WGSL: " + ss.str());
        return 0;
    }
    *wgsl = Dup(out->wgsl);
    return *wgsl != nullptr;
}

extern "C" void cq_tint_free(char* p)
{
    std::free(p);
}
