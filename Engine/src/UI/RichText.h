#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Conqueror { class Texture2D; }

// Rich text (Godot RichTextLabel BBCode + TextMeshPro tags): [b] [i] [u] [s] [color=#ff8800|red] [size=24] /
// [font_size=24] [wave amp=.. freq=..] [shake rate=.. level=..] [rainbow freq=..] [lb] [rb]; the same can be written
// as <b> <i> <u> <s> <color=...> <size=...>. An unrecognised tag stays as text. [glyph=a|key_space] / <glyph=Jump>: a
// key icon by the player's device (InputGlyphs; A on a gamepad, Space on a keyboard).
namespace Conqueror::RichText
{
    enum StyleFlags : uint32_t
    {
        Bold = 1u << 0,
        Italic = 1u << 1,
        Underline = 1u << 2,
        Strike = 1u << 3,
        Wave = 1u << 4,
        Shake = 1u << 5,
        Rainbow = 1u << 6,
    };

    struct Style
    {
        glm::vec4 Color{ 1.0f };
        bool HasColor = false;           // false: the component's colour
        float Size = 0.0f;               // 0: the component's size; pixels
        uint32_t Flags = 0;
        float WaveAmplitude = 8.0f;      // pixels (Godot amp=20 ~ 1/2.5 of a line)
        float WaveFrequency = 5.0f;
        float ShakeLevel = 3.0f;         // pixels
        float ShakeRate = 20.0f;
        float RainbowFrequency = 0.5f;
        const glm::vec4* Gradient = nullptr;   // <gradient=Name>: bottom left, bottom right, top right, top left
    };

    // The corner colours of a Color Gradient asset (.cqcolorgradient): a name (the file name) or a path;
    // nullptr if not found
    CQ_API const glm::vec4* FindGradient(const std::string& nameOrPath);
    // Sprite Asset (<sprite name=X>) texture and scale
    CQ_API std::shared_ptr<Conqueror::Texture2D> SpriteTexture(const std::string& name, float* scale = nullptr);

    // Key icons are carried in the text as special code points (the Unicode private use area, plane
    // 16)
    CQ_API uint32_t GlyphCodepoint(const std::string& spec);
    CQ_API bool IsGlyph(uint32_t codepoint);
    CQ_API std::string GlyphSpec(uint32_t codepoint);

    // Decodes the text into code points and a style per code point
    CQ_API void Parse(const std::string& text, std::vector<uint32_t>& codepoints, std::vector<Style>& styles);
    // Plain text with the tags stripped (measuring / accessibility / search)
    CQ_API std::string Strip(const std::string& text);
    // "#rgb", "#rrggbb", "#rrggbbaa" or a name (red, green, ...) -> colour
    CQ_API bool ParseColor(const std::string& value, glm::vec4& out);
}
