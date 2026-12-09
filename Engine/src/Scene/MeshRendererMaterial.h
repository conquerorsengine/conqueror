#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <filesystem>
#include <memory>
#include <string>

namespace Conqueror
{
    class Material;
    class Scene;
    class Texture2D;
    struct MeshRendererComponent;

    // Access to the Mesh Renderer's material (Unity renderer.sharedMaterial / renderer.material)
    namespace MeshRendererMaterial
    {
        // The material used for drawing (the package's Default Grid if unassigned). Never nullptr.
        CQ_API const Material& Shared(const MeshRendererComponent& renderer);

        // The material to change: if it is a shared asset (a .cqmat, a package material) or shared with other
        // objects, a "<name> (Instance)" copy is made for this object and written to (Unity renderer.material). The
        // file does not change.
        CQ_API Material& Edit(MeshRendererComponent& renderer);

        // A material from the old Mesh Renderer fields (colour, texture, normal / mask map, emission, tiling,
        // clipping, unlit) (old scenes, the scripts' old field names)
        struct LegacyFields
        {
            glm::vec4 Color{ 1.0f };
            float Metallic = 0.0f, Roughness = 0.5f, AO = 1.0f;
            glm::vec3 EmissionColor{ 0.0f };
            float EmissionStrength = 0.0f;
            bool EmissionFromTexture = false;
            glm::vec2 Tiling{ 1.0f }, Offset{ 0.0f };
            bool WorldAlignedUV = false, AlignToObject = false;
            std::shared_ptr<Texture2D> Texture, NormalMap, MaskMap;
            bool Unlit = false, AlphaClip = false;
            float AlphaClipThreshold = 0.5f;
        };
        CQ_API void Apply(Material& material, const LegacyFields& fields);

        // Shortcuts (scripts / tweens / tools)
        CQ_API glm::vec4 GetColor(const MeshRendererComponent& renderer);
        CQ_API void SetColor(MeshRendererComponent& renderer, const glm::vec4& color);
        CQ_API void SetTexture(MeshRendererComponent& renderer, const std::shared_ptr<Texture2D>& texture);

        // Deduplicates the embedded (Instance) materials in the scene by content, writes them to <dir>/*.cqmat
        // files and assigns them to the Mesh Renderers (migrating old scenes / templates). If relativeTo is given
        // (without an active project, e.g. the Hub), MaterialPath is written relative to that folder. The number
        // of renderers assigned; created = the number of new files.
        CQ_API int BakeInstances(Scene& scene, const std::filesystem::path& dir, int* created = nullptr,
                                 const std::filesystem::path& relativeTo = {});
    }
}
