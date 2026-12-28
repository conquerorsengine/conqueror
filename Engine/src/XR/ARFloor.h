#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

// Which part of the camera picture is the floor? The feature points of a phone are few (a dozen on a carpet), their outline is crooked and reaches behind
// walls. The pictures say much more: between two places the device was at, everything that lies on the floor moves in the picture exactly as the floor's
// height says, a wall, a bed or a box moves differently. So the picture taken from the other place is laid onto a height and compared patch by patch
// (a plane sweep, as phones with a depth API do it): the heights at which many places agree are the surfaces of the room, the lowest is the floor, and
// the places that agree with the floor's height and with no other are the floor.
// A mirror shows a floor behind the wall, at the right height: only what is joined to the part of the room the device is in counts.
namespace Conqueror::ARCore
{
    // A small grey picture of the camera and where it was taken. Rotation: world -> camera (x right, y down, z forward in the picture)
    struct GreyPicture
    {
        int Width = 0, Height = 0;
        std::vector<uint8_t> Pixels;
        float FocalX = 0.0f, FocalY = 0.0f, CenterX = 0.0f, CenterY = 0.0f;
        glm::vec3 Position{ 0.0f };
        glm::mat3 Rotation{ 1.0f };
        double Time = 0.0;   // s
    };

    // Makes one of a camera's picture (its brightness, 8 bits per pixel; rowBytes and pixelBytes: the way to the next row / pixel), about 320 pixels wide.
    // focal length and centre in pixels of the big picture; pose: that of the camera itself with x right and y up in this picture, looking along -z
    CQ_API GreyPicture ShrinkPicture(const uint8_t* pixels, int width, int height, int rowBytes, int pixelBytes, const glm::vec2& focal, const glm::vec2& center,
                                     const glm::vec3& position, const glm::mat3& orientation, double time);
    // The picture's rotation (world -> camera, y down) of such a pose
    CQ_API glm::mat3 PictureRotation(const glm::mat3& orientation);

    class CQ_API FloorFinder
    {
    public:
        static constexpr float kCell = 0.06f;   // m
        struct Result
        {
            bool HeightKnown = false;
            float Height = 0.0f;
            float Area = 0.0f;                             // m2
            std::vector<std::vector<glm::vec2>> Outline;   // world x and z: pieces counter-clockwise (seen with x right, z up), holes clockwise
            uint32_t Version = 0;                          // counts the changes
            // The same as cells
            int Columns = 0, Rows = 0;
            glm::vec2 Origin{ 0.0f };
            std::vector<uint8_t> Inside, Blocked;          // Blocked: something else was seen there
        };

        FloorFinder();
        ~FloorFinder();
        void Reset();
        // Has the device moved enough since the last picture that a new one tells something?
        bool Wants(const glm::vec3& position, const glm::mat3& rotation, double time) const;
        // The search runs beside the frames; a picture that comes while it still works on the last one is left out.
        // guess: the floor's height as planes and feature points say, null if they say nothing yet
        void Add(GreyPicture&& picture, const float* guess);
        // Takes over what the search has found
        const Result& Update();
        const Result& Get() const { return m_Result; }
        void Wait();   // tests: until the search is through
        static bool Inside(const Result& result, float x, float z);
        // Something else than the floor was seen there
        static bool Blocked(const Result& result, float x, float z);
        // Can something stand at this place, seen from the camera? The found floor, or its next half metre when nothing else was seen on the way there.
        // Behind a wall, in a mirror or on a bed: no
        static bool Allows(const Result& result, const glm::vec3& camera, float x, float z);

#if defined(CQ_FLOOR_TUNING)
        int Why(float x, float z) const;
#endif

    private:
        struct State;
        std::unique_ptr<State> m_State;
        Result m_Result;
    };

    // Draws a room with a carpet, a mirror, a bed and a box and looks what the search makes of it (the test ar_floor_selftest)
    CQ_API bool FloorSelfTest(std::string& report);
}
