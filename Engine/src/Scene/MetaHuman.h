#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <string>
#include <vector>

// MetaHuman support (Unreal): the parts of a MetaHuman export (MetaHuman Creator / Bridge -> FBX / glTF) merge into a single
// character. The parts are recognised by name (body, face, hair, eyebrows, eyelashes, beard, eyes, teeth, clothing); the parts
// other than the body follow the body skeleton with Leader Pose (Unreal "Set Leader Pose Component"), and the materials switch to
// the shading model (skin: Subsurface, hair: Hair, alpha-clipped cards). Facial animation: the 52 blend shape curves of a Live
// Link Face (iPhone ARKit) CSV recording are applied to the blend shapes of the face mesh (the same name or a mapping table).
namespace Conqueror
{
    class Scene;
    class Entity;

    // This object's skeleton follows the Leader's pose by bone name (only the shared bones; the face's own bones in its own
    // animation)
    struct LeaderPoseComponent
    {
        uint64_t Leader = 0;          // entity UUID
        // Bilgi
        int SharedBones = 0;
        std::vector<glm::mat4> BoneMatrices;   // runtime: used instead of the Animator when drawing
    };

    // Plays a Live Link Face CSV recording onto the blend shapes (ARKit: eyeBlinkLeft, jawOpen,
    // mouthSmileLeft ...)
    struct LiveLinkFaceComponent
    {
        std::string Recording;        // .csv (the Live Link Face "Export" file)
        bool Playing = true;
        bool Loop = true;
        float Speed = 1.0f;
        float Intensity = 1.0f;       // all weights are multiplied by this
        float FrameRate = 60.0f;      // the frame part of the timecode
        std::string Remap;            // "ARKitName=BlendShape; ..." (empty: the same name, with case and _L/_R / Left/Right forms tried)
        // Bilgi
        float Time = 0.0f;
        float Duration = 0.0f;
        int Curves = 0;               // the number of curves in the file
        int Mapped = 0;               // the number of curves with a counterpart in the model
    };

    // MetaHuman character root: builds the export parts in Folder as child objects
    struct MetaHumanComponent
    {
        std::string Folder;           // project-relative folder (FBX / glTF / GLB parts)
        bool SkinShading = true;      // body / face materials Subsurface (skin)
        bool HairShading = true;      // hair / eyebrows / eyelashes: Hair + alpha clipping
        // Bilgi
        int Parts = 0;
        std::string Body;
        std::string Face;
        std::vector<uint64_t> PartIds;   // the children Assemble built (deleted when rebuilt)
    };

    namespace MetaHuman
    {
        // The part type from the file name (body, face, hair, eyebrows, eyelashes, beard, mustache, eyes, teeth,
        // clothing, other)
        CQ_API std::string ClassifyPart(const std::string& fileName);
        // Builds the parts under the root (renews the children of the previous build); the number
        // of parts built
        CQ_API int Assemble(Scene& scene, Entity root, std::string& error);
        // Every frame before drawing (after the animation): Leader Pose and Live Link Face
        CQ_API void Update(Scene& scene, float dt);
        // The list of the 52 ARKit blend shape names (the Live Link Face order)
        CQ_API const std::vector<std::string>& ARKitShapes();
    }

    void RegisterMetaHumanComponents();
}
