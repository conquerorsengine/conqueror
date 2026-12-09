#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <string>
#include <vector>

// Curve asset (.cqcurve): the counterpart of Unreal Curve Float / Curve Vector / Curve Linear Color and Unity AnimationCurve.
//  - Each channel is an array of keys; a key: time, value, in / out tangent and interpolation (Auto, Linear, Constant,
//    Free / broken tangent). Auto tangents are computed from the neighbouring keys (Catmull-Rom, flat at peaks and valleys).
//  - Pre / post infinity: Clamp (hold the last value), Loop, PingPong, Linear (continue with the last slope).
//  - In the game: CurveEvaluate("Assets/Curves/Jump.cqcurve", t) -> a number (Float), {x, y, z} (Vector), {r, g, b, a} (Color).
namespace Conqueror
{
    enum class CurveType : int { Float = 0, Vector, Color };
    enum class CurveKeyMode : int { Auto = 0, Linear, Constant, Free };
    enum class CurveInfinity : int { Clamp = 0, Loop, PingPong, Linear };

    struct CurveKey
    {
        float Time = 0.0f;
        float Value = 0.0f;
        float InTangent = 0.0f;    // slope (value / second); the user's in Free mode
        float OutTangent = 0.0f;
        CurveKeyMode Mode = CurveKeyMode::Auto;
    };

    struct CurveChannel
    {
        std::string Name;
        std::vector<CurveKey> Keys;

        float Evaluate(float time, CurveInfinity pre, CurveInfinity post) const;
        // Recompute the tangents of the Auto / Linear keys, sort by time
        void Recalculate();
        // Add a key (changes the value if one exists at the same time); the index of the added key
        int AddKey(float time, float value, CurveKeyMode mode = CurveKeyMode::Auto);
    };

    struct CurveAsset
    {
        CurveType Type = CurveType::Float;
        std::vector<CurveChannel> Channels;
        CurveInfinity PreInfinity = CurveInfinity::Clamp;
        CurveInfinity PostInfinity = CurveInfinity::Clamp;

        // The type's default: Float 0->1 linear, Vector three channels, Color white to white (RGBA)
        static CurveAsset Default(CurveType type);
        // All channels; Float -> x, Vector -> xyz, Color -> rgba
        glm::vec4 Evaluate(float time) const;
        // The time and value range of the keys (for the view)
        void Range(float& minTime, float& maxTime, float& minValue, float& maxValue) const;
        void Recalculate();
    };

    namespace CurveAssets
    {
        inline constexpr const char* Extension = ".cqcurve";

        CQ_API bool Save(const std::string& path, const CurveAsset& curve);
        CQ_API bool Load(const std::string& path, CurveAsset& out, std::string* error = nullptr);
        // Cached (re-read when the file changes); nullptr if none
        CQ_API const CurveAsset* Get(const std::string& path);
        CQ_API void Invalidate(const std::string& path);
        CQ_API const char* TypeName(CurveType type);
        CQ_API const char* ModeName(CurveKeyMode mode);
        CQ_API const char* InfinityName(CurveInfinity mode);
    }
}
