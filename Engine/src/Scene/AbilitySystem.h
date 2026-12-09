#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <limits>
#include <string>
#include <vector>

// The counterpart of Unreal's Gameplay Ability System (GAS), used from scripts:
//  - Attributes: Health, Mana, Stamina ... a base (Base) and a current (Current) value, lower / upper limits
//  - Gameplay Effects: instant (changes Base), with a duration (a temporary modifier on Current), periodic (applied to Base
//    every period: poison, healing), stacking (refresh / stack / separate), gameplay tags granted for the duration
//  - Abilities: cooldown, cost (attribute + amount), required / blocking tags; when activated
//    OnAbilityActivated(name) goes to the scripts, the script writes the behaviour
//  - Events: OnAttributeChanged(name, old, new), OnAttributeDepleted(name), OnEffectApplied(name), OnEffectRemoved(name)
namespace Conqueror
{
    class Scene;
    class Entity;

    struct GameplayAttribute
    {
        std::string Name;
        float Base = 0.0f;
        float Current = 0.0f;
        float Min = -std::numeric_limits<float>::infinity();
        float Max = std::numeric_limits<float>::infinity();
    };

    enum class ModifierOp : int { Add = 0, Multiply, Override };

    struct AttributeModifier
    {
        std::string Attribute;
        ModifierOp Op = ModifierOp::Add;
        float Value = 0.0f;
    };

    enum class EffectStacking : int { None = 0, Refresh, Stack };

    struct GameplayEffectSpec
    {
        std::string Name;
        float Duration = 0.0f;          // 0 instant, < 0 infinite, > 0 seconds
        float Period = 0.0f;            // > 0: periodic (apply to Base every period)
        bool ExecuteOnApply = true;     // in a periodic effect, the first tick when applied
        std::vector<AttributeModifier> Modifiers;
        std::vector<std::string> GrantedTags;
        std::vector<std::string> RequiredTags;    // not applied if missing on the target
        std::vector<std::string> BlockedTags;     // not applied if the target has it (e.g. "Status.Immune")
        EffectStacking Stacking = EffectStacking::Refresh;
        int MaxStacks = 1;
    };

    struct ActiveGameplayEffect
    {
        uint32_t Handle = 0;
        GameplayEffectSpec Spec;
        float Remaining = 0.0f;
        float PeriodTimer = 0.0f;
        int Stacks = 1;
        uint32_t Source = 0xFFFFFFFFu;
    };

    struct GameplayAbilitySpec
    {
        std::string Name;
        float Cooldown = 0.0f;
        std::string CostAttribute;
        float CostAmount = 0.0f;
        std::vector<std::string> RequiredTags;
        std::vector<std::string> BlockedTags;
        float CooldownRemaining = 0.0f;
        int Activations = 0;
    };

    struct AbilitySystemComponent
    {
        // Inspector definitions (one item per line):
        //   Attributes: "Health 100 0 100"  (name base [min max])
        //   Abilities:  "Fireball cooldown=2 cost=Mana:20 blocked=Status.Stunned required=State.Armed"
        std::string Attributes = "Health 100 0 100\nMana 50 0 50";
        std::string Abilities;
        bool ShowDebug = false;

        // Runtime
        bool Initialized = false;
        std::vector<GameplayAttribute> AttributeList;
        std::vector<ActiveGameplayEffect> Effects;
        std::vector<GameplayAbilitySpec> AbilityList;
        uint32_t NextHandle = 1;
        std::string LastFailure;
        std::string State;              // A read-only summary in the Inspector (while Show Debug is on)

        AbilitySystemComponent() = default;
        // A copy carries only the definitions: the runtime state is set up from scratch when entering play
        // mode / in a prefab instance
        AbilitySystemComponent(const AbilitySystemComponent& o) : Attributes(o.Attributes), Abilities(o.Abilities), ShowDebug(o.ShowDebug) {}
        AbilitySystemComponent& operator=(const AbilitySystemComponent& o)
        {
            if (this != &o)
            {
                Attributes = o.Attributes;
                Abilities = o.Abilities;
                ShowDebug = o.ShowDebug;
                Initialized = false;
                AttributeList.clear();
                Effects.clear();
                AbilityList.clear();
                State.clear();
            }
            return *this;
        }
    };

    namespace AbilitySystem
    {
        CQ_API AbilitySystemComponent* Get(Entity entity, bool create = false);
        CQ_API void EnsureInitialized(Entity entity);
        CQ_API GameplayAttribute* FindAttribute(Entity entity, const std::string& name);
        CQ_API float GetAttribute(Entity entity, const std::string& name, float fallback = 0.0f);
        CQ_API float GetAttributeBase(Entity entity, const std::string& name, float fallback = 0.0f);
        CQ_API bool SetAttributeBase(Entity entity, const std::string& name, float value);
        CQ_API bool DefineAttribute(Entity entity, const std::string& name, float base, float minValue, float maxValue);

        // 0 = not applied (a required / blocking tag), returns 1 instead of 0 for an instant effect
        // (leaves no trace)
        CQ_API uint32_t ApplyEffect(Entity target, const GameplayEffectSpec& spec, uint32_t source = 0xFFFFFFFFu);
        CQ_API int RemoveEffect(Entity target, uint32_t handle);
        CQ_API int RemoveEffectsByName(Entity target, const std::string& name);
        CQ_API int GetEffectStacks(Entity target, const std::string& name);

        CQ_API bool GrantAbility(Entity entity, const GameplayAbilitySpec& spec);
        CQ_API bool TryActivateAbility(Entity entity, const std::string& name);
        CQ_API float GetCooldownRemaining(Entity entity, const std::string& name);

        // Definition parsers (Inspector text, a Data Table row)
        CQ_API bool ParseModifiers(const std::string& text, std::vector<AttributeModifier>& out);   // "Health:add:-10; Speed:mul:0.5"
        CQ_API std::vector<std::string> ParseTagList(const std::string& text);                     // "A.B, C" ya da "A.B|C"

        CQ_API void Update(Scene& scene, float dt);
    }

    void RegisterAbilitySystemComponents();
}
