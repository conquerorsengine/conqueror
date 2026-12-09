#pragma once

// The internal interface of Platform/OHOS: between the NAPI module (OHOSModule.cpp) and the GLFW layer (GLFWOhos.cpp).
// The rest of the engine uses OHOSPlatform.h.
#if defined(__OHOS__)

#include <string>

struct OH_NativeXComponent;

namespace Conqueror::OHOS::Detail
{
    // The XComponent was loaded (the OH_NATIVE_XCOMPONENT_OBJ exported in NAPI Init): the surface, input and frame callbacks are
    // registered. Called on the ArkTS main thread
    void AttachXComponent(OH_NativeXComponent* component);
    // Text from the software / hardware input method (UTF-8): goes to the engine as character
    // events
    void InsertText(const std::string& utf8);
    // The window is asked to close (back gesture, the window's close button): the engine runs its own shutdown
    // flow
    void RequestClose();
    // The app is ending (EntryAbility.onDestroy): the engine loop ends, the surface is not waited
    // for
    void RequestDestroy();
    // The engine thread finished (main returned)
    void EngineFinished();
}

#endif
