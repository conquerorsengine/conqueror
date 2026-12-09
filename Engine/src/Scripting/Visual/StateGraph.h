#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>
#include <vector>

// State Graph (.cqstategraph, Unity Visual Scripting State Graph / Unreal State Tree): a state machine; every state
// runs its own script (a .cqgraph or a script in any language), transitions depend on time, a key, a trigger or a
// variable. Added to the Script component like a script.
namespace Conqueror::Scripting
{
    class NativeRegistry;
}

namespace Conqueror::Scripting::StateGraphs
{
    constexpr const char* Extension = ".cqstategraph";
    constexpr const char* Kind = "StateGraph";

    // Send a trigger (all running State Graphs of this entity); if a transition handles it, it is queued
    CQ_API bool Trigger(uint32_t entity, const std::string& name);
    CQ_API bool SetVariable(uint32_t entity, const std::string& name, bool value);
    CQ_API std::string CurrentState(uint32_t entity);
    // Editor: this file's currently running state nodes
    CQ_API std::vector<int> ActiveNodes(const std::string& path);
    void RegisterNatives(NativeRegistry* vm);
}
