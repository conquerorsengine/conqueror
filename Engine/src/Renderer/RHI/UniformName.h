#pragma once

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

namespace Conqueror
{
    // The name of a uniform. A text constant gets its hash from the compiler, so shader->SetInt("u_Name", 1) neither makes a string nor walks over the name:
    // a frame sets several thousand uniforms, and looking for their places by text took 7 % of the main thread (Vehicle template)
    class UniformName
    {
    public:
        template <std::size_t N>
        consteval UniformName(const char (&text)[N]) : m_Text(text, N - 1), m_Hash(Hash(m_Text)) {}
        UniformName(const std::string& text) : m_Text(text), m_Hash(Hash(m_Text)) {}
        template <std::size_t N>
        UniformName(char (&text)[N]) : m_Text(static_cast<const char*>(text)), m_Hash(Hash(m_Text)) {}   // a name written into a buffer
        template <typename T>
            requires std::same_as<T, const char*> || std::same_as<T, char*>
        UniformName(T text) : m_Text(text), m_Hash(Hash(m_Text)) {}

        std::string GetString() const { return std::string(m_Text); }
        uint64_t GetHash() const { return m_Hash; }

    private:
        // FNV-1a, 64 bits; never 0 (an empty place in the shader's table)
        static constexpr uint64_t Hash(std::string_view text)
        {
            uint64_t h = 14695981039346656037ull;
            for (const char c : text)
                h = (h ^ (uint64_t)(unsigned char)c) * 1099511628211ull;
            return h ? h : 1;
        }

        std::string_view m_Text;
        uint64_t m_Hash;
    };
}
