#pragma once

#include "Core/Base/Base.h"

#include <string>
#include <vector>

// Test Script + Test Runner (the counterpart of the Unity Test Framework): the Test* methods in scripts deriving
// from TestScript run in Edit Mode, the PlayTest* methods in Play Mode. Assert calls write the result.
namespace Conqueror
{
    class Scene;
}

namespace Conqueror::Scripting
{
    class NativeRegistry;
}

namespace Conqueror::Scripting::TestRunner
{
    enum class Status { NotRun, Running, Passed, Failed };

    struct Test
    {
        std::string Script;     // an absolute path
        std::string Class;
        std::string Method;
        bool PlayMode = false;
        Status State = Status::NotRun;
        std::vector<std::string> Messages;
        double Seconds = 0.0;
    };

    CQ_API std::vector<Test>& Tests();
    CQ_API void Refresh();
    // All if the selected name is empty
    CQ_API void RunEditMode(const std::string& onlyMethod = "");
    // Prepare to start the Play Mode tests; EditorLayer enters Play, then Update is called every frame
    CQ_API void QueuePlayMode(const std::string& onlyMethod = "");
    CQ_API bool HasQueuedPlayMode();
    // true: done, Play can be stopped
    CQ_API bool UpdatePlayMode(Scene& scene, float dt);
    CQ_API void CancelPlayMode();
    CQ_API int CountWithStatus(Status status);
    // The "Test Script" template
    CQ_API std::string NewScriptTemplate(const std::string& className);
    void RegisterNatives(NativeRegistry* vm);
    // Editor Utility script: the Run method runs in the editor scene
    CQ_API bool RunEditorUtility(const std::string& script, Scene* scene, std::string* error = nullptr);
    CQ_API bool IsEditorUtility(const std::string& script);
}
