#pragma once

#include "Core/Base/Base.h"

#include <string>
#include <vector>

// The counterpart of Unreal's Gameplay Tags: dotted hierarchical tags ("Status.Burning",
// "Ability.Fire.Ball"). A parent tag query covers the child tags: a "Status" query matches an object
// carrying "Status.Burning". Unlike the game tag (the Tag field, a single value) an object carries as many
// gameplay tags as it wants.
namespace Conqueror
{
    class Scene;
    class Entity;

    struct GameplayTagsComponent
    {
        // Inspector: tags separated by commas or line breaks
        std::string Tags;

        // Runtime: the parsed list (rebuilt when the Tags text changes)
        std::vector<std::string> Parsed;
        std::string ParsedFrom;
    };

    namespace GameplayTags
    {
        // The "A.B" tag matches the "A" query (exact=false), always matches "A.B"
        CQ_API bool Matches(const std::string& owned, const std::string& query, bool exact = false);
        CQ_API bool IsValidTag(const std::string& tag);
        CQ_API std::string Normalize(const std::string& tag);   // clean up spaces and extra dots

        CQ_API const std::vector<std::string>& Get(Entity entity);
        CQ_API bool Has(Entity entity, const std::string& query, bool exact = false);
        CQ_API bool HasAny(Entity entity, const std::vector<std::string>& queries, bool exact = false);
        CQ_API bool HasAll(Entity entity, const std::vector<std::string>& queries, bool exact = false);
        CQ_API bool Add(Entity entity, const std::string& tag);
        CQ_API bool Remove(Entity entity, const std::string& tag, bool removeChildren = false);
        CQ_API std::vector<uint32_t> FindEntities(Scene& scene, const std::string& query, bool exact = false);

        // Extra tag sources (e.g. the Ability System's tags from effects) join the queries
        using ExtraTagSource = std::vector<std::string> (*)(Entity entity);
        CQ_API void SetExtraSource(ExtraTagSource source);
        CQ_API std::vector<std::string> GetAll(Entity entity);   // component + extra sources
    }

    void RegisterGameplayTagComponents();
}
