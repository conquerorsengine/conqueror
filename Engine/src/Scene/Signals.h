#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>
#include <vector>

namespace Conqueror
{
    class Scene;
    namespace CQS { class Value; }

    // Godot signals: an object emits a named event, and the script methods of the objects connected to it are
    // called. Connections are made from a script (SignalConnect) or persistently with the Signal Connections
    // component. Signals the engine emits itself: body_entered / body_exited (triggers), collided, pressed (UI
    // button).
    struct SignalConnectionsComponent
    {
        // One connection per line: "signal -> TargetObject.Method" (" oneshot" may be appended; the target may be
        // "self")
        std::string Connections;

        // Runtime
        std::string AppliedFrom;
        bool Applied = false;
    };

    // Signal Receiver (Unity Timeline Signal Receiver): when a Signal asset (.cqsignal) reaches this object (a Signal
    // Emitter on the Timeline or SignalSend), the reactions run: a script method of the target object (with an
    // optional text argument).
    struct SignalReaction
    {
        std::string Signal;     // project-relative .cqsignal
        uint64_t Target = 0;    // target object UUID (0 = this object)
        std::string Method;
        std::string Argument;
    };
    struct SignalReceiverComponent
    {
        std::vector<SignalReaction> Reactions;
    };

    namespace SignalAssets
    {
        constexpr const char* Extension = ".cqsignal";
        CQ_API bool Create(const std::string& path);
        // Send a signal to the Signal Receiver on the object; the number of reactions run
        CQ_API int Send(Scene& scene, uint32_t receiver, const std::string& signalPath);
        // Are the two paths the same signal file (the relative / absolute difference is ignored)
        CQ_API bool Same(const std::string& a, const std::string& b);
    }

    namespace Signals
    {
        CQ_API bool Connect(Scene& scene, uint32_t source, const std::string& signal, uint32_t target, const std::string& method, bool oneShot = false);
        CQ_API bool Disconnect(Scene& scene, uint32_t source, const std::string& signal, uint32_t target, const std::string& method);
        CQ_API bool IsConnected(Scene& scene, uint32_t source, const std::string& signal, uint32_t target, const std::string& method);
        // Call all connected methods; the number of receivers called
        CQ_API int Emit(Scene& scene, uint32_t source, const std::string& signal, const CQS::Value* args, int argc);
        CQ_API int ConnectionCount(Scene& scene, uint32_t source, const std::string& signal);
        // Apply the persistent connections (component); clean up the connections of deleted
        // entities
        CQ_API void Update(Scene& scene);
        CQ_API void ForgetScene(Scene* scene);
    }

    void RegisterSignalComponents();
}
