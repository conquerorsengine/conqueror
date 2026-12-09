#pragma once

#include <memory>
#include <string>

namespace Conqueror { class Material; }

// The material preview at the bottom of Unity's Inspector (Unreal Material Editor "Viewport", Godot's material preview): the
// material on a sphere (or a cube / plane / cylinder), with sunlight and the sky reflection. The image is live: a value
// changed in the Inspector shows on the sphere in the same frame (the preview scene uses the material's shared instance). It
// turns when dragged.
namespace Conqueror::Editor::MaterialPreview
{
    // In a material asset's Inspector: a "Preview" header + a square image + the shape choice
    void Draw(const std::string& materialPath);
    // A small sphere in the material header of an object's Inspector (as in Unity's "Lit (Material)" header). key: the
    // material path, or "instance:<ID>" for an instance material
    bool Thumbnail(const std::shared_ptr<Material>& material, const std::string& key, float size);
    // Tests / automation: the last large preview's average colour in the middle (0-1, sRGB) and the
    // draw count
    bool LastStats(float rgb[3], int& renders);
    // The last large preview's texture (tests write it to a PNG)
    unsigned int LastTexture();
}
