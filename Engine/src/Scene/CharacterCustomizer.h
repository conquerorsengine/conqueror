#pragma once

#include "Core/Base/Base.h"
#include "Core/Animation/Animator.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>

// Character Customizer (like MetaHuman Creator, simplified): the proportions of a humanoid (or any) skinned model are
// changed with bone scaling / length, its look with per-instance material copies: height, head size, body width, arm /
// leg length, skin colour (light to dark), hair and eye colour, a clothing texture; skin materials switch to the
// Subsurface (skin) shading model, hair materials to the Hair model.
namespace Conqueror
{
    class Scene;
    class Skeleton;

    struct CharacterCustomizerComponent
    {
        float Height = 1.0f;
        float HeadSize = 1.0f;
        float BodyWidth = 1.0f;
        float ArmLength = 1.0f;
        float LegLength = 1.0f;
        float SkinTone = 0.3f;            // 0 light .. 1 dark
        glm::vec3 HairColor{ 0.23f, 0.15f, 0.09f };
        glm::vec3 EyeColor{ 0.25f, 0.42f, 0.55f };
        bool SkinShading = true;          // the Subsurface model on the skin materials
        std::string SkinMaterials = "skin,body,face,head";   // containing a material / mesh name (comma-separated); "*" = all
        std::string HairMaterials = "hair,brow,beard";
        std::string EyeMaterials = "eye,iris";
        // Clothing texture: the base colour of the matching materials becomes this texture (clothes, shoes, hair
        // painted in a single texture in UV space; e.g. a grey mannequin -> a dressed character). Empty = none. The
        // roughness is set for fabric too.
        std::string OutfitTexture;
        std::string OutfitMaterials = "*";
        float OutfitRoughness = 0.72f;
        bool OutfitKeepNormalMap = false;      // whether the model's own normal map (e.g. costume seams, muscles) stays

        // Runtime (not copied): a per-instance model copy (meshes shared, materials copied)
        uint64_t AppliedSignature = 0;
        std::shared_ptr<struct Model> InstanceModel;

        CharacterCustomizerComponent() = default;
        CharacterCustomizerComponent(const CharacterCustomizerComponent& o) { *this = o; }
        CharacterCustomizerComponent& operator=(const CharacterCustomizerComponent& o)
        {
            Height = o.Height; HeadSize = o.HeadSize; BodyWidth = o.BodyWidth; ArmLength = o.ArmLength; LegLength = o.LegLength;
            SkinTone = o.SkinTone; HairColor = o.HairColor; EyeColor = o.EyeColor; SkinShading = o.SkinShading;
            SkinMaterials = o.SkinMaterials; HairMaterials = o.HairMaterials; EyeMaterials = o.EyeMaterials;
            OutfitTexture = o.OutfitTexture; OutfitMaterials = o.OutfitMaterials; OutfitRoughness = o.OutfitRoughness;
            OutfitKeepNormalMap = o.OutfitKeepNormalMap;
            AppliedSignature = 0;
            InstanceModel.reset();
            return *this;
        }
    };

    namespace CharacterCustomizer
    {
        // Apply the proportions to the animation pose (before the skinning matrices)
        CQ_API void ApplyToPose(const CharacterCustomizerComponent& c, const Skeleton& skeleton, Pose& pose);
        // Update the material look (if it changed); may be called every frame
        CQ_API void Update(Scene& scene);
        CQ_API glm::vec3 SkinColor(float tone);
    }

    void RegisterCharacterCustomizerComponents();
}
