#pragma once
// Plain text scanners for the GLSL source patching of the GL emulation layers (GLReflect.cpp, GLShaderUtil.h).
//
// They replace std::regex there: building the 20-odd regular expressions for every program and running them over the whole source (the TAA fragment
// source is 114 KB) took about 50 ms for a tiny program and 1.3 s for TAA on an Intel HD 620 laptop (Windows, MSVC's std::regex), every start. Every
// function here returns exactly what the regular expression it replaced returned (Tools/Tests/regex_scan_equivalence.cpp compares them on all
// engine shaders and on random declarations).
//
// Word characters / white space are those of the "C" locale like std::regex's \w and \s: [A-Za-z0-9_] and " \t\n\v\f\r".

#include <cstddef>
#include <string>
#include <vector>

namespace Conqueror::GLEmu::Scan
{
    inline bool IsWord(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; }
    inline bool IsSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r'; }

    // \s*  : the position after the white space
    inline size_t SkipSpace(const std::string& s, size_t i)
    {
        while (i < s.size() && IsSpace(s[i]))
            ++i;
        return i;
    }

    // \s+  : the position after the white space, npos when there is none
    inline size_t SkipSpace1(const std::string& s, size_t i)
    {
        if (i >= s.size() || !IsSpace(s[i]))
            return std::string::npos;
        return SkipSpace(s, i);
    }

    // \w+  : the end of the word that starts at i (npos when there is none)
    inline size_t WordEnd(const std::string& s, size_t i)
    {
        size_t j = i;
        while (j < s.size() && IsWord(s[j]))
            ++j;
        return j > i ? j : std::string::npos;
    }

    inline bool StartsWith(const std::string& s, size_t i, const char* lit, size_t len)
    {
        return i <= s.size() && s.size() - i >= len && s.compare(i, len, lit) == 0;
    }

    // The next position (>= from) where `lit` occurs with a word boundary before it ( \blit ); lit starts with a word character
    inline size_t FindWordStart(const std::string& s, const std::string& lit, size_t from)
    {
        for (size_t p = s.find(lit, from); p != std::string::npos; p = s.find(lit, p + 1))
            if (p == 0 || !IsWord(s[p - 1]))
                return p;
        return std::string::npos;
    }

    // \bword\b : the next whole-word occurrence at or after `from`
    inline size_t FindWholeWord(const std::string& s, const std::string& word, size_t from)
    {
        for (size_t p = s.find(word, from); p != std::string::npos; p = s.find(word, p + 1))
        {
            const size_t e = p + word.size();
            if ((p == 0 || !IsWord(s[p - 1])) && (e >= s.size() || !IsWord(s[e])))
                return p;
        }
        return std::string::npos;
    }

    // regex_replace(s, \bword\b, repl)
    inline std::string ReplaceWholeWord(const std::string& s, const std::string& word, const std::string& repl)
    {
        std::string out;
        size_t pos = 0;
        for (size_t p = FindWholeWord(s, word, 0); p != std::string::npos; p = FindWholeWord(s, word, pos))
        {
            out.append(s, pos, p - pos);
            out += repl;
            pos = p + word.size();
        }
        if (pos == 0)
            return s;
        out.append(s, pos, std::string::npos);
        return out;
    }

    // regex_search(s, \bword\s*\( )
    inline bool HasCall(const std::string& s, const std::string& word)
    {
        for (size_t p = FindWordStart(s, word, 0); p != std::string::npos; p = FindWordStart(s, word, p + 1))
        {
            const size_t i = SkipSpace(s, p + word.size());
            if (i < s.size() && s[i] == '(')
                return true;
        }
        return false;
    }

    // regex_replace(s, \bword\s*\(, repl): every match, the text of the match (the word, the white space and the parenthesis) is replaced
    inline std::string ReplaceCall(const std::string& s, const std::string& word, const std::string& repl)
    {
        std::string out;
        size_t pos = 0;
        for (size_t p = FindWordStart(s, word, 0); p != std::string::npos; p = FindWordStart(s, word, pos))
        {
            const size_t i = SkipSpace(s, p + word.size());
            if (i < s.size() && s[i] == '(')
            {
                out.append(s, pos, p - pos);
                out += repl;
                pos = i + 1;
            }
            else
            {
                out.append(s, pos, p + 1 - pos);   // not a call: copy one character on and search again
                pos = p + 1;
            }
        }
        out.append(s, pos, std::string::npos);
        return out;
    }

    // (?:(?:lowp|mediump|highp)\s+)?  at i: the position after it (i when there is no precision qualifier)
    inline size_t SkipPrecision(const std::string& s, size_t i)
    {
        static const char* const q[] = { "lowp", "mediump", "highp" };
        static const size_t ql[] = { 4, 7, 5 };
        for (int k = 0; k < 3; ++k)
            if (StartsWith(s, i, q[k], ql[k]))
            {
                const size_t j = SkipSpace1(s, i + ql[k]);
                if (j != std::string::npos)
                    return j;
            }
        return i;
    }

    // The head of a declaration  (?:layout\s*\([^)]*\)\s*)?uniform\s+(?:(?:lowp|mediump|highp)\s+)?  that starts exactly at p (where "layout" or "uniform"
    // begins); returns the position after it or npos
    inline size_t MatchUniformHead(const std::string& s, size_t p)
    {
        size_t i = p;
        if (StartsWith(s, i, "layout", 6))
        {
            size_t j = SkipSpace(s, i + 6);
            if (j >= s.size() || s[j] != '(')
                return std::string::npos;
            const size_t close = s.find(')', j + 1);
            if (close == std::string::npos)
                return std::string::npos;
            i = SkipSpace(s, close + 1);
        }
        if (!StartsWith(s, i, "uniform", 7))
            return std::string::npos;
        const size_t j = SkipSpace1(s, i + 7);
        if (j == std::string::npos)
            return std::string::npos;
        return SkipPrecision(s, j);
    }

    // The next position >= from where a declaration head may start ("layout" or "uniform")
    inline size_t NextHeadCandidate(const std::string& s, size_t from)
    {
        for (size_t p = s.find_first_of("lu", from); p != std::string::npos; p = s.find_first_of("lu", p + 1))
            if (StartsWith(s, p, "layout", 6) || StartsWith(s, p, "uniform", 7))
                return p;
        return std::string::npos;
    }

    struct SamplerDecl
    {
        size_t Start = 0, End = 0;   // the match [Start, End)
        std::string Type, Name;
        std::string Array;           // GroupDecl: the "[ ... ]" as written ("" when none)
        unsigned long Count = 0;     // ArrayDecl: the number in the brackets
    };

    // The sampler types of a declaration: sampler2D, samplerCube, isampler2D, usampler2D (all = true) or only the first two
    inline bool IsSamplerType(const std::string& t, bool all)
    {
        return t == "sampler2D" || t == "samplerCube" || (all && (t == "isampler2D" || t == "usampler2D"));
    }

    // (?:layout...)?uniform\s+(?:prec\s+)?(sampler2D|samplerCube|isampler2D|usampler2D)\s+(\w+)\s*\[\s*(\d+)\s*\]\s*;   the first match at or after `from`
    inline bool FindSamplerArrayDecl(const std::string& s, size_t from, SamplerDecl& d, const std::string* onlyName = nullptr, const std::string* onlyType = nullptr)
    {
        for (size_t p = NextHeadCandidate(s, from); p != std::string::npos; p = NextHeadCandidate(s, p + 1))
        {
            size_t i = MatchUniformHead(s, p);
            if (i == std::string::npos)
                continue;
            size_t e = WordEnd(s, i);
            if (e == std::string::npos)
                continue;
            const std::string type = s.substr(i, e - i);
            if (!IsSamplerType(type, true) || (onlyType && type != *onlyType))
                continue;
            i = SkipSpace1(s, e);
            if (i == std::string::npos)
                continue;
            e = WordEnd(s, i);
            if (e == std::string::npos)
                continue;
            const std::string name = s.substr(i, e - i);
            if (onlyName && name != *onlyName)
                continue;
            i = SkipSpace(s, e);
            if (i >= s.size() || s[i] != '[')
                continue;
            i = SkipSpace(s, i + 1);
            e = i;
            while (e < s.size() && s[e] >= '0' && s[e] <= '9')
                ++e;
            if (e == i)
                continue;
            const std::string number = s.substr(i, e - i);
            i = SkipSpace(s, e);
            if (i >= s.size() || s[i] != ']')
                continue;
            i = SkipSpace(s, i + 1);
            if (i >= s.size() || s[i] != ';')
                continue;
            d.Start = p;
            d.End = i + 1;
            d.Type = type;
            d.Name = name;
            d.Count = std::stoul(number);
            return true;
        }
        return false;
    }

    // (?:layout...)?uniform\s+(?:prec\s+)?(sampler2D|samplerCube)\s+NAME\s*(\[\s*\w+\s*\])?\s*;   the first match of the named sampler
    inline bool FindNamedSamplerDecl(const std::string& s, const std::string& name, SamplerDecl& d)
    {
        if (s.find(name) == std::string::npos)
            return false;
        for (size_t p = NextHeadCandidate(s, 0); p != std::string::npos; p = NextHeadCandidate(s, p + 1))
        {
            size_t i = MatchUniformHead(s, p);
            if (i == std::string::npos)
                continue;
            size_t e = WordEnd(s, i);
            if (e == std::string::npos)
                continue;
            const std::string type = s.substr(i, e - i);
            if (!IsSamplerType(type, false))
                continue;
            i = SkipSpace1(s, e);
            if (i == std::string::npos || !StartsWith(s, i, name.c_str(), name.size()))
                continue;
            i = SkipSpace(s, i + name.size());
            std::string array;
            if (i < s.size() && s[i] == '[')
            {
                size_t j = SkipSpace(s, i + 1);
                const size_t we = WordEnd(s, j);
                if (we == std::string::npos)
                    continue;
                j = SkipSpace(s, we);
                if (j >= s.size() || s[j] != ']')
                    continue;
                array = s.substr(i, j + 1 - i);
                i = SkipSpace(s, j + 1);
            }
            if (i >= s.size() || s[i] != ';')
                continue;
            d.Start = p;
            d.End = i + 1;
            d.Type = type;
            d.Name = name;
            d.Array = array;
            return true;
        }
        return false;
    }

    // regex_search(s, \bname\s*\[ ) from `from`: the start of the name and the end of the match (after the '[')
    inline bool FindIndexedUse(const std::string& s, const std::string& name, size_t from, size_t& at, size_t& matchEnd)
    {
        for (size_t p = FindWordStart(s, name, from); p != std::string::npos; p = FindWordStart(s, name, p + 1))
        {
            const size_t i = SkipSpace(s, p + name.size());
            if (i < s.size() && s[i] == '[')
            {
                at = p;
                matchEnd = i + 1;
                return true;
            }
        }
        return false;
    }

    struct UniformInitText
    {
        std::string Type, Name, Expr;
    };

    // \buniform\s+(?:prec\s+)?(float|int|uint|bool|vec[234]|ivec[234]|uvec[234]|bvec[234])\s+(\w+)\s*=\s*([^;]+);   every match (non overlapping)
    inline std::vector<UniformInitText> FindUniformInitializers(const std::string& s)
    {
        static const char* const types[] = { "float", "int", "uint", "bool", "vec2", "vec3", "vec4", "ivec2", "ivec3", "ivec4",
                                             "uvec2", "uvec3", "uvec4", "bvec2", "bvec3", "bvec4" };
        std::vector<UniformInitText> out;
        size_t pos = 0;
        for (size_t p = FindWordStart(s, "uniform", pos); p != std::string::npos; p = FindWordStart(s, "uniform", pos))
        {
            pos = p + 1;
            size_t i = SkipSpace1(s, p + 7);
            if (i == std::string::npos)
                continue;
            i = SkipPrecision(s, i);
            size_t e = WordEnd(s, i);
            if (e == std::string::npos)
                continue;
            const std::string type = s.substr(i, e - i);
            bool known = false;
            for (const char* t : types)
                if (type == t)
                    known = true;
            if (!known)
                continue;
            i = SkipSpace1(s, e);
            if (i == std::string::npos)
                continue;
            e = WordEnd(s, i);
            if (e == std::string::npos)
                continue;
            const std::string name = s.substr(i, e - i);
            i = SkipSpace(s, e);
            if (i >= s.size() || s[i] != '=')
                continue;
            i = SkipSpace(s, i + 1);
            const size_t semi = s.find(';', i);
            if (semi == std::string::npos || semi == i)   // ([^;]+) needs at least one character
                continue;
            out.push_back({ type, name, s.substr(i, semi - i) });
            pos = semi + 1;
        }
        return out;
    }

    // layout\s*\(([^)]*)\)\s*(?:(?:readonly|writeonly|coherent|volatile|restrict)\s+)*uniform\s+(?:(?:readonly|writeonly|coherent|volatile|restrict|lowp|mediump|highp)\s+)*\w+\s+(\w+)
    // every match (non overlapping): the text in the layout parentheses and the name
    struct LayoutUniform
    {
        std::string Qualifiers, Name;
    };

    inline size_t SkipQualifiers(const std::string& s, size_t i, bool withPrecision, std::vector<size_t>* ends)
    {
        static const char* const q[] = { "readonly", "writeonly", "coherent", "volatile", "restrict", "lowp", "mediump", "highp" };
        static const size_t ql[] = { 8, 9, 8, 8, 8, 4, 7, 5 };
        const int count = withPrecision ? 8 : 5;
        if (ends)
            ends->push_back(i);
        for (;;)
        {
            bool took = false;
            for (int k = 0; k < count; ++k)
                if (StartsWith(s, i, q[k], ql[k]))
                {
                    const size_t j = SkipSpace1(s, i + ql[k]);
                    if (j != std::string::npos)
                    {
                        i = j;
                        took = true;
                        if (ends)
                            ends->push_back(i);
                        break;
                    }
                }
            if (!took)
                return i;
        }
    }

    inline std::vector<LayoutUniform> FindLayoutUniforms(const std::string& s)
    {
        std::vector<LayoutUniform> out;
        size_t pos = 0;
        for (size_t p = s.find("layout", pos); p != std::string::npos; p = s.find("layout", pos))
        {
            pos = p + 1;
            size_t i = SkipSpace(s, p + 6);
            if (i >= s.size() || s[i] != '(')
                continue;
            const size_t close = s.find(')', i + 1);
            if (close == std::string::npos)
                continue;
            const std::string qualifiers = s.substr(i + 1, close - i - 1);
            i = SkipSpace(s, close + 1);
            i = SkipQualifiers(s, i, false, nullptr);
            if (!StartsWith(s, i, "uniform", 7))
                continue;
            i = SkipSpace1(s, i + 7);
            if (i == std::string::npos)
                continue;
            // (?:q\s+)*\w+\s+(\w+): as many qualifiers as possible first, fewer when the rest does not fit
            std::vector<size_t> starts;
            SkipQualifiers(s, i, true, &starts);
            bool matched = false;
            for (size_t k = starts.size(); k-- > 0;)
            {
                const size_t te = WordEnd(s, starts[k]);
                if (te == std::string::npos)
                    continue;
                const size_t n0 = SkipSpace1(s, te);
                if (n0 == std::string::npos)
                    continue;
                const size_t ne = WordEnd(s, n0);
                if (ne == std::string::npos)
                    continue;
                out.push_back({ qualifiers, s.substr(n0, ne - n0) });
                pos = ne;
                matched = true;
                break;
            }
            (void)matched;
        }
        return out;
    }
}
