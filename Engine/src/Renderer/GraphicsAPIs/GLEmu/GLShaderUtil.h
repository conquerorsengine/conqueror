#pragma once

// The shared GLSL transforms of the GL translation layers (VkGL, DxGL)

#include <algorithm>
#include <cstdint>
#include <regex>
#include "GLSourceScan.h"
#include <string>
#include <vector>

namespace Conqueror::GLEmu
{
    inline size_t MatchingBracket(const std::string& s, size_t open)
    {
        int depth = 0;
        for (size_t i = open; i < s.size(); ++i)
        {
            if (s[i] == '[')
                ++depth;
            else if (s[i] == ']' && --depth == 0)
                return i;
        }
        return std::string::npos;
    }

    // Turns large combined sampler arrays (sampler2D u_Textures[32]) into a separate texture array + a single sampler:
    //   uniform texture2D u_Textures_cqtex[32]; uniform sampler u_Textures_cqsmp;
    //   u_Textures[i] -> sampler2D(u_Textures_cqtex[i], u_Textures_cqsmp)
    // Direct3D 11 and Metal support at most 16 samplers per stage. Without a group size all textures in the array use the same
    // sampler state (that of the first valid texture in the draw). With one (kSamplerGroup) every so many neighbouring elements have
    // their own sampler, u_Textures[6] -> sampler2D(u_Textures_cqtex[6], u_Textures_cqsmp1), taken from the group's first valid
    // texture: Renderer2D puts textures with the same filter / wrap mode into the same group, so each keeps its own (an array read
    // with an index that is not a plain number keeps the single sampler)
    constexpr uint32_t kSamplerGroup = 4;

    // The plain number between the brackets at "open" (-1: something else)
    inline int LiteralIndex(const std::string& s, size_t open, size_t close)
    {
        int value = -1;
        for (size_t i = open + 1; i < close; ++i)
        {
            if (s[i] >= '0' && s[i] <= '9' && value < 100000 && (value < 0 || (s[i - 1] >= '0' && s[i - 1] <= '9')))
                value = std::max(value, 0) * 10 + (s[i] - '0');
            else if (s[i] != ' ' && s[i] != '\t')
                return -1;
        }
        return value;
    }

    inline std::string SplitLargeSamplerArrays(const std::string& src, uint32_t maxCombined, uint32_t group = 0)
    {
        // (text scanning, not std::regex: see GLSourceScan.h)
        struct Found
        {
            std::string Type, Name;
            uint32_t Count;
        };
        std::vector<Found> found;
        {
            Scan::SamplerDecl d;
            size_t from = 0;
            while (Scan::FindSamplerArrayDecl(src, from, d))
            {
                const uint32_t count = (uint32_t)d.Count;
                if (count > maxCombined)
                    found.push_back({ d.Type, d.Name, count });
                from = d.End;
            }
        }
        std::string s = src;
        for (const auto& f : found)
        {
            // Groups only if every use has a plain index
            bool grouped = group > 0;
            {
                size_t from = 0, use = 0, end = 0;
                while (grouped && Scan::FindIndexedUse(s, f.Name, from, use, end))
                {
                    const size_t close = MatchingBracket(s, end - 1);
                    Scan::SamplerDecl d;
                    const bool declaration = Scan::FindSamplerArrayDecl(s, 0, d, &f.Name, &f.Type) && use >= d.Start && use < d.End;
                    if (close == std::string::npos || (!declaration && LiteralIndex(s, end - 1, close) < 0))
                        grouped = false;
                    from = end;
                }
            }
            std::string samplers;
            if (grouped)
                for (uint32_t g = 0; g * group < f.Count; ++g)
                    samplers += " uniform sampler " + f.Name + "_cqsmp" + std::to_string(g) + ";";
            else
                samplers = " uniform sampler " + f.Name + "_cqsmp;";
            const std::string texType = f.Type == "samplerCube" ? "textureCube" : f.Type == "isampler2D" ? "itexture2D" : f.Type == "usampler2D" ? "utexture2D" : "texture2D";
            {
                Scan::SamplerDecl d;
                if (Scan::FindSamplerArrayDecl(s, 0, d, &f.Name, &f.Type))
                    s = s.substr(0, d.Start) + "uniform " + texType + " " + f.Name + "_cqtex[" + std::to_string(f.Count) + "];" + samplers + s.substr(d.End);
            }
            std::string out;
            size_t pos = 0;
            size_t at = 0, matchEnd = 0;
            while (Scan::FindIndexedUse(s, f.Name, pos, at, matchEnd))
            {
                const size_t open = matchEnd - 1;
                const size_t close = MatchingBracket(s, open);
                if (close == std::string::npos)
                    break;
                out += s.substr(pos, at - pos);
                out += f.Type + "(" + f.Name + "_cqtex" + s.substr(open, close - open + 1) + ", " + f.Name + "_cqsmp" +
                       (grouped ? std::to_string((uint32_t)LiteralIndex(s, open, close) / group) : std::string()) + ")";
                pos = close + 1;
            }
            out += s.substr(pos);
            s = out;
        }
        return s;
    }

    // Fixed-state shared samplers for the engine textures (Direct3D 11 / 12, Metal and WebGPU bind 16 samplers per stage;
    // the texture limit is 31 - 128). The engine's lighting textures (BRDF LUT, planar reflection, APV, Ray Traced GI atlases, IBL and reflection
    // probe cube maps) are always set up with the same state in the engine: they are turned into a separate texture + the group's single sampler, the layer gives
    // the fixed state (like Unreal's View.SharedBilinearClampedSampler). PBR / Terrain go from 19 - 22 combined samplers down to 9 - 10,
    // so the reflection probe, APV, planar reflection and dynamic GI are sampled on these APIs too. Groups (SamplerBinding::FixedSampler):
    //   0: linear, clamp to edge, no mips (the engine's GL_LINEAR + GL_CLAMP_TO_EDGE textures; those read with texelFetch use no sampler)
    //   1: trilinear (with mips), clamp to edge (prefiltered cube maps: IBL, reflection probes)
    //   uniform sampler2D u_BRDFLUT;   ->  uniform sampler cqsmp_fixed0; uniform texture2D u_BRDFLUT_cqgt0;
    //   u_BRDFLUT                      ->  sampler2D(u_BRDFLUT_cqgt0, cqsmp_fixed0)
    enum class FixedSamplerKind : int
    {
        LinearClamp = 0,
        TrilinearClamp = 1,
        Count
    };

    struct GroupedSampler
    {
        const char* Name;
        FixedSamplerKind Kind;
    };

    inline const std::vector<GroupedSampler>& EngineGroupedSamplers()
    {
        static const std::vector<GroupedSampler> s_List = {
            { "u_BRDFLUT", FixedSamplerKind::LinearClamp },             // EnvironmentMap::GetBRDFLUT: LINEAR, CLAMP_TO_EDGE
            { "u_PlanarReflection", FixedSamplerKind::LinearClamp },    // the planar reflection target (Scene.cpp): LINEAR, CLAMP_TO_EDGE, 1 mip
            { "u_GIIrradiance", FixedSamplerKind::LinearClamp },        // RayTracedGI MakeTexture(linear): LINEAR, CLAMP_TO_EDGE
            { "u_GIDistance", FixedSamplerKind::LinearClamp },
            { "u_GIProbeData", FixedSamplerKind::LinearClamp },         // texelFetch
            { "u_APVPositionTex", FixedSamplerKind::LinearClamp },      // texelFetch
            { "u_APVSHTex", FixedSamplerKind::LinearClamp },            // texelFetch
            // TAA with an upscaler: sixteen textures in the resolve program and the map of the regions in its vertex stage (one sampler more than Direct3D 11
            // has); these are read with texelFetch only
            { "u_RegionMask", FixedSamplerKind::LinearClamp },
            { "u_ExactShare", FixedSamplerKind::LinearClamp },
            { "u_ExactPrevShare", FixedSamplerKind::LinearClamp },
            { "u_InternalMask", FixedSamplerKind::LinearClamp },
            { "u_ShadowHistory", FixedSamplerKind::LinearClamp },
            { "u_IBLPrefiltered", FixedSamplerKind::TrilinearClamp },   // EnvironmentMap prefiltered: LINEAR_MIPMAP_LINEAR, CLAMP_TO_EDGE
            { "u_ReflectionProbes", FixedSamplerKind::TrilinearClamp }, // the prefiltered cubes of the captured EnvironmentMaps
        };
        return s_List;
    }

    // if it is a "<name>_cqgt<k>" separate texture, the group's sampler kind (k), otherwise -1; glName the uniform
    // name on the GL side
    inline int GroupedSamplerKindOf(const std::string& name, std::string* glName = nullptr)
    {
        if (name.size() < 7 || name.compare(name.size() - 6, 5, "_cqgt") != 0)
            return -1;
        const char k = name.back();
        if (k < '0' || k >= (char)('0' + (int)FixedSamplerKind::Count))
            return -1;
        if (glName)
            *glName = name.substr(0, name.size() - 6);
        return k - '0';
    }

    inline std::string GroupedSamplerName(int kind) { return "cqsmp_fixed" + std::to_string(kind); }

    inline std::string GroupEngineSamplers(const std::string& src)
    {
        std::string s = src;
        bool declared[(int)FixedSamplerKind::Count] = {};
        for (const auto& g : EngineGroupedSamplers())
        {
            Scan::SamplerDecl m;
            if (!Scan::FindNamedSamplerDecl(s, g.Name, m))
                continue;
            const int kind = (int)g.Kind;
            const std::string type = m.Type;
            const std::string array = m.Array;
            const std::string tex = std::string(g.Name) + "_cqgt" + std::to_string(kind);
            const std::string smp = GroupedSamplerName(kind);
            // The group's sampler at the place of the first member's declaration (every use comes after its own declaration, and
            // that one after this)
            const std::string repl = (declared[kind] ? std::string() : "uniform sampler " + smp + "; ") + "uniform " +
                                     (type == "samplerCube" ? "textureCube " : "texture2D ") + tex + array + ";";
            declared[kind] = true;
            s = s.substr(0, m.Start) + repl + s.substr(m.End);
            // Uses: for an array u_X[i] -> type(u_X_cqgtk[i], smp), otherwise u_X -> type(u_X_cqgtk, smp)
            const std::string gname = g.Name;
            std::string out;
            size_t pos = 0;
            for (;;)
            {
                const size_t ua = Scan::FindWholeWord(s, gname, pos);
                if (ua == std::string::npos)
                    break;
                size_t end = ua + gname.size();
                std::string index;
                if (!array.empty())
                {
                    size_t open = end;
                    while (open < s.size() && (s[open] == ' ' || s[open] == '\t'))
                        ++open;
                    if (open >= s.size() || s[open] != '[')
                    {
                        // The array itself (use without an index): cannot be converted, left as is (the compiler shows the
                        // error)
                        out += s.substr(pos, end - pos);
                        pos = end;
                        continue;
                    }
                    const size_t close = MatchingBracket(s, open);
                    if (close == std::string::npos)
                        break;
                    index = s.substr(open, close - open + 1);
                    end = close + 1;
                }
                out += s.substr(pos, ua - pos) + type + "(" + tex + index + ", " + smp + ")";
                pos = end;
            }
            out += s.substr(pos);
            s = out;
        }
        return s;
    }
}
