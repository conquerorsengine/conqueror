#pragma once

#include <string>

namespace Conqueror
{
    struct CurveAsset;
}

namespace Conqueror::Editor::CurveInspector
{
    // .cqcurve Inspector (Unreal's Curve editor / Unity's curve window): type, pre / post infinity, preset curves, a
    // curve editor (add / drag / delete keys, Auto / Linear / Constant / Free tangents, tangent handles, zoom, Frame
    // All), the selected key's fields; a gradient preview for a Color curve.
    void Draw(const std::string& path);

    // Curve editor (other windows may use it too); true when it changes
    bool CurveEditorWidget(const char* id, CurveAsset& curve, float height = 230.0f);
}
