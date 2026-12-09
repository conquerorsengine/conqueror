#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>
#include <entt/entt.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace Conqueror
{
    class Scene;
    struct Model;

    // Unity Tree Creator (GameObject > 3D Object > Tree): a procedural tree generated from a seed. The groups form a
    // hierarchy: the branch group coming out of the root (the trunk) -> branches -> twigs -> leaves. Each group has a
    // distribution (frequency, layout, growth angle / scale), a shape (length, radius, crinkliness, seek sun, noise, flare)
    // and a material. The generated mesh (bark + leaves) is given to the same entity's Mesh Renderer as a model: shadows,
    // selection and lighting come ready
    struct TreeGroup
    {
        enum class Kind : int { Branch = 0, Leaf };
        enum class Distribution : int { Random = 0, Alternate, Opposite, Whorled };
        enum class LeafShape : int { Plane = 0, Cross, TriCross };

        std::string Name;
        Kind Type = Kind::Branch;
        int Parent = -1;                        // parent group (-1: the root, Unity Tree Root Node)
        // Distribution (Unity Distribution)
        int Seed = 1;                           // the group's own seed (Unity Group Seed)
        int Frequency = 1;                      // how many per parent branch
        Distribution Mode = Distribution::Random;
        int Whorl = 3;                          // Whorled: the number in a ring
        float Twirl = 0.0f;                     // extra rotation between consecutive branches / rings (degrees)
        glm::vec2 Range{ 0.0f, 1.0f };          // the distribution range along the parent branch (0 root, 1 tip)
        glm::vec2 GrowthScale{ 1.0f, 1.0f };    // scale at the root / tip of the parent branch
        glm::vec2 GrowthAngle{ 0.0f, 0.0f };    // angle relative to the parent branch's axis (degrees), at its root / tip
        // Shape: branch
        glm::vec2 Length{ 8.0f, 10.0f };        // metres (a ratio of the parent branch's length if Relative Length is on)
        bool RelativeLength = false;
        float Radius = 0.3f;                    // metres (does not exceed the parent branch's radius at that point)
        float CapTaper = 0.2f;                  // tip radius / root radius
        float Crinkliness = 0.1f;               // random bending of the branch
        float SeekSun = 0.1f;                   // -1 droops down .. 1 seeks up
        float Noise = 0.1f;                     // the roughness on the bark surface
        float FlareRadius = 0.0f;               // root flare (ratio of the radius)
        float FlareHeight = 0.1f;               // the height of the flare (ratio of the length)
        // Shape: leaf
        glm::vec2 Size{ 0.5f, 0.7f };           // metre
        LeafShape Shape = LeafShape::Plane;
        float PerpendicularAlign = 0.0f;        // the leaf face perpendicular to the parent branch
        float HorizontalAlign = 0.0f;           // the leaf face up (horizontal)
        // Material (.cqmat); empty = the default bark / leaf
        std::string Material;
        // Wind (Wind Zone): the group's bending with the main wind, its own sway and the leaf edge flutter (Unity Main
        // Wind, Main Turbulence, Edge Turbulence)
        float MainWind = 1.0f;
        float MainTurbulence = 1.0f;
        float EdgeTurbulence = 1.0f;
    };

    struct TreeComponent
    {
        int Seed = 1234;
        float LODQuality = 0.6f;                // branch cross-section and length segments
        float AreaSpread = 0.0f;                // the radius over which several trunks spread when they come out of the root (metres)
        float GroundOffset = 0.0f;              // how deep the trunk is sunk into the ground (metres)
        std::vector<TreeGroup> Groups;          // in order: a group's parent group always comes before it
        int SelectedGroup = 0;                  // editor: the group edited in the Inspector

        // Runtime (not serialised)
        uint64_t BuiltHash = 0;
        std::shared_ptr<Model> Generated;
        uint32_t VertexCount = 0, TriangleCount = 0;
        float Height = 1.0f;                    // the height of the generated tree (the scale of the wind sway)
        float LeafFlutter = 1.0f;               // the mean Edge Turbulence of the leaf groups

        TreeComponent();
    };

    namespace TreeCreator
    {
        // Trunk + branches + twigs + leaves
        CQ_API void MakeDefault(TreeComponent& tree);
        CQ_API TreeGroup MakeGroup(TreeGroup::Kind kind, int parent, const std::string& name);
        CQ_API uint64_t Hash(const TreeComponent& tree);
        CQ_API std::shared_ptr<Model> Generate(const TreeComponent& tree, uint32_t* vertices = nullptr, uint32_t* triangles = nullptr);
        // Regenerates the trees whose settings changed and gives them to the Mesh Renderer (before
        // drawing, cheap every frame)
        CQ_API void Update(Scene& scene);
        // Deletes the group and its subgroups, fixes the parent group indices
        CQ_API void RemoveGroup(TreeComponent& tree, int index);
        // Copies the group (without its subgroups) under the same parent group
        CQ_API int DuplicateGroup(TreeComponent& tree, int index);
        // If the entity is a generated tree and there is Wind Zone wind, the wind for drawing / shadows (the same as
        // Renderer3D::SetDrawWind)
        CQ_API bool WindFor(Scene& scene, entt::entity entity, glm::vec4& wind, glm::vec2& params);
    }

    void RegisterTreeComponents();
}
