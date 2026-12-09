#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace Conqueror
{
    // Special node names (used as From/To in transitions)
    namespace AnimNodeNames
    {
        inline constexpr const char* Entry = "Entry";
        inline constexpr const char* AnyState = "Any State";
        inline constexpr const char* Exit = "Exit";
    }

    enum class AnimParameterType
    {
        Float, Bool, Int, Trigger
    };

    enum class AnimConditionMode
    {
        Greater, Less, Equals, NotEquals,
        If,      // Bool/Trigger true
        IfNot    // Bool false
    };

    struct AnimCondition
    {
        std::string ParameterName;
        AnimConditionMode Mode = AnimConditionMode::Greater;
        float Threshold = 0.f;
    };

    enum class AnimInterruptionSource
    {
        None = 0, Source, Destination, SourceThenDestination, DestinationThenSource
    };

    struct AnimTransition
    {
        std::string FromState;           // durum / sub-state / "Any State" / "Entry"
        std::string ToState;             // durum / sub-state / "Exit"
        float Duration = 0.25f;          // seconds if FixedDuration, otherwise normalised
        float ExitTime = 0.8f;           // normalize
        bool HasExitTime = true;
        bool FixedDuration = true;
        float Offset = 0.f;              // the target state's normalised start time
        AnimInterruptionSource Interruption = AnimInterruptionSource::None;
        bool OrderedInterruption = true;
        bool CanTransitionToSelf = false; // meaningful only for Any State transitions
        bool Mute = false;
        bool Solo = false;
        std::string Name;
        std::vector<AnimCondition> Conditions;
    };

    enum class AnimStateType
    {
        State, BlendTree
    };

    // Unreal Anim Notify / Unity Animation Event: when the state's (or montage's) normalised time is passed,
    // OnAnimNotify(name) comes to the scripts; if Duration > 0 it is a Notify State: OnAnimNotifyBegin(name)
    // ... OnAnimNotifyEnd(name) (End comes even if the state is left early). A notify named
    // "Sound:Assets/x.wav" plays the sound at the entity's position.
    struct AnimNotify
    {
        std::string Name;
        float Time = 0.0f;               // normalize (0..1)
        float Duration = 0.0f;           // normalize; > 0 = Notify State
    };

    enum class AnimNotifyEventKind : int
    {
        Notify = 0, Begin, End,
        MontageBlendingOut, MontageEnded
    };

    // An event produced at run time (Scene dispatches it to the scripts)
    struct AnimNotifyEvent
    {
        std::string Name;
        AnimNotifyEventKind Kind = AnimNotifyEventKind::Notify;
        bool Interrupted = false;        // montage events
    };

    // Montage section: Next empty = continue to the next section on the timeline, "Stop" = finish, a name =
    // jump to that section
    struct AnimMontageSection
    {
        std::string Name;
        float Start = 0.0f;              // normalised (clip length)
        std::string Next;
    };

    // Unreal Anim Montage: a one-off clip played on top of the state machine (an attack, an interaction, a
    // combo); jumping with sections, a blend in / out and a bone filter (FromBone: only that bone and below —
    // "Layered Blend per Bone", e.g. attacking with the upper body while running).
    struct CQ_API AnimMontage
    {
        std::string Name;
        std::string ClipName;
        int ClipIndex = -1;
        float Rate = 1.0f;
        float BlendIn = 0.15f;
        float BlendOut = 0.2f;
        std::string FromBone;
        std::vector<AnimMontageSection> Sections;
        std::vector<AnimNotify> Notifies;

        bool Serialize(const std::string& filepath) const;
        static std::shared_ptr<AnimMontage> Load(const std::string& filepath);
        // Section name -> section (nullptr if missing)
        const AnimMontageSection* FindSection(const std::string& name) const;
    };

    // The runtime state of the playing montage (inside AnimationComponent)
    struct AnimMontageInstance
    {
        std::shared_ptr<AnimMontage> Montage;
        bool Active = false;
        bool BlendingOut = false;
        bool Interrupted = false;
        bool Fresh = true;                // on the first frame the notifies at the start fire too
        float Time = 0.0f;                // seconds
        float Weight = 0.0f;
        float Rate = 1.0f;
        float BlendOutTime = 0.2f;
        std::string Section;
        std::vector<std::pair<std::string, std::string>> NextSectionOverrides;   // (section, next)
        std::vector<std::pair<std::string, std::string>> ActiveNotifyStates;
    };

    enum class AnimBlendTreeType
    {
        Simple1D = 0,
        SimpleDirectional2D,
        FreeformDirectional2D,
        FreeformCartesian2D,
        Direct
    };

    struct AnimBlendChild
    {
        int ClipIndex = 0;
        std::string ClipName;
        float Threshold = 0.f;            // 1D
        glm::vec2 Position{ 0.f };        // 2D
        float TimeScale = 1.f;
        std::string DirectParameter;      // Direct
        bool Mirror = false;
    };

    struct AnimState
    {
        std::string Name;
        AnimStateType Type = AnimStateType::State;
        std::string ClipName;
        int ClipIndex = 0;
        float Speed = 1.f;
        bool Loop = true;
        float CycleOffset = 0.f;
        bool Mirror = false;
        bool FootIK = false;
        bool WriteDefaults = true;
        std::string MotionTimeParameter;  // if set this parameter drives the normalised time
        std::string SpeedParameter;       // if set the speed is multiplied by this parameter
        std::string Tag;
        glm::vec2 EditorPosition{ 0.f };
        std::vector<std::string> Behaviours;
        std::vector<AnimNotify> Notifies;

        // Blend tree. If set, the samples come from this Blend Space asset (.cqblendspace): the type (1D / 2D) and the
        // children are set up on load
        std::string BlendSpace;
        AnimBlendTreeType BlendType = AnimBlendTreeType::Simple1D;
        std::string BlendParameter;
        std::string BlendParameterY;
        std::vector<AnimBlendChild> BlendChildren;
    };

    // A state machine: a layer's root or a nested Sub-State Machine
    struct AnimStateMachine
    {
        std::string Name;
        std::string DefaultState;
        std::vector<AnimState> States;
        std::vector<AnimTransition> Transitions;
        std::vector<AnimStateMachine> SubStates;   // nested sub-state machines

        // Editor layout
        glm::vec2 EditorPosition{ 0.f };            // this node's position in the parent machine
        glm::vec2 EntryPosition{ 50.f, 200.f };
        glm::vec2 AnyStatePosition{ 50.f, 330.f };
        glm::vec2 ExitPosition{ 760.f, 200.f };
        glm::vec2 ParentPosition{ 420.f, 60.f };    // the "(Up)" node (inside a sub-state)
    };

    // The old name (backward compatibility)
    using AnimSubStateData = AnimStateMachine;

    enum class AnimLayerBlending
    {
        Override = 0, Additive
    };

    struct AnimLayer : AnimStateMachine
    {
        float Weight = 1.f;
        bool Solo = false;
        bool Mute = false;
        AnimLayerBlending Blending = AnimLayerBlending::Override;
        // Avatar Mask / Layered blend per bone: if set the layer affects only this bone and below (e.g. "spine_01")
        std::string FromBone;
        // Avatar Mask asset (.cqmask, Unity Layer > Mask): if set the layer blends only the bones in the mask
        std::string AvatarMask;
        // If set the layer weight is read from this float parameter (0..1; e.g. the upper body
        // while aiming)
        std::string WeightParameter;

        AnimLayer() { Name = "Base Layer"; }
    };

    struct AnimParameter
    {
        std::string Name;
        AnimParameterType Type = AnimParameterType::Float;
        float DefaultValue = 0.f;
    };

    // The runtime state of a layer (kept inside AnimationComponent)
    struct AnimLayerRuntime
    {
        std::string CurrentState;
        float StateTime = 0.f;            // seconds (the state speed applied)
        float PreviousNormalized = 0.f;
        float CurrentNormalized = 0.f;    // editor display
        float CurrentDuration = 0.f;
        // The blend tree's duration changes with the blend weights (walk 1.3 s, run 0.9 s, sprint 0.7 s): the accumulated
        // seconds keep the duration they were computed with; when the duration changes they are scaled to the same
        // normalised phase (Unity / Unreal synced blending). Otherwise the step phase jumps when the speed changes (the
        // legs jitter back and forth when touching Shift or turning around suddenly)
        float TimeDuration = 0.f;
        std::string TimeDurationState;
        float NextTimeDuration = 0.f;
        std::string NextDurationState;

        bool InTransition = false;
        std::string NextState;
        float NextTime = 0.f;
        float NextNormalized = 0.f;
        float TransitionElapsed = 0.f;
        float TransitionDuration = 0.f;
        AnimTransition ActiveTransition;

        float EffectiveWeight = 1.f;

        // Open Notify States: (state, notify name)
        std::vector<std::pair<std::string, std::string>> ActiveNotifyStates;
    };

    class CQ_API AnimationController
    {
    public:
        std::vector<AnimLayer> Layers;
        std::vector<AnimParameter> Parameters;
        int NextNodeID = 1;

        bool Serialize(const std::string& filepath) const;
        // .cqcont or .cqoverride (Animator Override Controller: a base controller + a clip replacement list)
        static std::shared_ptr<AnimationController> Deserialize(const std::string& filepath);

        // Animator Override Controller (Unity): clip name -> new clip name. When the override is loaded the states'
        // clip names change, and their indices are found in the model by name (ResolveClips on the first update)
        bool PendingClipResolve = false;
        void ResolveClips(const struct Model& model);
        // All clip names in the base controller (states + blend tree children, in order, without
        // repeats)
        std::vector<std::string> CollectClipNames() const;
        // Apply a Blend Space asset to the state: type + children (the clip indices from the model by name,
        // ResolveClips)
        static bool ApplyBlendSpace(AnimState& state);
        // A new controller with the default "Base Layer"
        static std::shared_ptr<AnimationController> CreateDefault();

        AnimLayer* GetLayer(const std::string& name);
        // Searches the layer root (old API)
        AnimState* GetState(AnimLayer& layer, const std::string& name);
        AnimState* GetDefaultState(AnimLayer& layer);

        // Search a state in the machine tree (nested included); owner: the machine containing the
        // state
        static AnimState* FindState(AnimStateMachine& machine, const std::string& name, AnimStateMachine** owner = nullptr);
        static const AnimState* FindState(const AnimStateMachine& machine, const std::string& name, const AnimStateMachine** owner = nullptr);
        static AnimStateMachine* FindSubMachine(AnimStateMachine& machine, const std::string& name, AnimStateMachine** parent = nullptr);
        static const AnimStateMachine* FindSubMachine(const AnimStateMachine& machine, const std::string& name, const AnimStateMachine** parent = nullptr);
        // Are all state / sub-state names in a machine (and its sub-machines) unique
        static bool IsNameUsed(const AnimStateMachine& root, const std::string& name);
        static std::string MakeUniqueName(const AnimStateMachine& root, const std::string& base);
        // Renames in all transitions and default state references
        static void RenameNode(AnimStateMachine& root, const std::string& oldName, const std::string& newName);
        // Renames a parameter in all conditions / blend trees
        void RenameParameter(const std::string& oldName, const std::string& newName);
        AnimParameter* FindParameter(const std::string& name);
    };
}
