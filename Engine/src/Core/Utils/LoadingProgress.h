#pragma once

#include "Core/Base/Base.h"

#include <functional>
#include <string>

// Progress reporting during long loads (270): scene parsing, model import, texture loading ... tell what they are doing here; if
// there is a listener (the editor's project-open loading screen) it draws it. Without a listener a call is free (a single empty
// check)
namespace Conqueror::LoadingProgress
{
    // step: the stage ("Loading scene"), detail: what is being processed ("Importing Assets/Models/Sofa.glb"), fraction: 0..1 (<
    // 0: unchanged)
    using Handler = std::function<void(const std::string& step, const std::string& detail, float fraction)>;

    CQ_API void SetHandler(Handler handler);   // empty: off
    CQ_API bool Active();
    CQ_API void Report(const std::string& step, const std::string& detail, float fraction = -1.0f);
    // Maps a stage's progress to the [begin, end] range of the overall bar (e.g. the scene load 0.15 ..
    // 0.95)
    CQ_API void SetRange(float begin, float end);
    CQ_API void ReportPart(const std::string& step, const std::string& detail, float partFraction);
}
