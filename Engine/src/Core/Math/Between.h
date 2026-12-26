#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

// Between two poses. What did not move stays exactly where it is: glm::mix(a, a, t) = a (1 - t) + a t is off by a rounding error that changes with t, so a
// standing player (and the camera on it) moved by a millionth of a unit from frame to frame between the physics steps; an edge that lies exactly on a sample
// position went back and forth between a cube and the sky (TSAA after Play)
namespace Conqueror::Math
{
    template <glm::length_t L>
    inline glm::vec<L, float, glm::defaultp> Between(const glm::vec<L, float, glm::defaultp>& a, const glm::vec<L, float, glm::defaultp>& b, float t)
    {
        return a + (b - a) * t;
    }

    inline glm::quat Between(const glm::quat& a, const glm::quat& b, float t) { return a == b ? b : glm::slerp(a, b, t); }
}
