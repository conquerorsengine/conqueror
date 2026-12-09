#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// Input Actions asset (.cqinputactions): the Unity Input System's Input Actions file, the counterpart of Unreal Enhanced Input's Input
// Action + Input Mapping Context.
//  - Action maps (Player, UI, Vehicle ...) and the actions in them (Move, Jump, Fire ...).
//  - Action type: Value (a continuous value: movement, look), Button (press / release), Pass Through (every change).
//  - Bindings: a single control ("<Keyboard>/space", "<Gamepad>/leftStick") or a composite (2D Vector: WASD, 1D Axis,
//    One / Two Modifiers: like Ctrl+S). Every binding may belong to control schemes (Keyboard&Mouse, Gamepad ...).
//  - Interactions (Hold, Tap, Slow Tap, Multi Tap, Press) and processors (Invert, Normalize, Scale, Clamp, Deadzone).
// The Player Input component uses it with the "Actions" slot; with Project Settings > Input > Project-wide Actions the scripts'
// general action queries (InputGetAction ...) read from this file too. Editor: the Input Actions window.
namespace Conqueror
{
    enum class InputActionKind : int { Value = 0, Button, PassThrough };
    enum class InputControlKind : int { Any = 0, Button, Axis, Vector2 };

    // Binding: a single control, a composite root (Composite set) or a composite part (Part set; comes right after the
    // root)
    struct InputBindingDef
    {
        std::string Name;            // the name of the composite root (WASD, Arrows ...)
        std::string Path;            // "<Keyboard>/w" (empty on the root)
        std::string Composite;       // "2DVector", "1DAxis", "OneModifier", "TwoModifiers" (on the root)
        std::string CompositeParams; // "mode=DigitalNormalized", "whichSideWins=Neither", "modifiersOrder=Default"
        std::string Part;            // up/down/left/right, negative/positive, modifier/modifier1/modifier2/binding
        std::string Interactions;    // "hold(duration=0.4),tap"
        std::string Processors;      // "invert,scale(factor=2)"
        std::vector<std::string> Groups;   // control schemes (empty: in all)

        bool IsComposite() const { return !Composite.empty(); }
        bool IsPart() const { return !Part.empty(); }
        bool InScheme(const std::string& scheme) const;
    };

    struct InputActionDef
    {
        std::string Name;
        InputActionKind Kind = InputActionKind::Button;
        InputControlKind Control = InputControlKind::Button;
        std::string Interactions;
        std::string Processors;
        bool InitialStateCheck = false;
        std::vector<InputBindingDef> Bindings;
    };

    struct InputActionMapDef
    {
        std::string Name;
        std::vector<InputActionDef> Actions;
        const InputActionDef* Find(const std::string& name) const;
    };

    struct InputControlSchemeDef
    {
        std::string Name;
        std::vector<std::string> Devices;   // Keyboard, Mouse, Gamepad
        std::vector<bool> Optional;         // per device: optional or not (false: required)
    };

    struct InputActionAssetData
    {
        std::vector<InputActionMapDef> Maps;
        std::vector<InputControlSchemeDef> Schemes;
        const InputActionMapDef* FindMap(const std::string& name) const;
        // The map by name; otherwise the first map (like Unity Player Input > Default Map)
        const InputActionMapDef* FindMapOrFirst(const std::string& name) const;
    };

    // Control catalog: the "<Keyboard>/space" ... paths, the read format and the shown names
    enum class InputControlSource : int
    {
        None = 0, Key, MouseButton, MouseDelta, MouseScroll, MouseScrollY, MousePosition,
        PadButton, PadStick, PadStickAxis, PadStickDir, PadTrigger, PadDpad, PadDpadDir
    };

    struct InputControlInfo
    {
        std::string Path;       // "<Keyboard>/space"
        std::string Device;     // Keyboard / Mouse / Gamepad
        std::string Display;    // "Space"
        std::string Category;   // the picker submenu (Letters, Digits, Arrows, Sticks ...)
        InputControlSource Source = InputControlSource::None;
        int Code = 0;           // key code, mouse / gamepad button, stick (0 left, 1 right), trigger (0 left, 1 right)
        int Extra = 0;          // axis (0 x, 1 y) or direction (0 up, 1 down, 2 left, 3 right)
        bool Is2D = false;      // the value is 2D (stick, mouse motion, d-pad)
    };

    namespace InputActionAssets
    {
        inline constexpr const char* Extension = ".cqinputactions";

        CQ_API bool Load(const std::string& path, InputActionAssetData& out);
        CQ_API bool Save(const std::string& path, const InputActionAssetData& data);
        CQ_API std::string ToString(const InputActionAssetData& data);
        CQ_API bool FromString(const std::string& text, InputActionAssetData& out);
        // Cached read: re-read when the file changes (when the editor saves). The path is project-relative or
        // absolute.
        CQ_API const InputActionAssetData* Get(const std::string& path);
        // Increases every time the file is re-read (to reset the runtime state)
        CQ_API uint64_t Stamp(const std::string& path);
        CQ_API void Invalidate(const std::string& path);
        // A new asset: the Player (Move, Look, Attack, Interact, Crouch, Jump, Previous, Next, Sprint) and UI maps,
        // the Keyboard&Mouse and Gamepad schemes
        CQ_API InputActionAssetData MakeDefault();
        CQ_API bool CreateDefault(const std::string& path);

        CQ_API const std::vector<InputControlInfo>& Controls();
        CQ_API const InputControlInfo* FindControl(const std::string& path);
        CQ_API std::string DeviceOf(const std::string& path);
        // The binding's shown name: "W [Keyboard]", "WASD" (composite), "Up: W [Keyboard]" (part)
        CQ_API std::string DisplayName(const InputBindingDef& binding);
        CQ_API std::string ControlDisplay(const std::string& path);

        // Interaction / processor strings: "hold(duration=0.4),tap" <-> [{hold, {duration: 0.4}}, {tap,
        // {}}]
        struct Spec
        {
            std::string Name;
            std::vector<std::pair<std::string, float>> Params;
            float Get(const std::string& key, float def) const;
            void Set(const std::string& key, float value);
        };
        CQ_API std::vector<Spec> ParseSpecs(const std::string& text);
        CQ_API std::string FormatSpecs(const std::vector<Spec>& specs);
        // "key=value,key2=value2" (composite parameters)
        CQ_API std::string Param(const std::string& params, const std::string& key, const std::string& def);
        CQ_API std::string SetParam(const std::string& params, const std::string& key, const std::string& value);

        // Composite types and their parts
        CQ_API const std::vector<std::string>& CompositeTypes();          // 2DVector, 1DAxis, OneModifier, TwoModifiers
        CQ_API std::vector<std::string> CompositeParts(const std::string& composite);
        CQ_API std::string CompositeDisplay(const std::string& composite); // "2D Vector" ...
        // Interaction / processor catalogs: name, shown name, parameters (with their defaults)
        struct SpecInfo
        {
            const char* Name;
            const char* Display;
            std::vector<std::pair<std::string, float>> Defaults;
            const char* Tooltip;
        };
        CQ_API const std::vector<SpecInfo>& InteractionCatalog();
        CQ_API const std::vector<SpecInfo>& ProcessorCatalog();
        CQ_API const SpecInfo* FindInteraction(const std::string& name);
        CQ_API const SpecInfo* FindProcessor(const std::string& name);

        CQ_API const char* KindName(InputActionKind kind);
        CQ_API const char* ControlName(InputControlKind kind);
    }
}
