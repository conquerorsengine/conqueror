#pragma once

#include "Core/Base/Base.h"
#include "Core/Project/Project.h"

#include <glm/glm.hpp>

#include <functional>
#include <string>
#include <vector>

// Splash screen layout (Player Settings > Splash Image): the built game (RuntimeLayer) and the editor's preview use the same
// calculation. The steps are shown in order; one or two logos per step (the project logo + the engine logo next to / above /
// below it).
namespace Conqueror::Splash
{
    struct Item
    {
        std::string Image;           // project-relative path (empty for the engine logo)
        bool EngineLogo = false;
    };

    struct Step
    {
        std::vector<Item> Items;     // 1: a single logo, 2: the project logo + the engine logo
        float Duration = 2.0f;
    };

    struct DrawItem
    {
        const Item* Source = nullptr;
        glm::vec2 Center{ 0.0f };    // pixels, top-left origin
        glm::vec2 Size{ 0.0f };
        float Alpha = 1.0f;
    };

    CQ_API std::vector<Step> BuildSteps(const SplashSettings& settings);
    CQ_API float TotalDuration(const std::vector<Step>& steps);
    // aspectOf: the image's width / height ratio (0 if it cannot be loaded: not drawn)
    CQ_API void Layout(const SplashSettings& settings, const std::vector<Step>& steps, float time, const glm::vec2& window,
                       const std::function<float(const Item&)>& aspectOf, std::vector<DrawItem>& out);
    // Background image: a rectangle covering the screen (the overflow cropped)
    CQ_API void CoverRect(float imageAspect, const glm::vec2& window, glm::vec2& center, glm::vec2& size);
}
