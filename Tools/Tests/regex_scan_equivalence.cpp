// Checks that the text scanners of GLSourceScan.h / GLShaderUtil.h return exactly what the std::regex code they replaced returned.
//   g++ -O2 -std=c++20 -I Engine/src -I Tools/Tests Tools/Tests/regex_scan_equivalence.cpp -o scan_eq
//   ./scan_eq <shader folder> [random runs]
#include <algorithm>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include "Renderer/GraphicsAPIs/GLEmu/GLShaderUtil.h"
#include "regex_scan_old/GLShaderUtilOld.h"

namespace
{
    namespace Scan = Conqueror::GLEmu::Scan;
    int g_Fail = 0, g_Checked = 0;
    int g_Inits = 0, g_Layouts = 0, g_Splits = 0, g_Groups = 0;   // how many sources really contained something to match (the test must not pass on empty results)

    void Check(bool ok, const char* what, const std::string& src)
    {
        ++g_Checked;
        if (ok)
            return;
        if (++g_Fail <= 5)
        {
            std::cout << "MISMATCH in " << what << "\n";
            std::ofstream("scan_eq_fail_" + std::to_string(g_Fail) + ".txt") << src;
        }
    }

    // ---- the previous code (std::regex), copied from GLReflect.cpp ----
    std::string PatchOld(const std::string& src)
    {
        std::string s = src;
        std::regex versionRe(R"(#version[^\n]*)");
        std::smatch vm;
        const bool v460 = std::regex_search(s, vm, versionRe) && vm.str().find("460") != std::string::npos;
        if (std::regex_search(s, versionRe))
            s = std::regex_replace(s, versionRe, v460 ? "#version 460" : "#version 450", std::regex_constants::format_first_only);
        else
            s = "#version 450\n" + s;
        s = std::regex_replace(s, std::regex(R"(\bgl_VertexID\b)"), "gl_VertexIndex");
        s = std::regex_replace(s, std::regex(R"(\bgl_InstanceID\b)"), "gl_InstanceIndex");
        return s;
    }
    std::string PatchNew(const std::string& src)
    {
        std::string s = src;
        const size_t versionAt = s.find("#version");
        if (versionAt != std::string::npos)
        {
            size_t lineEnd = s.find('\n', versionAt);
            if (lineEnd == std::string::npos)
                lineEnd = s.size();
            const bool v460 = s.substr(versionAt, lineEnd - versionAt).find("460") != std::string::npos;
            s.replace(versionAt, lineEnd - versionAt, v460 ? "#version 460" : "#version 450");
        }
        else
            s = "#version 450\n" + s;
        s = Scan::ReplaceWholeWord(s, "gl_VertexID", "gl_VertexIndex");
        s = Scan::ReplaceWholeWord(s, "gl_InstanceID", "gl_InstanceIndex");
        return s;
    }

    using Init = std::vector<std::string>;
    Init InitsOld(const std::string& src)
    {
        Init out;
        static const std::regex s_Init(R"(\buniform\s+(?:(?:lowp|mediump|highp)\s+)?(float|int|uint|bool|vec[234]|ivec[234]|uvec[234]|bvec[234])\s+(\w+)\s*=\s*([^;]+);)");
        for (std::sregex_iterator m(src.begin(), src.end(), s_Init), end; m != end; ++m)
            out.push_back((*m)[1].str() + "|" + (*m)[2].str() + "|" + (*m)[3].str());
        return out;
    }
    Init InitsNew(const std::string& src)
    {
        Init out;
        for (const auto& m : Scan::FindUniformInitializers(src))
            out.push_back(m.Type + "|" + m.Name + "|" + m.Expr);
        return out;
    }
    Init LayoutOld(const std::string& src)
    {
        Init out;
        static const std::regex s_LayoutUniform(
            R"(layout\s*\(([^)]*)\)\s*(?:(?:readonly|writeonly|coherent|volatile|restrict)\s+)*uniform\s+(?:(?:readonly|writeonly|coherent|volatile|restrict|lowp|mediump|highp)\s+)*\w+\s+(\w+))");
        for (std::sregex_iterator m(src.begin(), src.end(), s_LayoutUniform), end; m != end; ++m)
            out.push_back((*m)[1].str() + "|" + (*m)[2].str());
        return out;
    }
    Init LayoutNew(const std::string& src)
    {
        Init out;
        for (const auto& m : Scan::FindLayoutUniforms(src))
            out.push_back(m.Qualifiers + "|" + m.Name);
        return out;
    }

    std::string HlslOld(const std::string& hlsl)
    {
        static const std::regex s_IsNan(R"(\bisnan\s*\()"), s_IsInf(R"(\bisinf\s*\()");
        const bool nan = std::regex_search(hlsl, s_IsNan), inf = std::regex_search(hlsl, s_IsInf);
        if (!nan && !inf)
            return hlsl;
        std::string out = std::regex_replace(hlsl, s_IsNan, "cq_isnan(");
        out = std::regex_replace(out, s_IsInf, "cq_isinf(");
        return std::string(nan ? "N" : "-") + (inf ? "I" : "-") + out;
    }
    std::string HlslNew(const std::string& hlsl)
    {
        const bool nan = Scan::HasCall(hlsl, "isnan"), inf = Scan::HasCall(hlsl, "isinf");
        if (!nan && !inf)
            return hlsl;
        std::string out = Scan::ReplaceCall(hlsl, "isnan", "cq_isnan(");
        out = Scan::ReplaceCall(out, "isinf", "cq_isinf(");
        return std::string(nan ? "N" : "-") + (inf ? "I" : "-") + out;
    }

    void CheckAll(const std::string& src, const char* what)
    {
        Check(HlslOld(src) == HlslNew(src), "HLSL isnan / isinf", src);
        Check(PatchOld(src) == PatchNew(src), "patch (version, gl_VertexID, gl_InstanceID)", src);
        Check(InitsOld(src) == InitsNew(src), "uniform initializers", src);
        Check(LayoutOld(src) == LayoutNew(src), "layout uniforms", src);
        Check(OldGL::SplitLargeSamplerArrays(src, 8) == Conqueror::GLEmu::SplitLargeSamplerArrays(src, 8), "SplitLargeSamplerArrays", src);
        Check(OldGL::SplitLargeSamplerArrays(src, 0) == Conqueror::GLEmu::SplitLargeSamplerArrays(src, 0), "SplitLargeSamplerArrays (all arrays)", src);
        Check(OldGL::GroupEngineSamplers(src) == Conqueror::GLEmu::GroupEngineSamplers(src), "GroupEngineSamplers", src);
        if (!InitsNew(src).empty()) ++g_Inits;
        if (!LayoutNew(src).empty()) ++g_Layouts;
        if (Conqueror::GLEmu::SplitLargeSamplerArrays(src, 0) != src) ++g_Splits;
        if (Conqueror::GLEmu::GroupEngineSamplers(src) != src) ++g_Groups;
        (void)what;
    }

    // ---- a sampler per group of array elements (the 2D batch draw on Direct3D, Metal and Vulkan devices with few samplers) ----
    void CheckSamplerGroups()
    {
        using Conqueror::GLEmu::SplitLargeSamplerArrays;
        const std::string plain = "uniform sampler2D u_Textures[10];\nvec4 a = texture(u_Textures[0], uv) + texture(u_Textures[ 9 ], uv) + texture(u_Textures[4], uv);\n";
        const std::string split = SplitLargeSamplerArrays(plain, 8, 4);
        Check(split == "uniform texture2D u_Textures_cqtex[10]; uniform sampler u_Textures_cqsmp0; uniform sampler u_Textures_cqsmp1; uniform sampler u_Textures_cqsmp2;\n"
                       "vec4 a = texture(sampler2D(u_Textures_cqtex[0], u_Textures_cqsmp0), uv) + texture(sampler2D(u_Textures_cqtex[ 9 ], u_Textures_cqsmp2), uv) + "
                       "texture(sampler2D(u_Textures_cqtex[4], u_Textures_cqsmp1), uv);\n",
              "sampler groups: " , split);
        // An index that is not a plain number: one sampler for the whole array, as without groups
        for (const char* index : { "i", "i + 1", "1 2", "int(v_Slot)", "" })
        {
            const std::string src = "uniform sampler2D u_Textures[10];\nvec4 a = texture(u_Textures[0], uv) + texture(u_Textures[" + std::string(index) + "], uv);\n";
            Check(SplitLargeSamplerArrays(src, 8, 4) == SplitLargeSamplerArrays(src, 8), "sampler groups with a computed index", src);
        }
        const std::string small = "uniform sampler2D u_Textures[8];\nvec4 a = texture(u_Textures[0], uv);\n";
        Check(SplitLargeSamplerArrays(small, 8, 4) == small, "a small array stays as it is", small);
    }

    // ---- random sources made of the pieces the patterns look at ----
    std::string RandomSource(std::mt19937& rng)
    {
        static const char* ws[] = { " ", "  ", "\t", "\n", " \n ", "\r\n", "" };
        static const char* pieces[] = {
            "layout", "uniform", "(", ")", "binding = 3", "std140", "location=1", "readonly", "writeonly", "coherent", "volatile", "restrict", "lowp", "mediump", "highp",
            "sampler2D", "samplerCube", "isampler2D", "usampler2D", "image2D", "float", "int", "uint", "bool", "vec3", "vec4", "ivec2", "mat4",
            "u_BRDFLUT", "u_PlanarReflection", "u_IBLPrefiltered", "u_GIProbeData", "u_Textures", "u_Maps", "u_Other", "[", "]", "[8]", "[ 32 ]", "[kMax]", "[0]", "[i + 1]",
            ";", "=", "1.0", "vec3(1.0, 2.0, 3.0)", "true", "false", "-0.5e-3", "gl_VertexID", "gl_InstanceID", "gl_VertexIDx", "xgl_VertexID", "#version 460 core", "#version 330",
            "void main()", "{", "}", ",", "isnan", "isinf", "isnan(x)", "xisnan(", "isnanx(", "isinf (", "(", "isnan\n(", "u_BRDFLUT_x", "xu_BRDFLUT", "layoutuniform", "uniformlayout" };
        const int n = (int)(rng() % 40) + 5;
        std::string s;
        for (int i = 0; i < n; ++i)
        {
            s += pieces[rng() % (sizeof(pieces) / sizeof(pieces[0]))];
            s += ws[rng() % (sizeof(ws) / sizeof(ws[0]))];
        }
        return s;
    }

    // structured: a plausible declaration with random white space / qualifiers, used a few times
    std::string RandomDeclarations(std::mt19937& rng)
    {
        static const char* ws[] = { " ", "  ", "\t", "\n", " \r\n", "" };
        static const char* ws1[] = { " ", "  ", "\t", "\n" };
        static const char* types[] = { "sampler2D", "samplerCube", "isampler2D", "usampler2D", "float", "vec3", "image2D", "sampler3D" };
        static const char* names[] = { "u_BRDFLUT", "u_PlanarReflection", "u_IBLPrefiltered", "u_ReflectionProbes", "u_Maps", "u_Tex", "u_Value", "u_GIDistance" };
        static const char* quals[] = { "readonly", "writeonly", "coherent", "volatile", "restrict", "lowp", "mediump", "highp" };
        std::string s = "#version 450\n";
        const int n = (int)(rng() % 8) + 1;
        for (int i = 0; i < n; ++i)
        {
            std::string d;
            if (rng() % 2)
                d += std::string("layout") + ws[rng() % 6] + "(" + ws[rng() % 6] + (rng() % 2 ? "binding" : "std140, binding") + ws[rng() % 6] + "=" + ws[rng() % 6] + std::to_string(rng() % 20) + ws[rng() % 6] + ")" + ws[rng() % 6];
            d += "uniform";
            d += ws1[rng() % 4];
            for (int q = (int)(rng() % 3); q > 0; --q)
                d += std::string(quals[rng() % 8]) + ws1[rng() % 4];
            d += types[rng() % 8];
            d += ws1[rng() % 4];
            d += names[rng() % 8];
            const int form = (int)(rng() % 5);
            if (form == 0)
                d += std::string(ws[rng() % 6]) + "[" + ws[rng() % 6] + std::to_string(rng() % 40) + ws[rng() % 6] + "]" + ws[rng() % 6] + ";";
            else if (form == 1)
                d += std::string(ws[rng() % 6]) + "[" + ws[rng() % 6] + (rng() % 2 ? "N" : "3") + ws[rng() % 6] + "]" + ws[rng() % 6] + ";";
            else if (form == 2)
                d += std::string(ws[rng() % 6]) + "=" + ws[rng() % 6] + (rng() % 2 ? "1.0" : "vec3(0.5, 1, 2)") + ws[rng() % 6] + ";";
            else if (form == 3)
                d += std::string(ws[rng() % 6]) + ";";
            else
                d += " /*x*/ ;";
            s += d + "\n";
            // uses
            const int uses = (int)(rng() % 4);
            for (int u = 0; u < uses; ++u)
            {
                const std::string nm = names[rng() % 8];
                s += "  x = texture(" + nm + (rng() % 2 ? "[" + std::to_string(rng() % 5) + "]" : std::string()) + ws[rng() % 6] + (rng() % 3 == 0 ? "[ i ]" : "") + ", uv);\n";
            }
        }
        s += "void main() { gl_Position = vec4(gl_VertexID, gl_InstanceID, 0, 1); }\n";
        return s;
    }
}

int main(int argc, char** argv)
{
    CheckSamplerGroups();
    if (argc < 2)
    {
        std::cout << "usage: scan_eq <shader folder> [random runs]\n";
        return 2;
    }
    int files = 0;
    for (const auto& e : std::filesystem::recursive_directory_iterator(argv[1]))
    {
        if (!e.is_regular_file())
            continue;
        const std::string ext = e.path().extension().string();
        if (ext != ".glsl" && ext != ".cqsh" && ext != ".vert" && ext != ".frag" && ext != ".comp" && ext != ".h")
            continue;
        std::ifstream f(e.path(), std::ios::binary);
        std::stringstream ss;
        ss << f.rdbuf();
        CheckAll(ss.str(), e.path().string().c_str());
        ++files;
    }
    const int runs = argc > 2 ? std::atoi(argv[2]) : 3000;
    std::mt19937 rng(12345);
    for (int i = 0; i < runs; ++i)
    {
        CheckAll(RandomSource(rng), "random pieces");
        CheckAll(RandomDeclarations(rng), "random declarations");
    }
    std::cout << files << " files, " << runs << " random sources x2, " << g_Checked << " comparisons, " << g_Fail << " mismatches\n";
    std::cout << "sources with: uniform initializers " << g_Inits << ", layout uniforms " << g_Layouts << ", split sampler arrays " << g_Splits << ", grouped engine samplers " << g_Groups << "\n";
    return g_Fail == 0 ? 0 : 1;
}
