#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>

// Tween (Godot Tween / DOTween): moves a property to a target value over a duration with easing. Properties:
// position / rotation (degrees) / scale (local), color / alpha (Mesh Renderer, Sprite, UI Image / Text), or any
// registered number / vector field via "Component.Field" (e.g. "PointLight.Intensity").
namespace Conqueror
{
    class Scene;

    enum class TweenEase : int
    {
        Linear = 0,
        SineIn, SineOut, SineInOut,
        QuadIn, QuadOut, QuadInOut,
        CubicIn, CubicOut, CubicInOut,
        ExpoIn, ExpoOut, ExpoInOut,
        BackIn, BackOut, BackInOut,
        ElasticOut, BounceOut
    };

    struct TweenDesc
    {
        uint32_t Entity = 0xFFFFFFFFu;
        std::string Property;
        glm::vec4 Target{ 0.0f };
        int Components = 1;               // the target's size (1..4)
        float Duration = 1.0f;
        float Delay = 0.0f;
        TweenEase Ease = TweenEase::SineInOut;
        int Loops = 0;                    // 0 once, -1 forever
        bool Yoyo = false;                // back and forth in loops
        bool Relative = false;            // target = start + value
        std::string OnComplete;           // the entity's script method when done
    };

    namespace Tweens
    {
        // Returns: the tween ID (0 = the property was not found)
        CQ_API uint32_t Start(Scene& scene, const TweenDesc& desc);
        CQ_API bool Kill(Scene& scene, uint32_t id, bool complete = false);
        CQ_API int KillAll(Scene& scene, uint32_t entity);
        CQ_API bool IsActive(Scene& scene, uint32_t id);
        CQ_API void SetPaused(Scene& scene, uint32_t id, bool paused);
        CQ_API int ActiveCount(Scene& scene);
        CQ_API void Update(Scene& scene, float dt);
        CQ_API void ForgetScene(Scene* scene);
        CQ_API TweenEase ParseEase(const std::string& name);
        CQ_API float Evaluate(TweenEase ease, float t);
    }
}
