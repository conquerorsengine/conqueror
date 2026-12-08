#pragma once

#include <functional>
#include <string>

namespace Conqueror::Editor::AudioAssetsInspector
{
    // Audio Mixer asset (.cqmixer): groups, output group, open the mixer window
    void DrawMixer(const std::string& path);
    // Audio Random Container (.cqaudiorandom): clips, random volume / pitch, order, repeat, test play
    void DrawRandomContainer(const std::string& path);
    // Interactive music (Godot Audio Stream Playlist / Synchronized / Interactive): tracks, layers, clips, transition table, preview
    void DrawMusic(const std::string& path);
    // Open the Audio Mixer window (bound by EditorLayer)
    void SetOpenMixerWindow(std::function<void()> open);
}
