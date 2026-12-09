#pragma once

#include <functional>
#include <string>

// Animation Clip (.cqanim) Inspector: length, frame rate (Samples), Loop Time; curve and event list; open in the Animation
// window
namespace Conqueror::Editor::AnimationClipInspector
{
    void Draw(const std::string& path);

    inline std::function<void(const std::string&)> s_OpenWindow;   // EditorLayer: the Animation window
    inline std::function<void()> s_ClipChanged;                     // The Animation window rereads the open clip
}
