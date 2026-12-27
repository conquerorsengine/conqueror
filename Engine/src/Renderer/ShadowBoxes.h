#pragma once

#include "BoxMerge.h"
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"

#include <glm/glm.hpp>

#include <algorithm>
#include <vector>

namespace Conqueror
{
    // Reduces the world boxes of moving shadow casters (min, max pairs) to at most maxBoxes boxes: at every step the pair whose
    // union adds the least volume merges (parts of the same object, its place in this and the previous frame). The extras used to
    // always merge into the last box: the whole arena between distant moving targets and the player's weapon
    // became a single box, the ground and the cubes counted as "inside a moving shadow" and the history was not
    // trusted, and the gaps between the cubes blinked while walking in the game (it did not happen in the
    // Viewport since there were no moving objects there). The shadow's shift stays in the two w's (Renderer3D::GetMovingShadowBoxes), unknown for a merged pair that slid differently
    inline void MergeShadowBoxes(std::vector<glm::vec4>& minMax, size_t maxBoxes)
    {
        if (minMax.size() <= maxBoxes * 2)
            return;
        static BoxMerge s_Boxes;
        static std::vector<glm::vec2> s_Shifts;
        s_Boxes.Clear();
        s_Shifts.clear();
        for (size_t i = 0; i + 1 < minMax.size(); i += 2)
        {
            s_Boxes.Add(glm::vec3(minMax[i]), glm::vec3(minMax[i + 1]));
            s_Shifts.push_back(glm::vec2(minMax[i].w, minMax[i + 1].w));
        }
        while (s_Boxes.Count() > maxBoxes)
        {
            const auto [a, b] = s_Boxes.Cheapest();
            // One object's boxes of this and the previous frame are the usual pair: its speed changed a little in between
            const glm::vec2 shiftA = s_Shifts[a], shiftB = s_Shifts[b];
            const bool sameShift = glm::length(shiftA - shiftB) <= 0.1f * std::max(glm::length(shiftA), glm::length(shiftB)) + 0.0005f;
            s_Shifts[a] = sameShift ? 0.5f * (shiftA + shiftB) : glm::vec2(Renderer3D::kUnknownShadowShift);
            s_Boxes.Join(a, b, false);
            s_Shifts[b] = s_Shifts.back();
            s_Shifts.pop_back();
        }
        minMax.clear();
        for (size_t i = 0; i < s_Boxes.Count(); ++i)
        {
            minMax.push_back(glm::vec4(s_Boxes.Lo(i), s_Shifts[i].x));
            minMax.push_back(glm::vec4(s_Boxes.Hi(i), s_Shifts[i].y));
        }
    }
}
