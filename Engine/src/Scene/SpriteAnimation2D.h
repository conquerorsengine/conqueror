#pragma once

#include "Core/Base/Base.h"

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include <string>
#include <vector>

// Counterparts of Unity's 2D Animation package:
// - Sprite Library: the .cqspritelib asset (category + label -> sprite); added to an object, the ones below it use it
// - Sprite Resolver: picks the image of the Sprite Renderer on the same object from the library by category / label (costume, facial expression,
//   frame-by-frame animation: Label Index can be animated)
// - Sprite Skin: bends a single sprite with 2D bones (Bone 2D); the sprite is split into a grid mesh, every vertex is bound to the nearest bones
//   with weights (Bind Bones), and the mesh deforms when the bones turn
namespace Conqueror
{
    class Scene;
    struct SpriteRendererComponent;

    struct SpriteLibraryComponent
    {
        std::string Asset;                    // .cqspritelib
    };

    struct SpriteResolverComponent
    {
        std::string Category;
        std::string Label;
        int LabelIndex = -1;                  // >= 0: the label at that index in the category (for animation); -1: the Label field
        // Runtime
        int AppliedIndex = -1;
        std::string AppliedKey;
    };

    struct SpriteSkinComponent
    {
        uint64_t RootBone = 0;                // the root of the bone hierarchy (Bone 2D)
        int GridX = 6, GridY = 6;             // mesh cells (in Bind Bones)
        // Binding data (Bind Bones): bones by name path from the root (a prefab copy finds its own bones)
        std::vector<std::string> BonePaths;
        std::vector<glm::mat4> BindInverse;   // inverse(bone world) * sprite world at binding
        std::vector<glm::vec2> Vertices;      // sprite yerel
        std::vector<glm::vec2> UVs;           // the ratio inside the sprite rectangle (0..1)
        std::vector<glm::ivec4> BoneIndex;    // at most 4 bones per vertex (-1 none)
        std::vector<glm::vec4> BoneWeight;
        std::vector<uint32_t> Indices;        // the Skinning Editor mesh (a grid if empty)
        int BoundGridX = 0, BoundGridY = 0;
        // Bilgi
        int BoundBones = 0;
        int BoundVertices = 0;
    };

    namespace SpriteAnimation2D
    {
        // Sprite Resolvers (every frame in the editor and in the game)
        CQ_API void Update(Scene& scene);
        // Draws the deformed mesh if a Sprite Skin is bound (true); otherwise the caller draws the
        // normal sprite
        CQ_API bool DrawSkinned(Scene& scene, entt::entity entity, SpriteRendererComponent& sprite, const glm::vec4& color);
        // Builds and binds Bone 2D objects from the sprite's Skinning Editor bones (Unity Sprite Skin > Create Bones)
        CQ_API bool CreateBones(Scene& scene, entt::entity entity, std::string& error);
        // Bind the bones in the current pose: a grid mesh + automatic weights
        CQ_API bool Bind(Scene& scene, entt::entity entity, std::string& error);
        CQ_API void Unbind(SpriteSkinComponent& skin);
        // Library helpers (Inspector drop-down lists)
        CQ_API std::string FindLibraryAsset(Scene& scene, entt::entity entity);
        CQ_API std::vector<std::string> Categories(const std::string& libraryAsset);
        CQ_API std::vector<std::string> Labels(const std::string& libraryAsset, const std::string& category);
    }

    void RegisterSpriteAnimation2DComponents();
}
