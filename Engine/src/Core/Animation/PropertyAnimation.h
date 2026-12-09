#pragma once

#include "Core/Base/Base.h"
#include "Timeline/Timeline.h"

#include <string>
#include <vector>

// Animation Clip (.cqanim, Unity Create > Animation): keys that change the component fields of an object and its children over time
// (Transform position / rotation / scale, light intensity, material colour, any number / vector / colour field) and
// Animation Events (call a script method at their time).
//  - Binding path: child object names from the animated root ("" the root itself, "Door/Handle").
//  - Playback: the Animation component (Unity Animation: Play Automatically, Wrap Mode, Speed) or AnimationPlay from a script.
//  - Editing: the Animation window (add key, record mode, dopesheet, curve view).
namespace Conqueror
{
    class Scene;
    class Entity;

    struct AnimCurveBinding
    {
        std::string Path;        // the child object path from the root ("" = root)
        std::string Component;   // "Transform" or the component type name ("PointLightComponent")
        std::string Field;       // Transform: "Position" / "Rotation" / "Scale"; the field name for the others
        TimelineChannel Channel; // keys (Rotation in degrees)
    };

    struct AnimEventDef
    {
        float Time = 0.0f;
        std::string Function;    // a script method on the root
        std::string Argument;
    };

    enum class AnimWrapMode : int { Default = 0, Once, Loop, PingPong, ClampForever };

    struct PropertyClip
    {
        float Length = 1.0f;
        float FrameRate = 60.0f;
        bool Loop = true;
        std::vector<AnimCurveBinding> Curves;
        std::vector<AnimEventDef> Events;

        float ContentEnd() const;   // the last key / event
        AnimCurveBinding* Find(const std::string& path, const std::string& component, const std::string& field);
    };

    // Unity's "Animation" component: plays a clip directly (no Animator needed)
    struct AnimationPlayerComponent
    {
        std::string Clip;                         // .cqanim (the default clip)
        std::vector<std::string> Clips;           // Unity's "Animations" list: played with AnimationPlay(object, "Name")
        bool PlayAutomatically = true;
        AnimWrapMode WrapMode = AnimWrapMode::Default;   // Default: the clip's Loop setting
        float Speed = 1.0f;

        // Runtime (not saved)
        float Time = 0.0f;
        bool Playing = false;
        bool Started = false;
        std::string PlayingClip;
    };

    namespace PropertyClips
    {
        inline constexpr const char* Extension = ".cqanim";

        CQ_API bool Load(const std::string& path, PropertyClip& out, std::string* error = nullptr);
        CQ_API bool Save(const std::string& path, const PropertyClip& clip);
        // Cached (re-read when the file changes); nullptr if none
        CQ_API const PropertyClip* Get(const std::string& path);
        CQ_API void Invalidate(const std::string& path);

        // A child object from the root (name path)
        CQ_API Entity ResolvePath(Entity root, const std::string& path);
        // The object's path from the root (the Animation window produces the binding path)
        CQ_API std::string PathOf(Entity root, Entity target);
        // Read / write a field value (vec4): Transform or a registered component field
        CQ_API bool ReadValue(Entity target, const std::string& component, const std::string& field, glm::vec4& out);
        CQ_API bool WriteValue(Entity target, const std::string& component, const std::string& field, const glm::vec4& value);
        // Apply the clip to the root at time t
        CQ_API void Apply(Entity root, const PropertyClip& clip, float time);
        // The events in the (from, to] range are called in the root's scripts
        CQ_API void FireEvents(Scene& scene, Entity root, const PropertyClip& clip, float from, float to);

        // Game: advance the Animation components
        CQ_API void Update(Scene& scene, float dt);
        // clip: empty = the default clip; a file path or the name of one of the component's clips
        // ("DoorOpen")
        CQ_API bool Play(Entity entity, const std::string& clip = std::string());
        CQ_API std::string ResolveClip(const AnimationPlayerComponent& a, const std::string& nameOrPath);
        CQ_API void Stop(Entity entity);
        CQ_API void RegisterComponent();
    }
}
