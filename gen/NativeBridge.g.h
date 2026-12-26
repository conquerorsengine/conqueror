// Auto-generated: engine nativebridge functions (do not edit)
#pragma once
#include <Conqueror/Script.h>

namespace cq
{
    inline Value print(Value a0 = {}) { static const int i = ResolveNative("print"); return CallNative(i, { a0 }); }
    inline Value LogInfo(Value a0 = {}) { static const int i = ResolveNative("LogInfo"); return CallNative(i, { a0 }); }
    inline Value LogWarn(Value a0 = {}) { static const int i = ResolveNative("LogWarn"); return CallNative(i, { a0 }); }
    inline Value LogError(Value a0 = {}) { static const int i = ResolveNative("LogError"); return CallNative(i, { a0 }); }
    inline Value GetPosition() { static const int i = ResolveNative("GetPosition"); return CallNative(i, {  }); }
    inline Value SetPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("SetPosition"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GetRotation() { static const int i = ResolveNative("GetRotation"); return CallNative(i, {  }); }
    inline Value SetRotation(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("SetRotation"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GetScale() { static const int i = ResolveNative("GetScale"); return CallNative(i, {  }); }
    inline Value SetScale(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("SetScale"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GetForward() { static const int i = ResolveNative("GetForward"); return CallNative(i, {  }); }
    inline Value GetRight() { static const int i = ResolveNative("GetRight"); return CallNative(i, {  }); }
    inline Value GetUp() { static const int i = ResolveNative("GetUp"); return CallNative(i, {  }); }
    inline Value GetLinearVelocity(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GetLinearVelocity"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SetLinearVelocity(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SetLinearVelocity"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GetAngularVelocity(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GetAngularVelocity"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SetAngularVelocity(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SetAngularVelocity"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ApplyForce(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ApplyForce"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ApplyImpulse(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ApplyImpulse"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ApplyTorque(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ApplyTorque"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GetLinearVelocity2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GetLinearVelocity2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SetLinearVelocity2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SetLinearVelocity2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GetAngularVelocity2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GetAngularVelocity2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SetAngularVelocity2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SetAngularVelocity2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ApplyForce2D(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ApplyForce2D"); return CallNative(i, { a0, a1 }); }
    inline Value ApplyImpulse2D(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ApplyImpulse2D"); return CallNative(i, { a0, a1 }); }
    inline Value IsKeyPressed(Value a0 = {}) { static const int i = ResolveNative("IsKeyPressed"); return CallNative(i, { a0 }); }
    inline Value IsKeyDown(Value a0 = {}) { static const int i = ResolveNative("IsKeyDown"); return CallNative(i, { a0 }); }
    inline Value IsKeyUp(Value a0 = {}) { static const int i = ResolveNative("IsKeyUp"); return CallNative(i, { a0 }); }
    inline Value IsMouseButtonPressed(Value a0 = {}) { static const int i = ResolveNative("IsMouseButtonPressed"); return CallNative(i, { a0 }); }
    inline Value IsMouseButtonDown(Value a0 = {}) { static const int i = ResolveNative("IsMouseButtonDown"); return CallNative(i, { a0 }); }
    inline Value IsMouseButtonUp(Value a0 = {}) { static const int i = ResolveNative("IsMouseButtonUp"); return CallNative(i, { a0 }); }
    inline Value GetMousePosition() { static const int i = ResolveNative("GetMousePosition"); return CallNative(i, {  }); }
    inline Value GetMouseX() { static const int i = ResolveNative("GetMouseX"); return CallNative(i, {  }); }
    inline Value GetMouseY() { static const int i = ResolveNative("GetMouseY"); return CallNative(i, {  }); }
    inline Value GetMouseDelta() { static const int i = ResolveNative("GetMouseDelta"); return CallNative(i, {  }); }
    inline Value GetMouseScrollDelta() { static const int i = ResolveNative("GetMouseScrollDelta"); return CallNative(i, {  }); }
    inline Value SetCursorMode(Value a0 = {}) { static const int i = ResolveNative("SetCursorMode"); return CallNative(i, { a0 }); }
    inline Value IsGamepadConnected(Value a0 = {}) { static const int i = ResolveNative("IsGamepadConnected"); return CallNative(i, { a0 }); }
    inline Value IsGamepadButtonPressed(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("IsGamepadButtonPressed"); return CallNative(i, { a0, a1 }); }
    inline Value GetGamepadAxis(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GetGamepadAxis"); return CallNative(i, { a0, a1 }); }
    inline Value GetGamepadLeftStick(Value a0 = {}) { static const int i = ResolveNative("GetGamepadLeftStick"); return CallNative(i, { a0 }); }
    inline Value GetGamepadRightStick(Value a0 = {}) { static const int i = ResolveNative("GetGamepadRightStick"); return CallNative(i, { a0 }); }
    inline Value GetGamepadLeftTrigger(Value a0 = {}) { static const int i = ResolveNative("GetGamepadLeftTrigger"); return CallNative(i, { a0 }); }
    inline Value GetGamepadRightTrigger(Value a0 = {}) { static const int i = ResolveNative("GetGamepadRightTrigger"); return CallNative(i, { a0 }); }
    inline Value SetGamepadVibration(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("SetGamepadVibration"); return CallNative(i, { a0, a1, a2 }); }
    inline Value InputCreateContext(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("InputCreateContext"); return CallNative(i, { a0, a1 }); }
    inline Value InputSwitchContext(Value a0 = {}) { static const int i = ResolveNative("InputSwitchContext"); return CallNative(i, { a0 }); }
    inline Value InputPushContext(Value a0 = {}) { static const int i = ResolveNative("InputPushContext"); return CallNative(i, { a0 }); }
    inline Value InputPopContext() { static const int i = ResolveNative("InputPopContext"); return CallNative(i, {  }); }
    inline Value InputBindAction(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("InputBindAction"); return CallNative(i, { a0, a1, a2 }); }
    inline Value InputBindChord(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("InputBindChord"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value InputGetAction(Value a0 = {}) { static const int i = ResolveNative("InputGetAction"); return CallNative(i, { a0 }); }
    inline Value InputGetActionState(Value a0 = {}) { static const int i = ResolveNative("InputGetActionState"); return CallNative(i, { a0 }); }
    inline Value InputGetActionAxis1D(Value a0 = {}) { static const int i = ResolveNative("InputGetActionAxis1D"); return CallNative(i, { a0 }); }
    inline Value InputGetActionAxis2D(Value a0 = {}) { static const int i = ResolveNative("InputGetActionAxis2D"); return CallNative(i, { a0 }); }
    inline Value InputIsComboTriggered(Value a0 = {}) { static const int i = ResolveNative("InputIsComboTriggered"); return CallNative(i, { a0 }); }
    inline Value InputGetAnyKey() { static const int i = ResolveNative("InputGetAnyKey"); return CallNative(i, {  }); }
    inline Value AudioPlay() { static const int i = ResolveNative("AudioPlay"); return CallNative(i, {  }); }
    inline Value AudioStop() { static const int i = ResolveNative("AudioStop"); return CallNative(i, {  }); }
    inline Value AudioPause() { static const int i = ResolveNative("AudioPause"); return CallNative(i, {  }); }
    inline Value AudioSetVolume(Value a0 = {}) { static const int i = ResolveNative("AudioSetVolume"); return CallNative(i, { a0 }); }
    inline Value AudioGetVolume() { static const int i = ResolveNative("AudioGetVolume"); return CallNative(i, {  }); }
    inline Value AudioSetPitch(Value a0 = {}) { static const int i = ResolveNative("AudioSetPitch"); return CallNative(i, { a0 }); }
    inline Value AudioSetLoop(Value a0 = {}) { static const int i = ResolveNative("AudioSetLoop"); return CallNative(i, { a0 }); }
    inline Value AudioIsPlaying() { static const int i = ResolveNative("AudioIsPlaying"); return CallNative(i, {  }); }
    inline Value AudioSetMasterVolume(Value a0 = {}) { static const int i = ResolveNative("AudioSetMasterVolume"); return CallNative(i, { a0 }); }
    inline Value AudioGetMasterVolume() { static const int i = ResolveNative("AudioGetMasterVolume"); return CallNative(i, {  }); }
    inline Value GetDeltaTime() { static const int i = ResolveNative("GetDeltaTime"); return CallNative(i, {  }); }
    inline Value GetUnscaledDeltaTime() { static const int i = ResolveNative("GetUnscaledDeltaTime"); return CallNative(i, {  }); }
    inline Value GetTime() { static const int i = ResolveNative("GetTime"); return CallNative(i, {  }); }
    inline Value GetFrameCount() { static const int i = ResolveNative("GetFrameCount"); return CallNative(i, {  }); }
    inline Value GetTimeScale() { static const int i = ResolveNative("GetTimeScale"); return CallNative(i, {  }); }
    inline Value SetTimeScale(Value a0 = {}) { static const int i = ResolveNative("SetTimeScale"); return CallNative(i, { a0 }); }
    inline Value ProfilerBeginSample(Value a0 = {}) { static const int i = ResolveNative("ProfilerBeginSample"); return CallNative(i, { a0 }); }
    inline Value ProfilerEndSample() { static const int i = ResolveNative("ProfilerEndSample"); return CallNative(i, {  }); }
    inline Value ProfilerIsRecording() { static const int i = ResolveNative("ProfilerIsRecording"); return CallNative(i, {  }); }
    inline Value LoadScene(Value a0 = {}) { static const int i = ResolveNative("LoadScene"); return CallNative(i, { a0 }); }
    inline Value ReloadScene() { static const int i = ResolveNative("ReloadScene"); return CallNative(i, {  }); }
    inline Value GetSceneName() { static const int i = ResolveNative("GetSceneName"); return CallNative(i, {  }); }
    inline Value GetSceneIndex() { static const int i = ResolveNative("GetSceneIndex"); return CallNative(i, {  }); }
    inline Value GetSceneCount() { static const int i = ResolveNative("GetSceneCount"); return CallNative(i, {  }); }
    inline Value GetSceneLoadError() { static const int i = ResolveNative("GetSceneLoadError"); return CallNative(i, {  }); }
    inline Value QuitGame() { static const int i = ResolveNative("QuitGame"); return CallNative(i, {  }); }
    inline Value AnimationPlay(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimationPlay"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimationStop(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimationStop"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimationIsPlaying(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimationIsPlaying"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimationTime(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimationTime"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimelinePlay(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimelinePlay"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimelinePause(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimelinePause"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimelineStop(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimelineStop"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimelineSetTime(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimelineSetTime"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimelineGetTime(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimelineGetTime"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimelineIsPlaying(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimelineIsPlaying"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimelineGetDuration(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimelineGetDuration"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimelineBind(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimelineBind"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value FindEntityByTag(Value a0 = {}) { static const int i = ResolveNative("FindEntityByTag"); return CallNative(i, { a0 }); }
    inline Value GetEntityTag() { static const int i = ResolveNative("GetEntityTag"); return CallNative(i, {  }); }
    inline Value SetEntityTag(Value a0 = {}) { static const int i = ResolveNative("SetEntityTag"); return CallNative(i, { a0 }); }
    inline Value DestroyEntity() { static const int i = ResolveNative("DestroyEntity"); return CallNative(i, {  }); }
    inline Value CreateEntity(Value a0 = {}) { static const int i = ResolveNative("CreateEntity"); return CallNative(i, { a0 }); }
    inline Value GetEntityName() { static const int i = ResolveNative("GetEntityName"); return CallNative(i, {  }); }
    inline Value HasRigidbody() { static const int i = ResolveNative("HasRigidbody"); return CallNative(i, {  }); }
    inline Value HasAudioSource() { static const int i = ResolveNative("HasAudioSource"); return CallNative(i, {  }); }
    inline Value HasAnimator() { static const int i = ResolveNative("HasAnimator"); return CallNative(i, {  }); }
    inline Value HasCamera() { static const int i = ResolveNative("HasCamera"); return CallNative(i, {  }); }
    inline Value AnimatorPlay() { static const int i = ResolveNative("AnimatorPlay"); return CallNative(i, {  }); }
    inline Value AnimatorStop() { static const int i = ResolveNative("AnimatorStop"); return CallNative(i, {  }); }
    inline Value AnimatorSetSpeed(Value a0 = {}) { static const int i = ResolveNative("AnimatorSetSpeed"); return CallNative(i, { a0 }); }
    inline Value AnimatorGetSpeed() { static const int i = ResolveNative("AnimatorGetSpeed"); return CallNative(i, {  }); }
    inline Value AnimatorSetClip(Value a0 = {}) { static const int i = ResolveNative("AnimatorSetClip"); return CallNative(i, { a0 }); }
    inline Value HasAnimationComponent() { static const int i = ResolveNative("HasAnimationComponent"); return CallNative(i, {  }); }
    inline Value AnimSetFloat(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AnimSetFloat"); return CallNative(i, { a0, a1 }); }
    inline Value AnimSetBool(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AnimSetBool"); return CallNative(i, { a0, a1 }); }
    inline Value AnimSetInt(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AnimSetInt"); return CallNative(i, { a0, a1 }); }
    inline Value AnimSetTrigger(Value a0 = {}) { static const int i = ResolveNative("AnimSetTrigger"); return CallNative(i, { a0 }); }
    inline Value AnimGetFloat(Value a0 = {}) { static const int i = ResolveNative("AnimGetFloat"); return CallNative(i, { a0 }); }
    inline Value AnimGetBool(Value a0 = {}) { static const int i = ResolveNative("AnimGetBool"); return CallNative(i, { a0 }); }
    inline Value AnimSetSpeed(Value a0 = {}) { static const int i = ResolveNative("AnimSetSpeed"); return CallNative(i, { a0 }); }
    inline Value AnimPlay() { static const int i = ResolveNative("AnimPlay"); return CallNative(i, {  }); }
    inline Value AnimStop() { static const int i = ResolveNative("AnimStop"); return CallNative(i, {  }); }
    inline Value SetColor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("SetColor"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GetColor() { static const int i = ResolveNative("GetColor"); return CallNative(i, {  }); }
    inline Value SetVisible(Value a0 = {}) { static const int i = ResolveNative("SetVisible"); return CallNative(i, { a0 }); }
    inline Value GetCameraFOV() { static const int i = ResolveNative("GetCameraFOV"); return CallNative(i, {  }); }
    inline Value SetCameraFOV(Value a0 = {}) { static const int i = ResolveNative("SetCameraFOV"); return CallNative(i, { a0 }); }
    inline Value NavSetDestination(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("NavSetDestination"); return CallNative(i, { a0, a1, a2 }); }
    inline Value NavBake() { static const int i = ResolveNative("NavBake"); return CallNative(i, {  }); }
    inline Value NavStop() { static const int i = ResolveNative("NavStop"); return CallNative(i, {  }); }
    inline Value NavIsStopped() { static const int i = ResolveNative("NavIsStopped"); return CallNative(i, {  }); }
    inline Value NavHasPath() { static const int i = ResolveNative("NavHasPath"); return CallNative(i, {  }); }
    inline Value NavGetSpeed() { static const int i = ResolveNative("NavGetSpeed"); return CallNative(i, {  }); }
    inline Value NavSetSpeed(Value a0 = {}) { static const int i = ResolveNative("NavSetSpeed"); return CallNative(i, { a0 }); }
    inline Value NetEnableEncryption() { static const int i = ResolveNative("NetEnableEncryption"); return CallNative(i, {  }); }
    inline Value NetIsEncryptionEnabled() { static const int i = ResolveNative("NetIsEncryptionEnabled"); return CallNative(i, {  }); }
    inline Value NetOpenNATPort(Value a0 = {}) { static const int i = ResolveNative("NetOpenNATPort"); return CallNative(i, { a0 }); }
    inline Value NetCloseNATPort(Value a0 = {}) { static const int i = ResolveNative("NetCloseNATPort"); return CallNative(i, { a0 }); }
    inline Value NetGetExternalIP() { static const int i = ResolveNative("NetGetExternalIP"); return CallNative(i, {  }); }
    inline Value MathSin(Value a0 = {}) { static const int i = ResolveNative("MathSin"); return CallNative(i, { a0 }); }
    inline Value MathCos(Value a0 = {}) { static const int i = ResolveNative("MathCos"); return CallNative(i, { a0 }); }
    inline Value MathTan(Value a0 = {}) { static const int i = ResolveNative("MathTan"); return CallNative(i, { a0 }); }
    inline Value MathSqrt(Value a0 = {}) { static const int i = ResolveNative("MathSqrt"); return CallNative(i, { a0 }); }
    inline Value MathAbs(Value a0 = {}) { static const int i = ResolveNative("MathAbs"); return CallNative(i, { a0 }); }
    inline Value MathFloor(Value a0 = {}) { static const int i = ResolveNative("MathFloor"); return CallNative(i, { a0 }); }
    inline Value MathCeil(Value a0 = {}) { static const int i = ResolveNative("MathCeil"); return CallNative(i, { a0 }); }
    inline Value MathClamp(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathClamp"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathLerp(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathLerp"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathMin(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathMin"); return CallNative(i, { a0, a1 }); }
    inline Value MathMax(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathMax"); return CallNative(i, { a0, a1 }); }
    inline Value MathPow(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathPow"); return CallNative(i, { a0, a1 }); }
    inline Value MathRandom() { static const int i = ResolveNative("MathRandom"); return CallNative(i, {  }); }
    inline Value MathRGBToHSL(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathRGBToHSL"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathHSLToRGB(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathHSLToRGB"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathEvaluateEasing(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathEvaluateEasing"); return CallNative(i, { a0, a1 }); }
    inline Value MathRayCapsuleIntersect(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathRayCapsuleIntersect"); return CallNative(i, { a0, a1 }); }
    inline Value MathComputeMinimalBoundingSphere(Value a0 = {}) { static const int i = ResolveNative("MathComputeMinimalBoundingSphere"); return CallNative(i, { a0 }); }
    inline Value MathRunThreadSafetyTest() { static const int i = ResolveNative("MathRunThreadSafetyTest"); return CallNative(i, {  }); }
    inline Value MathSHEvaluateLight(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathSHEvaluateLight"); return CallNative(i, { a0, a1 }); }
    inline Value MathSpatialCrossMotion(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("MathSpatialCrossMotion"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value MathDelaunayTriangulate(Value a0 = {}) { static const int i = ResolveNative("MathDelaunayTriangulate"); return CallNative(i, { a0 }); }
    inline Value MathHashMurmur3(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathHashMurmur3"); return CallNative(i, { a0, a1 }); }
    inline Value MathCurveNURBS(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("MathCurveNURBS"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value MathSignalDCT(Value a0 = {}) { static const int i = ResolveNative("MathSignalDCT"); return CallNative(i, { a0 }); }
    inline Value MathTensorOuterProduct(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathTensorOuterProduct"); return CallNative(i, { a0, a1 }); }
    inline Value MathGraphDijkstra(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathGraphDijkstra"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathFluidSPHPoly6(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathFluidSPHPoly6"); return CallNative(i, { a0, a1 }); }
    inline Value MathDiffGeomCurvature(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathDiffGeomCurvature"); return CallNative(i, { a0, a1 }); }
    inline Value MathCellularConway(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathCellularConway"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathFourierFFT(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathFourierFFT"); return CallNative(i, { a0, a1 }); }
    inline Value MathSphericalHaversine(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("MathSphericalHaversine"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value MathGeometricAlgebraMultivectorMul(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathGeometricAlgebraMultivectorMul"); return CallNative(i, { a0, a1 }); }
    inline Value MathMarkovNextState(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathMarkovNextState"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathFuzzyTrapezoid(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("MathFuzzyTrapezoid"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value MathVoronoiLloydRelax(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("MathVoronoiLloydRelax"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value LogRegisterCategory(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("LogRegisterCategory"); return CallNative(i, { a0, a1 }); }
    inline Value LogSetLevel(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("LogSetLevel"); return CallNative(i, { a0, a1 }); }
    inline Value LogGenerateCrashDump(Value a0 = {}) { static const int i = ResolveNative("LogGenerateCrashDump"); return CallNative(i, { a0 }); }
    inline Value LogGetHistoryCount() { static const int i = ResolveNative("LogGetHistoryCount"); return CallNative(i, {  }); }
    inline Value LogJSON(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("LogJSON"); return CallNative(i, { a0, a1 }); }
    inline Value LogPushContext(Value a0 = {}) { static const int i = ResolveNative("LogPushContext"); return CallNative(i, { a0 }); }
    inline Value LogPopContext() { static const int i = ResolveNative("LogPopContext"); return CallNative(i, {  }); }
    inline Value LogSendWebhookAlert(Value a0 = {}) { static const int i = ResolveNative("LogSendWebhookAlert"); return CallNative(i, { a0 }); }
    inline Value LogEnableNetworkBroadcaster(Value a0 = {}) { static const int i = ResolveNative("LogEnableNetworkBroadcaster"); return CallNative(i, { a0 }); }
    inline Value LogMetricIncrement(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("LogMetricIncrement"); return CallNative(i, { a0, a1 }); }
    inline Value LogMetricSetGauge(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("LogMetricSetGauge"); return CallNative(i, { a0, a1 }); }
    inline Value LogMetricRecordTime(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("LogMetricRecordTime"); return CallNative(i, { a0, a1 }); }
    inline Value LogDumpMetricsToLog() { static const int i = ResolveNative("LogDumpMetricsToLog"); return CallNative(i, {  }); }
    inline Value LogSetCategoryEnabled(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("LogSetCategoryEnabled"); return CallNative(i, { a0, a1 }); }
    inline Value LogIsCategoryEnabled(Value a0 = {}) { static const int i = ResolveNative("LogIsCategoryEnabled"); return CallNative(i, { a0 }); }
    inline Value LogSetGlobalLevel(Value a0 = {}) { static const int i = ResolveNative("LogSetGlobalLevel"); return CallNative(i, { a0 }); }
    inline Value LogGetGlobalLevel() { static const int i = ResolveNative("LogGetGlobalLevel"); return CallNative(i, {  }); }
    inline Value LogExportHistoryToHtml(Value a0 = {}) { static const int i = ResolveNative("LogExportHistoryToHtml"); return CallNative(i, { a0 }); }
    inline Value LogExportHistoryToJson(Value a0 = {}) { static const int i = ResolveNative("LogExportHistoryToJson"); return CallNative(i, { a0 }); }
    inline Value LogExportProfilerSession(Value a0 = {}) { static const int i = ResolveNative("LogExportProfilerSession"); return CallNative(i, { a0 }); }
    inline Value LogClearLogHistory() { static const int i = ResolveNative("LogClearLogHistory"); return CallNative(i, {  }); }
    inline Value LogFlushAll() { static const int i = ResolveNative("LogFlushAll"); return CallNative(i, {  }); }
    inline Value LogDisableNetworkBroadcaster() { static const int i = ResolveNative("LogDisableNetworkBroadcaster"); return CallNative(i, {  }); }
    inline Value LogGetCurrentContext() { static const int i = ResolveNative("LogGetCurrentContext"); return CallNative(i, {  }); }
    inline Value DebugDrawLine(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DebugDrawLine"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DebugDrawBox(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DebugDrawBox"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DebugDrawSolidBox(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DebugDrawSolidBox"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DebugDrawSphere(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DebugDrawSphere"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DebugDrawSolidSphere(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DebugDrawSolidSphere"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DebugDrawText3D(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DebugDrawText3D"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DebugDrawRay(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DebugDrawRay"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DebugDrawCapsule(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DebugDrawCapsule"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DebugDrawGrid(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DebugDrawGrid"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DebugDrawCoordinateAxes(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("DebugDrawCoordinateAxes"); return CallNative(i, { a0, a1 }); }
    inline Value DebugDrawVelocity(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DebugDrawVelocity"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DebugDrawClear() { static const int i = ResolveNative("DebugDrawClear"); return CallNative(i, {  }); }
    inline Value DebugDrawClearTimed() { static const int i = ResolveNative("DebugDrawClearTimed"); return CallNative(i, {  }); }
    inline Value DebugDrawSetEnabled(Value a0 = {}) { static const int i = ResolveNative("DebugDrawSetEnabled"); return CallNative(i, { a0 }); }
    inline Value DebugDrawSetLineWidth(Value a0 = {}) { static const int i = ResolveNative("DebugDrawSetLineWidth"); return CallNative(i, { a0 }); }
    inline Value DebugDrawLineC(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("DebugDrawLineC"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value DebugDrawSolidBoxC(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("DebugDrawSolidBoxC"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value DebugDrawSolidSphereC(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("DebugDrawSolidSphereC"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value DebugDrawTriangleC(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("DebugDrawTriangleC"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value DebugDrawSolidTriangleC(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("DebugDrawSolidTriangleC"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value DebugDrawPointC(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("DebugDrawPointC"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value IsViewportHovered() { static const int i = ResolveNative("IsViewportHovered"); return CallNative(i, {  }); }
    inline Value ViewportScreenToWorld(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ViewportScreenToWorld"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GetViewportBoundsMin() { static const int i = ResolveNative("GetViewportBoundsMin"); return CallNative(i, {  }); }
    inline Value GetViewportBoundsMax() { static const int i = ResolveNative("GetViewportBoundsMax"); return CallNative(i, {  }); }
    inline Value GetViewportSize() { static const int i = ResolveNative("GetViewportSize"); return CallNative(i, {  }); }
    inline Value Vec3Length(Value a0 = {}) { static const int i = ResolveNative("Vec3Length"); return CallNative(i, { a0 }); }
    inline Value Vec3Normalize(Value a0 = {}) { static const int i = ResolveNative("Vec3Normalize"); return CallNative(i, { a0 }); }
    inline Value Vec3Dot(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec3Dot"); return CallNative(i, { a0, a1 }); }
    inline Value Vec3Cross(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec3Cross"); return CallNative(i, { a0, a1 }); }
    inline Value Vec3Distance(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec3Distance"); return CallNative(i, { a0, a1 }); }
    inline Value MakeVec3(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MakeVec3"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MakeVec2(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MakeVec2"); return CallNative(i, { a0, a1 }); }
    inline Value StringLength(Value a0 = {}) { static const int i = ResolveNative("StringLength"); return CallNative(i, { a0 }); }
    inline Value StringSubstring(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("StringSubstring"); return CallNative(i, { a0, a1, a2 }); }
    inline Value StringToUpper(Value a0 = {}) { static const int i = ResolveNative("StringToUpper"); return CallNative(i, { a0 }); }
    inline Value StringToLower(Value a0 = {}) { static const int i = ResolveNative("StringToLower"); return CallNative(i, { a0 }); }
    inline Value StringIndexOf(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringIndexOf"); return CallNative(i, { a0, a1 }); }
    inline Value StringReplace(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("StringReplace"); return CallNative(i, { a0, a1, a2 }); }
    inline Value StringSplit(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringSplit"); return CallNative(i, { a0, a1 }); }
    inline Value StringTrim(Value a0 = {}) { static const int i = ResolveNative("StringTrim"); return CallNative(i, { a0 }); }
    inline Value StringStartsWith(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringStartsWith"); return CallNative(i, { a0, a1 }); }
    inline Value StringEndsWith(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringEndsWith"); return CallNative(i, { a0, a1 }); }
    inline Value StringContains(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringContains"); return CallNative(i, { a0, a1 }); }
    inline Value StringPadLeft(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("StringPadLeft"); return CallNative(i, { a0, a1, a2 }); }
    inline Value StringPadRight(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("StringPadRight"); return CallNative(i, { a0, a1, a2 }); }
    inline Value StringIsAlpha(Value a0 = {}) { static const int i = ResolveNative("StringIsAlpha"); return CallNative(i, { a0 }); }
    inline Value StringIsDigit(Value a0 = {}) { static const int i = ResolveNative("StringIsDigit"); return CallNative(i, { a0 }); }
    inline Value StringIsAlnum(Value a0 = {}) { static const int i = ResolveNative("StringIsAlnum"); return CallNative(i, { a0 }); }
    inline Value StringReverse(Value a0 = {}) { static const int i = ResolveNative("StringReverse"); return CallNative(i, { a0 }); }
    inline Value ListAdd(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListAdd"); return CallNative(i, { a0, a1 }); }
    inline Value ListRemoveAt(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListRemoveAt"); return CallNative(i, { a0, a1 }); }
    inline Value ListInsert(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ListInsert"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ListClear(Value a0 = {}) { static const int i = ResolveNative("ListClear"); return CallNative(i, { a0 }); }
    inline Value ListSize(Value a0 = {}) { static const int i = ResolveNative("ListSize"); return CallNative(i, { a0 }); }
    inline Value ListContains(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListContains"); return CallNative(i, { a0, a1 }); }
    inline Value ListIndexOf(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListIndexOf"); return CallNative(i, { a0, a1 }); }
    inline Value ListJoin(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListJoin"); return CallNative(i, { a0, a1 }); }
    inline Value ListReverse(Value a0 = {}) { static const int i = ResolveNative("ListReverse"); return CallNative(i, { a0 }); }
    inline Value ListShuffle(Value a0 = {}) { static const int i = ResolveNative("ListShuffle"); return CallNative(i, { a0 }); }
    inline Value ListSwap(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ListSwap"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ListCount(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListCount"); return CallNative(i, { a0, a1 }); }
    inline Value ListMin(Value a0 = {}) { static const int i = ResolveNative("ListMin"); return CallNative(i, { a0 }); }
    inline Value ListMax(Value a0 = {}) { static const int i = ResolveNative("ListMax"); return CallNative(i, { a0 }); }
    inline Value ListSum(Value a0 = {}) { static const int i = ResolveNative("ListSum"); return CallNative(i, { a0 }); }
    inline Value ListAverage(Value a0 = {}) { static const int i = ResolveNative("ListAverage"); return CallNative(i, { a0 }); }
    inline Value MapSet(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MapSet"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MapGet(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MapGet"); return CallNative(i, { a0, a1 }); }
    inline Value MapHasKey(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MapHasKey"); return CallNative(i, { a0, a1 }); }
    inline Value MapRemove(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MapRemove"); return CallNative(i, { a0, a1 }); }
    inline Value MapKeys(Value a0 = {}) { static const int i = ResolveNative("MapKeys"); return CallNative(i, { a0 }); }
    inline Value MapValues(Value a0 = {}) { static const int i = ResolveNative("MapValues"); return CallNative(i, { a0 }); }
    inline Value MapSize(Value a0 = {}) { static const int i = ResolveNative("MapSize"); return CallNative(i, { a0 }); }
    inline Value MapClear(Value a0 = {}) { static const int i = ResolveNative("MapClear"); return CallNative(i, { a0 }); }
    inline Value MathRandomInt(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathRandomInt"); return CallNative(i, { a0, a1 }); }
    inline Value MathRandomRange(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathRandomRange"); return CallNative(i, { a0, a1 }); }
    inline Value MathSign(Value a0 = {}) { static const int i = ResolveNative("MathSign"); return CallNative(i, { a0 }); }
    inline Value MathRound(Value a0 = {}) { static const int i = ResolveNative("MathRound"); return CallNative(i, { a0 }); }
    inline Value MathTrunc(Value a0 = {}) { static const int i = ResolveNative("MathTrunc"); return CallNative(i, { a0 }); }
    inline Value MathLog(Value a0 = {}) { static const int i = ResolveNative("MathLog"); return CallNative(i, { a0 }); }
    inline Value MathLog10(Value a0 = {}) { static const int i = ResolveNative("MathLog10"); return CallNative(i, { a0 }); }
    inline Value MathExp(Value a0 = {}) { static const int i = ResolveNative("MathExp"); return CallNative(i, { a0 }); }
    inline Value MathAsin(Value a0 = {}) { static const int i = ResolveNative("MathAsin"); return CallNative(i, { a0 }); }
    inline Value MathAcos(Value a0 = {}) { static const int i = ResolveNative("MathAcos"); return CallNative(i, { a0 }); }
    inline Value MathAtan(Value a0 = {}) { static const int i = ResolveNative("MathAtan"); return CallNative(i, { a0 }); }
    inline Value MathAtan2(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathAtan2"); return CallNative(i, { a0, a1 }); }
    inline Value MathSinh(Value a0 = {}) { static const int i = ResolveNative("MathSinh"); return CallNative(i, { a0 }); }
    inline Value MathCosh(Value a0 = {}) { static const int i = ResolveNative("MathCosh"); return CallNative(i, { a0 }); }
    inline Value MathTanh(Value a0 = {}) { static const int i = ResolveNative("MathTanh"); return CallNative(i, { a0 }); }
    inline Value Base64Encode(Value a0 = {}) { static const int i = ResolveNative("Base64Encode"); return CallNative(i, { a0 }); }
    inline Value Base64Decode(Value a0 = {}) { static const int i = ResolveNative("Base64Decode"); return CallNative(i, { a0 }); }
    inline Value HashMD5Fallback(Value a0 = {}) { static const int i = ResolveNative("HashMD5Fallback"); return CallNative(i, { a0 }); }
    inline Value StringCount(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringCount"); return CallNative(i, { a0, a1 }); }
    inline Value StringRepeat(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringRepeat"); return CallNative(i, { a0, a1 }); }
    inline Value StringCapitalize(Value a0 = {}) { static const int i = ResolveNative("StringCapitalize"); return CallNative(i, { a0 }); }
    inline Value StringCharAt(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringCharAt"); return CallNative(i, { a0, a1 }); }
    inline Value StringCharCodeAt(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringCharCodeAt"); return CallNative(i, { a0, a1 }); }
    inline Value StringFromCharCode(Value a0 = {}) { static const int i = ResolveNative("StringFromCharCode"); return CallNative(i, { a0 }); }
    inline Value StringTrimLeft(Value a0 = {}) { static const int i = ResolveNative("StringTrimLeft"); return CallNative(i, { a0 }); }
    inline Value StringTrimRight(Value a0 = {}) { static const int i = ResolveNative("StringTrimRight"); return CallNative(i, { a0 }); }
    inline Value StringLastIndexOf(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringLastIndexOf"); return CallNative(i, { a0, a1 }); }
    inline Value ListSort(Value a0 = {}) { static const int i = ResolveNative("ListSort"); return CallNative(i, { a0 }); }
    inline Value ListSlice(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ListSlice"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ListFlatten(Value a0 = {}) { static const int i = ResolveNative("ListFlatten"); return CallNative(i, { a0 }); }
    inline Value ListUnique(Value a0 = {}) { static const int i = ResolveNative("ListUnique"); return CallNative(i, { a0 }); }
    inline Value ListFill(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListFill"); return CallNative(i, { a0, a1 }); }
    inline Value ListRepeat(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListRepeat"); return CallNative(i, { a0, a1 }); }
    inline Value ListPop(Value a0 = {}) { static const int i = ResolveNative("ListPop"); return CallNative(i, { a0 }); }
    inline Value MapMerge(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MapMerge"); return CallNative(i, { a0, a1 }); }
    inline Value MapEntries(Value a0 = {}) { static const int i = ResolveNative("MapEntries"); return CallNative(i, { a0 }); }
    inline Value MathStandardDeviation(Value a0 = {}) { static const int i = ResolveNative("MathStandardDeviation"); return CallNative(i, { a0 }); }
    inline Value MathVariance(Value a0 = {}) { static const int i = ResolveNative("MathVariance"); return CallNative(i, { a0 }); }
    inline Value MathMedian(Value a0 = {}) { static const int i = ResolveNative("MathMedian"); return CallNative(i, { a0 }); }
    inline Value MathFactorial(Value a0 = {}) { static const int i = ResolveNative("MathFactorial"); return CallNative(i, { a0 }); }
    inline Value MathIsPrime(Value a0 = {}) { static const int i = ResolveNative("MathIsPrime"); return CallNative(i, { a0 }); }
    inline Value MathGCD(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathGCD"); return CallNative(i, { a0, a1 }); }
    inline Value MathLCM(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathLCM"); return CallNative(i, { a0, a1 }); }
    inline Value MathDegToRad(Value a0 = {}) { static const int i = ResolveNative("MathDegToRad"); return CallNative(i, { a0 }); }
    inline Value MathRadToDeg(Value a0 = {}) { static const int i = ResolveNative("MathRadToDeg"); return CallNative(i, { a0 }); }
    inline Value MathFmod(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathFmod"); return CallNative(i, { a0, a1 }); }
    inline Value MathHypot(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathHypot"); return CallNative(i, { a0, a1 }); }
    inline Value MathCbrt(Value a0 = {}) { static const int i = ResolveNative("MathCbrt"); return CallNative(i, { a0 }); }
    inline Value DateNow() { static const int i = ResolveNative("DateNow"); return CallNative(i, {  }); }
    inline Value DateGetYear(Value a0 = {}) { static const int i = ResolveNative("DateGetYear"); return CallNative(i, { a0 }); }
    inline Value DateGetMonth(Value a0 = {}) { static const int i = ResolveNative("DateGetMonth"); return CallNative(i, { a0 }); }
    inline Value DateGetDay(Value a0 = {}) { static const int i = ResolveNative("DateGetDay"); return CallNative(i, { a0 }); }
    inline Value DateGetHours(Value a0 = {}) { static const int i = ResolveNative("DateGetHours"); return CallNative(i, { a0 }); }
    inline Value DateGetMinutes(Value a0 = {}) { static const int i = ResolveNative("DateGetMinutes"); return CallNative(i, { a0 }); }
    inline Value DateGetSeconds(Value a0 = {}) { static const int i = ResolveNative("DateGetSeconds"); return CallNative(i, { a0 }); }
    inline Value DateFormat(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("DateFormat"); return CallNative(i, { a0, a1 }); }
    inline Value DateGetDayOfWeek(Value a0 = {}) { static const int i = ResolveNative("DateGetDayOfWeek"); return CallNative(i, { a0 }); }
    inline Value DateGetDayOfYear(Value a0 = {}) { static const int i = ResolveNative("DateGetDayOfYear"); return CallNative(i, { a0 }); }
    inline Value DateIsLeapYear(Value a0 = {}) { static const int i = ResolveNative("DateIsLeapYear"); return CallNative(i, { a0 }); }
    inline Value DateDiffSeconds(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("DateDiffSeconds"); return CallNative(i, { a0, a1 }); }
    inline Value PathGetExtension(Value a0 = {}) { static const int i = ResolveNative("PathGetExtension"); return CallNative(i, { a0 }); }
    inline Value PathGetFileName(Value a0 = {}) { static const int i = ResolveNative("PathGetFileName"); return CallNative(i, { a0 }); }
    inline Value PathGetFileNameWithoutExtension(Value a0 = {}) { static const int i = ResolveNative("PathGetFileNameWithoutExtension"); return CallNative(i, { a0 }); }
    inline Value PathGetDirectoryName(Value a0 = {}) { static const int i = ResolveNative("PathGetDirectoryName"); return CallNative(i, { a0 }); }
    inline Value PathCombine(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PathCombine"); return CallNative(i, { a0, a1 }); }
    inline Value PathIsAbsolute(Value a0 = {}) { static const int i = ResolveNative("PathIsAbsolute"); return CallNative(i, { a0 }); }
    inline Value ColorHexToRGB(Value a0 = {}) { static const int i = ResolveNative("ColorHexToRGB"); return CallNative(i, { a0 }); }
    inline Value ColorRGBToHex(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ColorRGBToHex"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ColorLerp(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ColorLerp"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ColorInvert(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ColorInvert"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ColorBrightness(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ColorBrightness"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GeomDistance2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomDistance2D"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GeomCircleIntersect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}) { static const int i = ResolveNative("GeomCircleIntersect"); return CallNative(i, { a0, a1, a2, a3, a4, a5 }); }
    inline Value GeomAABBIntersect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GeomAABBIntersect"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GeomPolygonArea(Value a0 = {}) { static const int i = ResolveNative("GeomPolygonArea"); return CallNative(i, { a0 }); }
    inline Value GeomPointInRect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}) { static const int i = ResolveNative("GeomPointInRect"); return CallNative(i, { a0, a1, a2, a3, a4, a5 }); }
    inline Value GeomAngleBetween(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomAngleBetween"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value RegexIsMatch(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("RegexIsMatch"); return CallNative(i, { a0, a1 }); }
    inline Value RegexReplace(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("RegexReplace"); return CallNative(i, { a0, a1, a2 }); }
    inline Value EnvGetOS() { static const int i = ResolveNative("EnvGetOS"); return CallNative(i, {  }); }
    inline Value EnvGetProcessorCount() { static const int i = ResolveNative("EnvGetProcessorCount"); return CallNative(i, {  }); }
    inline Value TypeOf(Value a0 = {}) { static const int i = ResolveNative("TypeOf"); return CallNative(i, { a0 }); }
    inline Value ToStringNative(Value a0 = {}) { static const int i = ResolveNative("ToStringNative"); return CallNative(i, { a0 }); }
    inline Value ToNumberNative(Value a0 = {}) { static const int i = ResolveNative("ToNumberNative"); return CallNative(i, { a0 }); }
    inline Value ParseInt(Value a0 = {}) { static const int i = ResolveNative("ParseInt"); return CallNative(i, { a0 }); }
    inline Value ParseFloat(Value a0 = {}) { static const int i = ResolveNative("ParseFloat"); return CallNative(i, { a0 }); }
    inline Value Vec3Add(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec3Add"); return CallNative(i, { a0, a1 }); }
    inline Value Vec3Sub(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec3Sub"); return CallNative(i, { a0, a1 }); }
    inline Value Vec3Mul(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec3Mul"); return CallNative(i, { a0, a1 }); }
    inline Value Vec3Div(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec3Div"); return CallNative(i, { a0, a1 }); }
    inline Value Vec3Lerp(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("Vec3Lerp"); return CallNative(i, { a0, a1, a2 }); }
    inline Value Vec3Reflect(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec3Reflect"); return CallNative(i, { a0, a1 }); }
    inline Value Mat4Identity() { static const int i = ResolveNative("Mat4Identity"); return CallNative(i, {  }); }
    inline Value Mat4Translate(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Mat4Translate"); return CallNative(i, { a0, a1 }); }
    inline Value Mat4Rotate(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("Mat4Rotate"); return CallNative(i, { a0, a1, a2 }); }
    inline Value Mat4Scale(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Mat4Scale"); return CallNative(i, { a0, a1 }); }
    inline Value Mat4Multiply(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Mat4Multiply"); return CallNative(i, { a0, a1 }); }
    inline Value Mat4Inverse(Value a0 = {}) { static const int i = ResolveNative("Mat4Inverse"); return CallNative(i, { a0 }); }
    inline Value Mat4Transpose(Value a0 = {}) { static const int i = ResolveNative("Mat4Transpose"); return CallNative(i, { a0 }); }
    inline Value Mat4LookAt(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("Mat4LookAt"); return CallNative(i, { a0, a1, a2 }); }
    inline Value Mat4Perspective(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("Mat4Perspective"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value Mat4Ortho(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}) { static const int i = ResolveNative("Mat4Ortho"); return CallNative(i, { a0, a1, a2, a3, a4, a5 }); }
    inline Value BitAnd(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BitAnd"); return CallNative(i, { a0, a1 }); }
    inline Value BitOr(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BitOr"); return CallNative(i, { a0, a1 }); }
    inline Value BitXor(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BitXor"); return CallNative(i, { a0, a1 }); }
    inline Value BitNot(Value a0 = {}) { static const int i = ResolveNative("BitNot"); return CallNative(i, { a0 }); }
    inline Value BitShiftLeft(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BitShiftLeft"); return CallNative(i, { a0, a1 }); }
    inline Value BitShiftRight(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BitShiftRight"); return CallNative(i, { a0, a1 }); }
    inline Value RandGaussian(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("RandGaussian"); return CallNative(i, { a0, a1 }); }
    inline Value RandUUID() { static const int i = ResolveNative("RandUUID"); return CallNative(i, {  }); }
    inline Value RandColor() { static const int i = ResolveNative("RandColor"); return CallNative(i, {  }); }
    inline Value RandInUnitSphere() { static const int i = ResolveNative("RandInUnitSphere"); return CallNative(i, {  }); }
    inline Value RandInUnitCircle() { static const int i = ResolveNative("RandInUnitCircle"); return CallNative(i, {  }); }
    inline Value FileExists(Value a0 = {}) { static const int i = ResolveNative("FileExists"); return CallNative(i, { a0 }); }
    inline Value FileReadText(Value a0 = {}) { static const int i = ResolveNative("FileReadText"); return CallNative(i, { a0 }); }
    inline Value FileWriteText(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("FileWriteText"); return CallNative(i, { a0, a1 }); }
    inline Value FileDelete(Value a0 = {}) { static const int i = ResolveNative("FileDelete"); return CallNative(i, { a0 }); }
    inline Value FileGetSize(Value a0 = {}) { static const int i = ResolveNative("FileGetSize"); return CallNative(i, { a0 }); }
    inline Value URLEncode(Value a0 = {}) { static const int i = ResolveNative("URLEncode"); return CallNative(i, { a0 }); }
    inline Value URLDecode(Value a0 = {}) { static const int i = ResolveNative("URLDecode"); return CallNative(i, { a0 }); }
    inline Value MathLog2(Value a0 = {}) { static const int i = ResolveNative("MathLog2"); return CallNative(i, { a0 }); }
    inline Value MathLog1p(Value a0 = {}) { static const int i = ResolveNative("MathLog1p"); return CallNative(i, { a0 }); }
    inline Value MathExpm1(Value a0 = {}) { static const int i = ResolveNative("MathExpm1"); return CallNative(i, { a0 }); }
    inline Value MathAsinh(Value a0 = {}) { static const int i = ResolveNative("MathAsinh"); return CallNative(i, { a0 }); }
    inline Value MathAcosh(Value a0 = {}) { static const int i = ResolveNative("MathAcosh"); return CallNative(i, { a0 }); }
    inline Value MathAtanh(Value a0 = {}) { static const int i = ResolveNative("MathAtanh"); return CallNative(i, { a0 }); }
    inline Value MathClamp01(Value a0 = {}) { static const int i = ResolveNative("MathClamp01"); return CallNative(i, { a0 }); }
    inline Value MathSmoothStep(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathSmoothStep"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathPingPong(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathPingPong"); return CallNative(i, { a0, a1 }); }
    inline Value MathRepeat(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathRepeat"); return CallNative(i, { a0, a1 }); }
    inline Value MathSumOfSquares(Value a0 = {}) { static const int i = ResolveNative("MathSumOfSquares"); return CallNative(i, { a0 }); }
    inline Value MathDegrees(Value a0 = {}) { static const int i = ResolveNative("MathDegrees"); return CallNative(i, { a0 }); }
    inline Value MathRadians(Value a0 = {}) { static const int i = ResolveNative("MathRadians"); return CallNative(i, { a0 }); }
    inline Value MathNormalizeAngle(Value a0 = {}) { static const int i = ResolveNative("MathNormalizeAngle"); return CallNative(i, { a0 }); }
    inline Value StatMode(Value a0 = {}) { static const int i = ResolveNative("StatMode"); return CallNative(i, { a0 }); }
    inline Value StatRange(Value a0 = {}) { static const int i = ResolveNative("StatRange"); return CallNative(i, { a0 }); }
    inline Value StatMean(Value a0 = {}) { static const int i = ResolveNative("StatMean"); return CallNative(i, { a0 }); }
    inline Value StatGeometricMean(Value a0 = {}) { static const int i = ResolveNative("StatGeometricMean"); return CallNative(i, { a0 }); }
    inline Value StatHarmonicMean(Value a0 = {}) { static const int i = ResolveNative("StatHarmonicMean"); return CallNative(i, { a0 }); }
    inline Value StatRootMeanSquare(Value a0 = {}) { static const int i = ResolveNative("StatRootMeanSquare"); return CallNative(i, { a0 }); }
    inline Value ColorRGBToHSV(Value a0 = {}) { static const int i = ResolveNative("ColorRGBToHSV"); return CallNative(i, { a0 }); }
    inline Value ColorHSVToRGB(Value a0 = {}) { static const int i = ResolveNative("ColorHSVToRGB"); return CallNative(i, { a0 }); }
    inline Value ColorRGBToHSL(Value a0 = {}) { static const int i = ResolveNative("ColorRGBToHSL"); return CallNative(i, { a0 }); }
    inline Value ColorHSLToRGB(Value a0 = {}) { static const int i = ResolveNative("ColorHSLToRGB"); return CallNative(i, { a0 }); }
    inline Value ColorToGrayscale(Value a0 = {}) { static const int i = ResolveNative("ColorToGrayscale"); return CallNative(i, { a0 }); }
    inline Value ColorDarken(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ColorDarken"); return CallNative(i, { a0, a1 }); }
    inline Value ColorLighten(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ColorLighten"); return CallNative(i, { a0, a1 }); }
    inline Value ColorBlendMultiply(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ColorBlendMultiply"); return CallNative(i, { a0, a1 }); }
    inline Value ColorBlendScreen(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ColorBlendScreen"); return CallNative(i, { a0, a1 }); }
    inline Value ColorBlendOverlay(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ColorBlendOverlay"); return CallNative(i, { a0, a1 }); }
    inline Value ColorDesaturate(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ColorDesaturate"); return CallNative(i, { a0, a1 }); }
    inline Value ColorSaturate(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ColorSaturate"); return CallNative(i, { a0, a1 }); }
    inline Value GeomDistance3D(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GeomDistance3D"); return CallNative(i, { a0, a1 }); }
    inline Value GeomSphereIntersect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomSphereIntersect"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GeomAABBIntersect3D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomAABBIntersect3D"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GeomPointInSphere(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("GeomPointInSphere"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GeomPointInAABB3D(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("GeomPointInAABB3D"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GeomTriangleArea3D(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("GeomTriangleArea3D"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GeomTriangleNormal(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("GeomTriangleNormal"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GeomRaySphereIntersect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomRaySphereIntersect"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GeomRayAABBIntersect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomRayAABBIntersect"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GeomDistanceSquared3D(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GeomDistanceSquared3D"); return CallNative(i, { a0, a1 }); }
    inline Value HashSHA1Fallback(Value a0 = {}) { static const int i = ResolveNative("HashSHA1Fallback"); return CallNative(i, { a0 }); }
    inline Value HashSHA256Fallback(Value a0 = {}) { static const int i = ResolveNative("HashSHA256Fallback"); return CallNative(i, { a0 }); }
    inline Value HashCRC32(Value a0 = {}) { static const int i = ResolveNative("HashCRC32"); return CallNative(i, { a0 }); }
    inline Value HexEncode(Value a0 = {}) { static const int i = ResolveNative("HexEncode"); return CallNative(i, { a0 }); }
    inline Value HexDecode(Value a0 = {}) { static const int i = ResolveNative("HexDecode"); return CallNative(i, { a0 }); }
    inline Value ROT13(Value a0 = {}) { static const int i = ResolveNative("ROT13"); return CallNative(i, { a0 }); }
    inline Value StringLeft(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringLeft"); return CallNative(i, { a0, a1 }); }
    inline Value StringRight(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringRight"); return CallNative(i, { a0, a1 }); }
    inline Value StringIsWhitespace(Value a0 = {}) { static const int i = ResolveNative("StringIsWhitespace"); return CallNative(i, { a0 }); }
    inline Value StringIsLowerCase(Value a0 = {}) { static const int i = ResolveNative("StringIsLowerCase"); return CallNative(i, { a0 }); }
    inline Value StringIsUpperCase(Value a0 = {}) { static const int i = ResolveNative("StringIsUpperCase"); return CallNative(i, { a0 }); }
    inline Value StringRemovePrefix(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringRemovePrefix"); return CallNative(i, { a0, a1 }); }
    inline Value StringRemoveSuffix(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringRemoveSuffix"); return CallNative(i, { a0, a1 }); }
    inline Value StringCountWords(Value a0 = {}) { static const int i = ResolveNative("StringCountWords"); return CallNative(i, { a0 }); }
    inline Value StringToTitleCase(Value a0 = {}) { static const int i = ResolveNative("StringToTitleCase"); return CallNative(i, { a0 }); }
    inline Value StringSwapCase(Value a0 = {}) { static const int i = ResolveNative("StringSwapCase"); return CallNative(i, { a0 }); }
    inline Value StringIsAscii(Value a0 = {}) { static const int i = ResolveNative("StringIsAscii"); return CallNative(i, { a0 }); }
    inline Value StringReverseWords(Value a0 = {}) { static const int i = ResolveNative("StringReverseWords"); return CallNative(i, { a0 }); }
    inline Value ListChunk(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListChunk"); return CallNative(i, { a0, a1 }); }
    inline Value ListDifference(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListDifference"); return CallNative(i, { a0, a1 }); }
    inline Value ListIntersection(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListIntersection"); return CallNative(i, { a0, a1 }); }
    inline Value ListUnion(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListUnion"); return CallNative(i, { a0, a1 }); }
    inline Value ListWithout(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListWithout"); return CallNative(i, { a0, a1 }); }
    inline Value ListCompact(Value a0 = {}) { static const int i = ResolveNative("ListCompact"); return CallNative(i, { a0 }); }
    inline Value ListPad(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ListPad"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ListLastIndexOf(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListLastIndexOf"); return CallNative(i, { a0, a1 }); }
    inline Value ListDrop(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListDrop"); return CallNative(i, { a0, a1 }); }
    inline Value ListTake(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListTake"); return CallNative(i, { a0, a1 }); }
    inline Value ListReverseInPlace(Value a0 = {}) { static const int i = ResolveNative("ListReverseInPlace"); return CallNative(i, { a0 }); }
    inline Value ListRotate(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListRotate"); return CallNative(i, { a0, a1 }); }
    inline Value MapHasValue(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MapHasValue"); return CallNative(i, { a0, a1 }); }
    inline Value MapInvert(Value a0 = {}) { static const int i = ResolveNative("MapInvert"); return CallNative(i, { a0 }); }
    inline Value MapClone(Value a0 = {}) { static const int i = ResolveNative("MapClone"); return CallNative(i, { a0 }); }
    inline Value MapIsEmpty(Value a0 = {}) { static const int i = ResolveNative("MapIsEmpty"); return CallNative(i, { a0 }); }
    inline Value MapDefaultGet(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MapDefaultGet"); return CallNative(i, { a0, a1, a2 }); }
    inline Value PathNormalize(Value a0 = {}) { static const int i = ResolveNative("PathNormalize"); return CallNative(i, { a0 }); }
    inline Value PathIsRelative(Value a0 = {}) { static const int i = ResolveNative("PathIsRelative"); return CallNative(i, { a0 }); }
    inline Value URLGetHost(Value a0 = {}) { static const int i = ResolveNative("URLGetHost"); return CallNative(i, { a0 }); }
    inline Value URLGetProtocol(Value a0 = {}) { static const int i = ResolveNative("URLGetProtocol"); return CallNative(i, { a0 }); }
    inline Value URLGetPath(Value a0 = {}) { static const int i = ResolveNative("URLGetPath"); return CallNative(i, { a0 }); }
    inline Value URLGetQuery(Value a0 = {}) { static const int i = ResolveNative("URLGetQuery"); return CallNative(i, { a0 }); }
    inline Value QuatCreate(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("QuatCreate"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value QuatMultiply(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("QuatMultiply"); return CallNative(i, { a0, a1 }); }
    inline Value QuatNormalize(Value a0 = {}) { static const int i = ResolveNative("QuatNormalize"); return CallNative(i, { a0 }); }
    inline Value QuatConjugate(Value a0 = {}) { static const int i = ResolveNative("QuatConjugate"); return CallNative(i, { a0 }); }
    inline Value QuatInverse(Value a0 = {}) { static const int i = ResolveNative("QuatInverse"); return CallNative(i, { a0 }); }
    inline Value QuatFromAxisAngle(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("QuatFromAxisAngle"); return CallNative(i, { a0, a1 }); }
    inline Value QuatToEuler(Value a0 = {}) { static const int i = ResolveNative("QuatToEuler"); return CallNative(i, { a0 }); }
    inline Value QuatFromEuler(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("QuatFromEuler"); return CallNative(i, { a0, a1, a2 }); }
    inline Value QuatSlerp(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("QuatSlerp"); return CallNative(i, { a0, a1, a2 }); }
    inline Value QuatDot(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("QuatDot"); return CallNative(i, { a0, a1 }); }
    inline Value QuatLength(Value a0 = {}) { static const int i = ResolveNative("QuatLength"); return CallNative(i, { a0 }); }
    inline Value QuatRotateVec3(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("QuatRotateVec3"); return CallNative(i, { a0, a1 }); }
    inline Value EaseInQuad(Value a0 = {}) { static const int i = ResolveNative("EaseInQuad"); return CallNative(i, { a0 }); }
    inline Value EaseOutQuad(Value a0 = {}) { static const int i = ResolveNative("EaseOutQuad"); return CallNative(i, { a0 }); }
    inline Value EaseInOutQuad(Value a0 = {}) { static const int i = ResolveNative("EaseInOutQuad"); return CallNative(i, { a0 }); }
    inline Value EaseInCubic(Value a0 = {}) { static const int i = ResolveNative("EaseInCubic"); return CallNative(i, { a0 }); }
    inline Value EaseOutCubic(Value a0 = {}) { static const int i = ResolveNative("EaseOutCubic"); return CallNative(i, { a0 }); }
    inline Value EaseInOutCubic(Value a0 = {}) { static const int i = ResolveNative("EaseInOutCubic"); return CallNative(i, { a0 }); }
    inline Value EaseInSine(Value a0 = {}) { static const int i = ResolveNative("EaseInSine"); return CallNative(i, { a0 }); }
    inline Value EaseOutSine(Value a0 = {}) { static const int i = ResolveNative("EaseOutSine"); return CallNative(i, { a0 }); }
    inline Value EaseInOutSine(Value a0 = {}) { static const int i = ResolveNative("EaseInOutSine"); return CallNative(i, { a0 }); }
    inline Value EaseInExpo(Value a0 = {}) { static const int i = ResolveNative("EaseInExpo"); return CallNative(i, { a0 }); }
    inline Value EaseOutExpo(Value a0 = {}) { static const int i = ResolveNative("EaseOutExpo"); return CallNative(i, { a0 }); }
    inline Value EaseInOutExpo(Value a0 = {}) { static const int i = ResolveNative("EaseInOutExpo"); return CallNative(i, { a0 }); }
    inline Value EaseInElastic(Value a0 = {}) { static const int i = ResolveNative("EaseInElastic"); return CallNative(i, { a0 }); }
    inline Value EaseOutElastic(Value a0 = {}) { static const int i = ResolveNative("EaseOutElastic"); return CallNative(i, { a0 }); }
    inline Value EaseInBounce(Value a0 = {}) { static const int i = ResolveNative("EaseInBounce"); return CallNative(i, { a0 }); }
    inline Value EaseOutBounce(Value a0 = {}) { static const int i = ResolveNative("EaseOutBounce"); return CallNative(i, { a0 }); }
    inline Value NoiseHash(Value a0 = {}) { static const int i = ResolveNative("NoiseHash"); return CallNative(i, { a0 }); }
    inline Value NoiseFade(Value a0 = {}) { static const int i = ResolveNative("NoiseFade"); return CallNative(i, { a0 }); }
    inline Value NoiseGrad1D(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("NoiseGrad1D"); return CallNative(i, { a0, a1 }); }
    inline Value NoisePerlin1D(Value a0 = {}) { static const int i = ResolveNative("NoisePerlin1D"); return CallNative(i, { a0 }); }
    inline Value NoiseValueNoise2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NoiseValueNoise2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NoiseFBM1D(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("NoiseFBM1D"); return CallNative(i, { a0, a1, a2 }); }
    inline Value IsInt(Value a0 = {}) { static const int i = ResolveNative("IsInt"); return CallNative(i, { a0 }); }
    inline Value IsFloat(Value a0 = {}) { static const int i = ResolveNative("IsFloat"); return CallNative(i, { a0 }); }
    inline Value IsString(Value a0 = {}) { static const int i = ResolveNative("IsString"); return CallNative(i, { a0 }); }
    inline Value IsBool(Value a0 = {}) { static const int i = ResolveNative("IsBool"); return CallNative(i, { a0 }); }
    inline Value IsNull(Value a0 = {}) { static const int i = ResolveNative("IsNull"); return CallNative(i, { a0 }); }
    inline Value IsList(Value a0 = {}) { static const int i = ResolveNative("IsList"); return CallNative(i, { a0 }); }
    inline Value IsMap(Value a0 = {}) { static const int i = ResolveNative("IsMap"); return CallNative(i, { a0 }); }
    inline Value IsNumber(Value a0 = {}) { static const int i = ResolveNative("IsNumber"); return CallNative(i, { a0 }); }
    inline Value ToInt(Value a0 = {}) { static const int i = ResolveNative("ToInt"); return CallNative(i, { a0 }); }
    inline Value ToFloat(Value a0 = {}) { static const int i = ResolveNative("ToFloat"); return CallNative(i, { a0 }); }
    inline Value ToString(Value a0 = {}) { static const int i = ResolveNative("ToString"); return CallNative(i, { a0 }); }
    inline Value ToBool(Value a0 = {}) { static const int i = ResolveNative("ToBool"); return CallNative(i, { a0 }); }
    inline Value CharToCode(Value a0 = {}) { static const int i = ResolveNative("CharToCode"); return CallNative(i, { a0 }); }
    inline Value CodeToChar(Value a0 = {}) { static const int i = ResolveNative("CodeToChar"); return CallNative(i, { a0 }); }
    inline Value EncodeUTF8Length(Value a0 = {}) { static const int i = ResolveNative("EncodeUTF8Length"); return CallNative(i, { a0 }); }
    inline Value StringCenter(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringCenter"); return CallNative(i, { a0, a1 }); }
    inline Value StringLJust(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringLJust"); return CallNative(i, { a0, a1 }); }
    inline Value StringRJust(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringRJust"); return CallNative(i, { a0, a1 }); }
    inline Value StringExpandTabs(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringExpandTabs"); return CallNative(i, { a0, a1 }); }
    inline Value StringZFill(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringZFill"); return CallNative(i, { a0, a1 }); }
    inline Value StringIsNumeric(Value a0 = {}) { static const int i = ResolveNative("StringIsNumeric"); return CallNative(i, { a0 }); }
    inline Value StringIsAlphaNumeric(Value a0 = {}) { static const int i = ResolveNative("StringIsAlphaNumeric"); return CallNative(i, { a0 }); }
    inline Value StringSlice(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("StringSlice"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ListZip(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListZip"); return CallNative(i, { a0, a1 }); }
    inline Value ListProduct(Value a0 = {}) { static const int i = ResolveNative("ListProduct"); return CallNative(i, { a0 }); }
    inline Value ListCountValue(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListCountValue"); return CallNative(i, { a0, a1 }); }
    inline Value MapFromLists(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MapFromLists"); return CallNative(i, { a0, a1 }); }
    inline Value MapToList(Value a0 = {}) { static const int i = ResolveNative("MapToList"); return CallNative(i, { a0 }); }
    inline Value MapFilter(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MapFilter"); return CallNative(i, { a0, a1 }); }
    inline Value MapCount(Value a0 = {}) { static const int i = ResolveNative("MapCount"); return CallNative(i, { a0 }); }
    inline Value WaveSine(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("WaveSine"); return CallNative(i, { a0, a1 }); }
    inline Value WaveSquare(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("WaveSquare"); return CallNative(i, { a0, a1 }); }
    inline Value WaveSawtooth(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("WaveSawtooth"); return CallNative(i, { a0, a1 }); }
    inline Value WaveTriangle(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("WaveTriangle"); return CallNative(i, { a0, a1 }); }
    inline Value WavePulse(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("WavePulse"); return CallNative(i, { a0, a1, a2 }); }
    inline Value PhysMathGravityForce(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("PhysMathGravityForce"); return CallNative(i, { a0, a1, a2 }); }
    inline Value PhysMathKineticEnergy(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PhysMathKineticEnergy"); return CallNative(i, { a0, a1 }); }
    inline Value PhysMathProjectileRange(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PhysMathProjectileRange"); return CallNative(i, { a0, a1 }); }
    inline Value PhysMathTerminalVelocity(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("PhysMathTerminalVelocity"); return CallNative(i, { a0, a1, a2 }); }
    inline Value PhysMathSpringForce(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PhysMathSpringForce"); return CallNative(i, { a0, a1 }); }
    inline Value PhysMathMomentum(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PhysMathMomentum"); return CallNative(i, { a0, a1 }); }
    inline Value SysUptime() { static const int i = ResolveNative("SysUptime"); return CallNative(i, {  }); }
    inline Value SysPID() { static const int i = ResolveNative("SysPID"); return CallNative(i, {  }); }
    inline Value SysThreadID() { static const int i = ResolveNative("SysThreadID"); return CallNative(i, {  }); }
    inline Value CryptoMD5(Value a0 = {}) { static const int i = ResolveNative("CryptoMD5"); return CallNative(i, { a0 }); }
    inline Value CryptoSHA1(Value a0 = {}) { static const int i = ResolveNative("CryptoSHA1"); return CallNative(i, { a0 }); }
    inline Value CryptoSHA256(Value a0 = {}) { static const int i = ResolveNative("CryptoSHA256"); return CallNative(i, { a0 }); }
    inline Value CryptoCRC32(Value a0 = {}) { static const int i = ResolveNative("CryptoCRC32"); return CallNative(i, { a0 }); }
    inline Value CryptoAdler32(Value a0 = {}) { static const int i = ResolveNative("CryptoAdler32"); return CallNative(i, { a0 }); }
    inline Value CryptoHashCombine(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("CryptoHashCombine"); return CallNative(i, { a0, a1 }); }
    inline Value TimeNow() { static const int i = ResolveNative("TimeNow"); return CallNative(i, {  }); }
    inline Value TimeFormatDate(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TimeFormatDate"); return CallNative(i, { a0, a1 }); }
    inline Value TimeIsLeapYear(Value a0 = {}) { static const int i = ResolveNative("TimeIsLeapYear"); return CallNative(i, { a0 }); }
    inline Value TimeDaysInMonth(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TimeDaysInMonth"); return CallNative(i, { a0, a1 }); }
    inline Value TimeAddDays(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TimeAddDays"); return CallNative(i, { a0, a1 }); }
    inline Value TimeDiffSeconds(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TimeDiffSeconds"); return CallNative(i, { a0, a1 }); }
    inline Value Mat4Create() { static const int i = ResolveNative("Mat4Create"); return CallNative(i, {  }); }
    inline Value Mat4Determinant(Value a0 = {}) { static const int i = ResolveNative("Mat4Determinant"); return CallNative(i, { a0 }); }
    inline Value Vec3Create(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("Vec3Create"); return CallNative(i, { a0, a1, a2 }); }
    inline Value Vec3Project(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec3Project"); return CallNative(i, { a0, a1 }); }
    inline Value Vec3Angle(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec3Angle"); return CallNative(i, { a0, a1 }); }
    inline Value Vec2Create(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec2Create"); return CallNative(i, { a0, a1 }); }
    inline Value Vec2Add(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec2Add"); return CallNative(i, { a0, a1 }); }
    inline Value Vec2Sub(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec2Sub"); return CallNative(i, { a0, a1 }); }
    inline Value Vec2Dot(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec2Dot"); return CallNative(i, { a0, a1 }); }
    inline Value Vec2Distance(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec2Distance"); return CallNative(i, { a0, a1 }); }
    inline Value Vec2Angle(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Vec2Angle"); return CallNative(i, { a0, a1 }); }
    inline Value Vec2Normalize(Value a0 = {}) { static const int i = ResolveNative("Vec2Normalize"); return CallNative(i, { a0 }); }
    inline Value GeomPointInPolygon(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GeomPointInPolygon"); return CallNative(i, { a0, a1 }); }
    inline Value GeomLineIntersect2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomLineIntersect2D"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GeomAABBIntersect2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomAABBIntersect2D"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GeomClosestPointOnLine(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("GeomClosestPointOnLine"); return CallNative(i, { a0, a1, a2 }); }
    inline Value PathGetDirectory(Value a0 = {}) { static const int i = ResolveNative("PathGetDirectory"); return CallNative(i, { a0 }); }
    inline Value PathChangeExtension(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PathChangeExtension"); return CallNative(i, { a0, a1 }); }
    inline Value FileExistsVirtual(Value a0 = {}) { static const int i = ResolveNative("FileExistsVirtual"); return CallNative(i, { a0 }); }
    inline Value FileGetSizeVirtual(Value a0 = {}) { static const int i = ResolveNative("FileGetSizeVirtual"); return CallNative(i, { a0 }); }
    inline Value RandomGaussian(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("RandomGaussian"); return CallNative(i, { a0, a1 }); }
    inline Value RandomRange(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("RandomRange"); return CallNative(i, { a0, a1 }); }
    inline Value RandomChoice(Value a0 = {}) { static const int i = ResolveNative("RandomChoice"); return CallNative(i, { a0 }); }
    inline Value RandomShuffleList(Value a0 = {}) { static const int i = ResolveNative("RandomShuffleList"); return CallNative(i, { a0 }); }
    inline Value RandomColor() { static const int i = ResolveNative("RandomColor"); return CallNative(i, {  }); }
    inline Value RandomUnitVec2() { static const int i = ResolveNative("RandomUnitVec2"); return CallNative(i, {  }); }
    inline Value RandomUnitVec3() { static const int i = ResolveNative("RandomUnitVec3"); return CallNative(i, {  }); }
    inline Value NoiseSimplex2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NoiseSimplex2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NoiseSimplex3D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NoiseSimplex3D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NoisePerlin2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NoisePerlin2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NoisePerlin3D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NoisePerlin3D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NoiseFBM2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NoiseFBM2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NoiseWorley2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NoiseWorley2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ColorBlend(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ColorBlend"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ColorGrayscale(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ColorGrayscale"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ColorLuminance(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ColorLuminance"); return CallNative(i, { a0, a1, a2 }); }
    inline Value BitCount(Value a0 = {}) { static const int i = ResolveNative("BitCount"); return CallNative(i, { a0 }); }
    inline Value BitToggle(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BitToggle"); return CallNative(i, { a0, a1 }); }
    inline Value BitCheck(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BitCheck"); return CallNative(i, { a0, a1 }); }
    inline Value PatternMatch(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PatternMatch"); return CallNative(i, { a0, a1 }); }
    inline Value PatternReplace(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("PatternReplace"); return CallNative(i, { a0, a1, a2 }); }
    inline Value PatternSearch(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PatternSearch"); return CallNative(i, { a0, a1 }); }
    inline Value PatternExtract(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PatternExtract"); return CallNative(i, { a0, a1 }); }
    inline Value StringTitle(Value a0 = {}) { static const int i = ResolveNative("StringTitle"); return CallNative(i, { a0 }); }
    inline Value MathRemap(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("MathRemap"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value MathWrap(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathWrap"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathBezierQuad(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("MathBezierQuad"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value MathBezierCubic(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("MathBezierCubic"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value MathCatmullRom(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("MathCatmullRom"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value MathHermite(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("MathHermite"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value Rot13(Value a0 = {}) { static const int i = ResolveNative("Rot13"); return CallNative(i, { a0 }); }
    inline Value SetUnion(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SetUnion"); return CallNative(i, { a0, a1 }); }
    inline Value SetIntersection(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SetIntersection"); return CallNative(i, { a0, a1 }); }
    inline Value SetDifference(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SetDifference"); return CallNative(i, { a0, a1 }); }
    inline Value SetIsSubset(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SetIsSubset"); return CallNative(i, { a0, a1 }); }
    inline Value SetIsSuperset(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SetIsSuperset"); return CallNative(i, { a0, a1 }); }
    inline Value ListPushFront(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ListPushFront"); return CallNative(i, { a0, a1 }); }
    inline Value ListPopFront(Value a0 = {}) { static const int i = ResolveNative("ListPopFront"); return CallNative(i, { a0 }); }
    inline Value ListPopBack(Value a0 = {}) { static const int i = ResolveNative("ListPopBack"); return CallNative(i, { a0 }); }
    inline Value ListInsertAt(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ListInsertAt"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ListSortAscending(Value a0 = {}) { static const int i = ResolveNative("ListSortAscending"); return CallNative(i, { a0 }); }
    inline Value ListSortDescending(Value a0 = {}) { static const int i = ResolveNative("ListSortDescending"); return CallNative(i, { a0 }); }
    inline Value StringJoin(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StringJoin"); return CallNative(i, { a0, a1 }); }
    inline Value ColorToCMYK(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ColorToCMYK"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ColorFromCMYK(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("ColorFromCMYK"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value ColorToHSL(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ColorToHSL"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ColorFromHSL(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ColorFromHSL"); return CallNative(i, { a0, a1, a2 }); }
    inline Value BinaryToDecimal(Value a0 = {}) { static const int i = ResolveNative("BinaryToDecimal"); return CallNative(i, { a0 }); }
    inline Value DecimalToBinary(Value a0 = {}) { static const int i = ResolveNative("DecimalToBinary"); return CallNative(i, { a0 }); }
    inline Value HexToDecimal(Value a0 = {}) { static const int i = ResolveNative("HexToDecimal"); return CallNative(i, { a0 }); }
    inline Value DecimalToHex(Value a0 = {}) { static const int i = ResolveNative("DecimalToHex"); return CallNative(i, { a0 }); }
    inline Value Mat3Create() { static const int i = ResolveNative("Mat3Create"); return CallNative(i, {  }); }
    inline Value Mat3Identity() { static const int i = ResolveNative("Mat3Identity"); return CallNative(i, {  }); }
    inline Value Mat3Determinant(Value a0 = {}) { static const int i = ResolveNative("Mat3Determinant"); return CallNative(i, { a0 }); }
    inline Value Mat3Transpose(Value a0 = {}) { static const int i = ResolveNative("Mat3Transpose"); return CallNative(i, { a0 }); }
    inline Value Mat3Multiply(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Mat3Multiply"); return CallNative(i, { a0, a1 }); }
    inline Value QuatIdentity() { static const int i = ResolveNative("QuatIdentity"); return CallNative(i, {  }); }
    inline Value JSONStringify(Value a0 = {}) { static const int i = ResolveNative("JSONStringify"); return CallNative(i, { a0 }); }
    inline Value JSONParse(Value a0 = {}) { static const int i = ResolveNative("JSONParse"); return CallNative(i, { a0 }); }
    inline Value RegexMatch(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("RegexMatch"); return CallNative(i, { a0, a1 }); }
    inline Value CompressRLE(Value a0 = {}) { static const int i = ResolveNative("CompressRLE"); return CallNative(i, { a0 }); }
    inline Value DecompressRLE(Value a0 = {}) { static const int i = ResolveNative("DecompressRLE"); return CallNative(i, { a0 }); }
    inline Value CompressLZ77(Value a0 = {}) { static const int i = ResolveNative("CompressLZ77"); return CallNative(i, { a0 }); }
    inline Value DecompressLZ77(Value a0 = {}) { static const int i = ResolveNative("DecompressLZ77"); return CallNative(i, { a0 }); }
    inline Value MathPrimeFactors(Value a0 = {}) { static const int i = ResolveNative("MathPrimeFactors"); return CallNative(i, { a0 }); }
    inline Value DSPConvolve1D(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("DSPConvolve1D"); return CallNative(i, { a0, a1 }); }
    inline Value NetHttpRequest(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("NetHttpRequest"); return CallNative(i, { a0, a1, a2 }); }
    inline Value NetWebSocketConnect(Value a0 = {}) { static const int i = ResolveNative("NetWebSocketConnect"); return CallNative(i, { a0 }); }
    inline Value NetWebSocketSend(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("NetWebSocketSend"); return CallNative(i, { a0, a1 }); }
    inline Value NetWebSocketReceive(Value a0 = {}) { static const int i = ResolveNative("NetWebSocketReceive"); return CallNative(i, { a0 }); }
    inline Value BufferCreate(Value a0 = {}) { static const int i = ResolveNative("BufferCreate"); return CallNative(i, { a0 }); }
    inline Value BufferWriteInt8(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("BufferWriteInt8"); return CallNative(i, { a0, a1, a2 }); }
    inline Value BufferReadInt8(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BufferReadInt8"); return CallNative(i, { a0, a1 }); }
    inline Value BufferWriteInt32(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("BufferWriteInt32"); return CallNative(i, { a0, a1, a2 }); }
    inline Value BufferReadInt32(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BufferReadInt32"); return CallNative(i, { a0, a1 }); }
    inline Value BufferWriteFloat(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("BufferWriteFloat"); return CallNative(i, { a0, a1, a2 }); }
    inline Value BufferReadFloat(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BufferReadFloat"); return CallNative(i, { a0, a1 }); }
    inline Value BufferWriteString(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("BufferWriteString"); return CallNative(i, { a0, a1, a2 }); }
    inline Value BufferReadString(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("BufferReadString"); return CallNative(i, { a0, a1, a2 }); }
    inline Value BufferToBase64(Value a0 = {}) { static const int i = ResolveNative("BufferToBase64"); return CallNative(i, { a0 }); }
    inline Value BufferFromBase64(Value a0 = {}) { static const int i = ResolveNative("BufferFromBase64"); return CallNative(i, { a0 }); }
    inline Value MLKMeansCluster(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MLKMeansCluster"); return CallNative(i, { a0, a1 }); }
    inline Value MLLinearRegression(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MLLinearRegression"); return CallNative(i, { a0, a1 }); }
    inline Value MLCalculateMean(Value a0 = {}) { static const int i = ResolveNative("MLCalculateMean"); return CallNative(i, { a0 }); }
    inline Value MLCalculateVariance(Value a0 = {}) { static const int i = ResolveNative("MLCalculateVariance"); return CallNative(i, { a0 }); }
    inline Value MLCalculateStandardDeviation(Value a0 = {}) { static const int i = ResolveNative("MLCalculateStandardDeviation"); return CallNative(i, { a0 }); }
    inline Value GeomBezierPoint2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("GeomBezierPoint2D"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value GeomCatmullRomPoint2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("GeomCatmullRomPoint2D"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value GeomPolygonCentroid(Value a0 = {}) { static const int i = ResolveNative("GeomPolygonCentroid"); return CallNative(i, { a0 }); }
    inline Value GeomBezierPoint3D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("GeomBezierPoint3D"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value GeomCatmullRomPoint3D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("GeomCatmullRomPoint3D"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value GeomClosestPointOnTriangle3D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomClosestPointOnTriangle3D"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value StateSaveGame(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StateSaveGame"); return CallNative(i, { a0, a1 }); }
    inline Value StateLoadGame(Value a0 = {}) { static const int i = ResolveNative("StateLoadGame"); return CallNative(i, { a0 }); }
    inline Value ImageCreate(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ImageCreate"); return CallNative(i, { a0, a1 }); }
    inline Value ImageSetPixel(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}) { static const int i = ResolveNative("ImageSetPixel"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6 }); }
    inline Value ImageGetPixel(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ImageGetPixel"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ImageDrawLine(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}, Value a8 = {}) { static const int i = ResolveNative("ImageDrawLine"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7, a8 }); }
    inline Value ImageDrawCircle(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ImageDrawCircle"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ImageBoxBlur(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ImageBoxBlur"); return CallNative(i, { a0, a1 }); }
    inline Value GeomConvexHull2D(Value a0 = {}) { static const int i = ResolveNative("GeomConvexHull2D"); return CallNative(i, { a0 }); }
    inline Value GeomEarClipTriangulate(Value a0 = {}) { static const int i = ResolveNative("GeomEarClipTriangulate"); return CallNative(i, { a0 }); }
    inline Value GeomLineIntersection2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomLineIntersection2D"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value MathEvalExpression(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MathEvalExpression"); return CallNative(i, { a0, a1 }); }
    inline Value PhysMathExplicitEuler(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("PhysMathExplicitEuler"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value PhysMathSemiImplicitEuler(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("PhysMathSemiImplicitEuler"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value PhysMathVelocityVerlet(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("PhysMathVelocityVerlet"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value PhysMathRK4(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("PhysMathRK4"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value PhysMathComputeDragForce(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("PhysMathComputeDragForce"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value PhysMathComputeMagnusForce(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("PhysMathComputeMagnusForce"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value PhysMathComputeBuoyancyForce(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("PhysMathComputeBuoyancyForce"); return CallNative(i, { a0, a1, a2 }); }
    inline Value PhysMathResolveElasticCollision(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}) { static const int i = ResolveNative("PhysMathResolveElasticCollision"); return CallNative(i, { a0, a1, a2, a3, a4, a5 }); }
    inline Value PhysMathSolveDistanceConstraint(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("PhysMathSolveDistanceConstraint"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value TransformGetLocalMatrix(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("TransformGetLocalMatrix"); return CallNative(i, { a0, a1, a2 }); }
    inline Value TransformHierarchyCalcGlobal(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TransformHierarchyCalcGlobal"); return CallNative(i, { a0, a1 }); }
    inline Value TransformPoint(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TransformPoint"); return CallNative(i, { a0, a1 }); }
    inline Value GeomRayCircleIntersect2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GeomRayCircleIntersect2D"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GeomTriangleTriangleIntersect3D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}) { static const int i = ResolveNative("GeomTriangleTriangleIntersect3D"); return CallNative(i, { a0, a1, a2, a3, a4, a5 }); }
    inline Value BSplineInterpolate(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("BSplineInterpolate"); return CallNative(i, { a0, a1, a2 }); }
    inline Value HermiteTangent(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("HermiteTangent"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value CryptoRC4(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("CryptoRC4"); return CallNative(i, { a0, a1 }); }
    inline Value CryptoBase32Encode(Value a0 = {}) { static const int i = ResolveNative("CryptoBase32Encode"); return CallNative(i, { a0 }); }
    inline Value CryptoBase32Decode(Value a0 = {}) { static const int i = ResolveNative("CryptoBase32Decode"); return CallNative(i, { a0 }); }
    inline Value ComplexAdd(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ComplexAdd"); return CallNative(i, { a0, a1 }); }
    inline Value ComplexExp(Value a0 = {}) { static const int i = ResolveNative("ComplexExp"); return CallNative(i, { a0 }); }
    inline Value DualQuatFromTR(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("DualQuatFromTR"); return CallNative(i, { a0, a1 }); }
    inline Value SamplePoissonDisk2D(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SamplePoissonDisk2D"); return CallNative(i, { a0, a1 }); }
    inline Value RGBtoOKLAB(Value a0 = {}) { static const int i = ResolveNative("RGBtoOKLAB"); return CallNative(i, { a0 }); }
    inline Value LinearAlgebraDeterminant(Value a0 = {}) { static const int i = ResolveNative("LinearAlgebraDeterminant"); return CallNative(i, { a0 }); }
    inline Value CompGeomPolygonArea3D(Value a0 = {}) { static const int i = ResolveNative("CompGeomPolygonArea3D"); return CallNative(i, { a0 }); }
    inline Value SurfaceBezier(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("SurfaceBezier"); return CallNative(i, { a0, a1, a2 }); }
    inline Value SignalWindowHamming(Value a0 = {}) { static const int i = ResolveNative("SignalWindowHamming"); return CallNative(i, { a0 }); }
    inline Value MathSolveFABRIK(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathSolveFABRIK"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathTopologyEuler(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathTopologyEuler"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathGradientDescent(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("MathGradientDescent"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value MathStatNormalPDF(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathStatNormalPDF"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MathFractalMandelbrot(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MathFractalMandelbrot"); return CallNative(i, { a0, a1, a2 }); }
    inline Value Raycast2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("Raycast2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RaycastAll2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RaycastAll2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value OverlapCircle2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("OverlapCircle2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value OverlapBox2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("OverlapBox2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ApplyTorque2D(Value a0 = {}) { static const int i = ResolveNative("ApplyTorque2D"); return CallNative(i, { a0 }); }
    inline Value ApplyForceAtPosition2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("ApplyForceAtPosition2D"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GetMass2D() { static const int i = ResolveNative("GetMass2D"); return CallNative(i, {  }); }
    inline Value Teleport2D(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("Teleport2D"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SetGravity2D(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SetGravity2D"); return CallNative(i, { a0, a1 }); }
    inline Value GetGravity2D() { static const int i = ResolveNative("GetGravity2D"); return CallNative(i, {  }); }
    inline Value Raycast(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("Raycast"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RaycastAll(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RaycastAll"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SphereCast(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SphereCast"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GetFixedDeltaTime() { static const int i = ResolveNative("GetFixedDeltaTime"); return CallNative(i, {  }); }
    inline Value OverlapSphere(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("OverlapSphere"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value OverlapBox(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("OverlapBox"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AddForceAtPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}) { static const int i = ResolveNative("AddForceAtPosition"); return CallNative(i, { a0, a1, a2, a3, a4, a5 }); }
    inline Value AddExplosionForce(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AddExplosionForce"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ApplyAngularImpulse(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ApplyAngularImpulse"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GetMass() { static const int i = ResolveNative("GetMass"); return CallNative(i, {  }); }
    inline Value IsSleeping() { static const int i = ResolveNative("IsSleeping"); return CallNative(i, {  }); }
    inline Value WakeUp() { static const int i = ResolveNative("WakeUp"); return CallNative(i, {  }); }
    inline Value Teleport(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("Teleport"); return CallNative(i, { a0, a1, a2 }); }
    inline Value SetGravity(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("SetGravity"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GetGravity() { static const int i = ResolveNative("GetGravity"); return CallNative(i, {  }); }
    inline Value GetPhysicsBackend() { static const int i = ResolveNative("GetPhysicsBackend"); return CallNative(i, {  }); }
    inline Value CharacterMove(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("CharacterMove"); return CallNative(i, { a0, a1, a2 }); }
    inline Value CharacterSimpleMove(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("CharacterSimpleMove"); return CallNative(i, { a0, a1, a2 }); }
    inline Value CharacterIsGrounded() { static const int i = ResolveNative("CharacterIsGrounded"); return CallNative(i, {  }); }
    inline Value CharacterGetVelocity() { static const int i = ResolveNative("CharacterGetVelocity"); return CallNative(i, {  }); }
    inline Value CharacterGetFlags() { static const int i = ResolveNative("CharacterGetFlags"); return CallNative(i, {  }); }
    inline Value CharacterGetGroundNormal() { static const int i = ResolveNative("CharacterGetGroundNormal"); return CallNative(i, {  }); }
    inline Value CharacterGetGroundEntity() { static const int i = ResolveNative("CharacterGetGroundEntity"); return CallNative(i, {  }); }
    inline Value GetContactOther() { static const int i = ResolveNative("GetContactOther"); return CallNative(i, {  }); }
    inline Value GetContactPoint() { static const int i = ResolveNative("GetContactPoint"); return CallNative(i, {  }); }
    inline Value GetContactNormal() { static const int i = ResolveNative("GetContactNormal"); return CallNative(i, {  }); }
    inline Value GetContactImpulse() { static const int i = ResolveNative("GetContactImpulse"); return CallNative(i, {  }); }
    inline Value GetContactRelativeVelocity() { static const int i = ResolveNative("GetContactRelativeVelocity"); return CallNative(i, {  }); }
    inline Value JointSetMotor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("JointSetMotor"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value JointGetAngle() { static const int i = ResolveNative("JointGetAngle"); return CallNative(i, {  }); }
    inline Value JointIsBroken() { static const int i = ResolveNative("JointIsBroken"); return CallNative(i, {  }); }
    inline Value HasComponent(Value a0 = {}) { static const int i = ResolveNative("HasComponent"); return CallNative(i, { a0 }); }
    inline Value AddComponent(Value a0 = {}) { static const int i = ResolveNative("AddComponent"); return CallNative(i, { a0 }); }
    inline Value RemoveComponent(Value a0 = {}) { static const int i = ResolveNative("RemoveComponent"); return CallNative(i, { a0 }); }
    inline Value GetComponentField(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GetComponentField"); return CallNative(i, { a0, a1 }); }
    inline Value SetComponentField(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("SetComponentField"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GetEntityId() { static const int i = ResolveNative("GetEntityId"); return CallNative(i, {  }); }
    inline Value FindEntity(Value a0 = {}) { static const int i = ResolveNative("FindEntity"); return CallNative(i, { a0 }); }
    inline Value FindEntitiesWithTag(Value a0 = {}) { static const int i = ResolveNative("FindEntitiesWithTag"); return CallNative(i, { a0 }); }
    inline Value EntityIsValid(Value a0 = {}) { static const int i = ResolveNative("EntityIsValid"); return CallNative(i, { a0 }); }
    inline Value EntityGetName(Value a0 = {}) { static const int i = ResolveNative("EntityGetName"); return CallNative(i, { a0 }); }
    inline Value EntityGetWorldPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetWorldPosition"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityGetForward(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetForward"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityGetRight(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetRight"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityGetUp(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetUp"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityAddImpulse(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityAddImpulse"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntitySetWorldPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("EntitySetWorldPosition"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value EntityGetTag(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetTag"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntitySetTag(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EntitySetTag"); return CallNative(i, { a0, a1 }); }
    inline Value EntityGetBounds(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetBounds"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityGetUUID(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetUUID"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value FindEntityByUUID(Value a0 = {}) { static const int i = ResolveNative("FindEntityByUUID"); return CallNative(i, { a0 }); }
    inline Value EntityGetComponentNames(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetComponentNames"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntitySetSortingOrder(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntitySetSortingOrder"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityGetSortingOrder(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetSortingOrder"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntitySetName(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EntitySetName"); return CallNative(i, { a0, a1 }); }
    inline Value EntityGetPosition(Value a0 = {}) { static const int i = ResolveNative("EntityGetPosition"); return CallNative(i, { a0 }); }
    inline Value EntitySetPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("EntitySetPosition"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value EntityGetRotation(Value a0 = {}) { static const int i = ResolveNative("EntityGetRotation"); return CallNative(i, { a0 }); }
    inline Value EntitySetRotation(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("EntitySetRotation"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value EntityGetScale(Value a0 = {}) { static const int i = ResolveNative("EntityGetScale"); return CallNative(i, { a0 }); }
    inline Value EntitySetScale(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("EntitySetScale"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value EntitySetActive(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EntitySetActive"); return CallNative(i, { a0, a1 }); }
    inline Value EntityDestroy(Value a0 = {}) { static const int i = ResolveNative("EntityDestroy"); return CallNative(i, { a0 }); }
    inline Value ScreenPointToRay(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ScreenPointToRay"); return CallNative(i, { a0, a1 }); }
    inline Value SceneRaycast(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SceneRaycast"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityRaycast(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityRaycast"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value WorldToScreenPoint(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("WorldToScreenPoint"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ScreenToGroundPoint(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ScreenToGroundPoint"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RaycastFromScreen(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RaycastFromScreen"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SplineEvaluate(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SplineEvaluate"); return CallNative(i, { a0, a1 }); }
    inline Value SplineTangent(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SplineTangent"); return CallNative(i, { a0, a1 }); }
    inline Value SplineLength(Value a0 = {}) { static const int i = ResolveNative("SplineLength"); return CallNative(i, { a0 }); }
    inline Value SplineNearestT(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SplineNearestT"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SplineAnimatePlay(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SplineAnimatePlay"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SplineAnimatePause(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SplineAnimatePause"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SplineAnimateRestart(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SplineAnimateRestart"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ImpulseGenerate(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ImpulseGenerate"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ImpulseAt(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ImpulseAt"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CameraBrainLiveCamera(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CameraBrainLiveCamera"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntitySetParent(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntitySetParent"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityGetParent(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetParent"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityGetChildren(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetChildren"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityFindChild(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EntityFindChild"); return CallNative(i, { a0, a1 }); }
    inline Value EntityHasComponent(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EntityHasComponent"); return CallNative(i, { a0, a1 }); }
    inline Value EntityAddComponent(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EntityAddComponent"); return CallNative(i, { a0, a1 }); }
    inline Value EntityGetComponentField(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("EntityGetComponentField"); return CallNative(i, { a0, a1, a2 }); }
    inline Value EntitySetComponentField(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("EntitySetComponentField"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value Instantiate(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("Instantiate"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PrefabExists(Value a0 = {}) { static const int i = ResolveNative("PrefabExists"); return CallNative(i, { a0 }); }
    inline Value GetPrefabPath(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GetPrefabPath"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TilemapSetTile(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TilemapSetTile"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TilemapGetTile(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("TilemapGetTile"); return CallNative(i, { a0, a1, a2 }); }
    inline Value TilemapClearTile(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("TilemapClearTile"); return CallNative(i, { a0, a1, a2 }); }
    inline Value TilemapClear(Value a0 = {}) { static const int i = ResolveNative("TilemapClear"); return CallNative(i, { a0 }); }
    inline Value TilemapFill(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}) { static const int i = ResolveNative("TilemapFill"); return CallNative(i, { a0, a1, a2, a3, a4, a5 }); }
    inline Value TilemapTileCount(Value a0 = {}) { static const int i = ResolveNative("TilemapTileCount"); return CallNative(i, { a0 }); }
    inline Value TilemapSetCellColor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}) { static const int i = ResolveNative("TilemapSetCellColor"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6 }); }
    inline Value TilemapGetTileHeight(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("TilemapGetTileHeight"); return CallNative(i, { a0, a1, a2 }); }
    inline Value TilemapSetCellElevation(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("TilemapSetCellElevation"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value TilemapFindTileType(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TilemapFindTileType"); return CallNative(i, { a0, a1 }); }
    inline Value TilemapAddTileType(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TilemapAddTileType"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TilemapSetTileType(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("TilemapSetTileType"); return CallNative(i, { a0, a1, a2 }); }
    inline Value TilemapGetTileName(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TilemapGetTileName"); return CallNative(i, { a0, a1 }); }
    inline Value GridCellToWorld(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GridCellToWorld"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GridWorldToCell(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("GridWorldToCell"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value GridScreenToCell(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("GridScreenToCell"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GridNeighbors(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GridNeighbors"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GridDistance(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("GridDistance"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value GridFindPath(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("GridFindPath"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value NetStartHost(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetStartHost"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetStartServer(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetStartServer"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetStartClient(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetStartClient"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetShutdown() { static const int i = ResolveNative("NetShutdown"); return CallNative(i, {  }); }
    inline Value NetIsServer() { static const int i = ResolveNative("NetIsServer"); return CallNative(i, {  }); }
    inline Value NetIsClient() { static const int i = ResolveNative("NetIsClient"); return CallNative(i, {  }); }
    inline Value NetIsHost() { static const int i = ResolveNative("NetIsHost"); return CallNative(i, {  }); }
    inline Value NetIsOnline() { static const int i = ResolveNative("NetIsOnline"); return CallNative(i, {  }); }
    inline Value NetIsConnected() { static const int i = ResolveNative("NetIsConnected"); return CallNative(i, {  }); }
    inline Value NetLocalClientId() { static const int i = ResolveNative("NetLocalClientId"); return CallNative(i, {  }); }
    inline Value NetClientCount() { static const int i = ResolveNative("NetClientCount"); return CallNative(i, {  }); }
    inline Value NetGetClients() { static const int i = ResolveNative("NetGetClients"); return CallNative(i, {  }); }
    inline Value NetGetStatus() { static const int i = ResolveNative("NetGetStatus"); return CallNative(i, {  }); }
    inline Value NetGetLastError() { static const int i = ResolveNative("NetGetLastError"); return CallNative(i, {  }); }
    inline Value NetGetStats() { static const int i = ResolveNative("NetGetStats"); return CallNative(i, {  }); }
    inline Value NetGetPing() { static const int i = ResolveNative("NetGetPing"); return CallNative(i, {  }); }
    inline Value NetSpawn(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetSpawn"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetDespawn(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetDespawn"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetIsOwner(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetIsOwner"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetGetOwner(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetGetOwner"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetChangeOwner(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("NetChangeOwner"); return CallNative(i, { a0, a1 }); }
    inline Value NetGetNetworkId(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetGetNetworkId"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetFindEntity(Value a0 = {}) { static const int i = ResolveNative("NetFindEntity"); return CallNative(i, { a0 }); }
    inline Value NetRpcServer(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetRpcServer"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetRpcClients(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetRpcClients"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetRpcOwner(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetRpcOwner"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetRpcAll(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetRpcAll"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetEntityRpc(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetEntityRpc"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetSetVar(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("NetSetVar"); return CallNative(i, { a0, a1 }); }
    inline Value NetGetVar(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetGetVar"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetSetEntityVar(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("NetSetEntityVar"); return CallNative(i, { a0, a1, a2 }); }
    inline Value NetGetEntityVar(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetGetEntityVar"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetSend(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetSend"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetConnect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetConnect"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetDisconnect() { static const int i = ResolveNative("NetDisconnect"); return CallNative(i, {  }); }
    inline Value NetBroadcast(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetBroadcast"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NetGetPeerCount() { static const int i = ResolveNative("NetGetPeerCount"); return CallNative(i, {  }); }
    inline Value NetCallRPC(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NetCallRPC"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SteamIsAvailable() { static const int i = ResolveNative("SteamIsAvailable"); return CallNative(i, {  }); }
    inline Value SteamGetLastError() { static const int i = ResolveNative("SteamGetLastError"); return CallNative(i, {  }); }
    inline Value SteamGetPersonaName() { static const int i = ResolveNative("SteamGetPersonaName"); return CallNative(i, {  }); }
    inline Value SteamGetSteamId() { static const int i = ResolveNative("SteamGetSteamId"); return CallNative(i, {  }); }
    inline Value SteamCreateLobby(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SteamCreateLobby"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SteamJoinLobby(Value a0 = {}) { static const int i = ResolveNative("SteamJoinLobby"); return CallNative(i, { a0 }); }
    inline Value SteamLeaveLobby() { static const int i = ResolveNative("SteamLeaveLobby"); return CallNative(i, {  }); }
    inline Value SteamRequestLobbyList() { static const int i = ResolveNative("SteamRequestLobbyList"); return CallNative(i, {  }); }
    inline Value SteamGetLobbyOwner(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SteamGetLobbyOwner"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SteamSetLobbyData(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SteamSetLobbyData"); return CallNative(i, { a0, a1 }); }
    inline Value SteamGetLobbyData(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SteamGetLobbyData"); return CallNative(i, { a0, a1 }); }
    inline Value UISetText(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetText"); return CallNative(i, { a0, a1 }); }
    inline Value UIGetText(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UIGetText"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetColor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UISetColor"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetTextColor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UISetTextColor"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetFontSize(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetFontSize"); return CallNative(i, { a0, a1 }); }
    inline Value UISetVisible(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetVisible"); return CallNative(i, { a0, a1 }); }
    inline Value UIIsVisible(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UIIsVisible"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetFill(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetFill"); return CallNative(i, { a0, a1 }); }
    inline Value UIGetFill(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UIGetFill"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetImage(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetImage"); return CallNative(i, { a0, a1 }); }
    inline Value UISetUVRect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("UISetUVRect"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value UISetAlpha(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetAlpha"); return CallNative(i, { a0, a1 }); }
    inline Value UIGetAlpha(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UIGetAlpha"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetGroupInteractable(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetGroupInteractable"); return CallNative(i, { a0, a1 }); }
    inline Value UISetSelected(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UISetSelected"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UIGetSelected() { static const int i = ResolveNative("UIGetSelected"); return CallNative(i, {  }); }
    inline Value UISetValue(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetValue"); return CallNative(i, { a0, a1 }); }
    inline Value UIGetValue(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UIGetValue"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetDropdownOptions(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetDropdownOptions"); return CallNative(i, { a0, a1 }); }
    inline Value UISetInteractable(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetInteractable"); return CallNative(i, { a0, a1 }); }
    inline Value UIIsInteractable(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UIIsInteractable"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UIIsHovered(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UIIsHovered"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("UISetPosition"); return CallNative(i, { a0, a1, a2 }); }
    inline Value UIGetPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UIGetPosition"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetSize(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("UISetSize"); return CallNative(i, { a0, a1, a2 }); }
    inline Value UIGetSize(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UIGetSize"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetScale(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UISetScale"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UISetRotation(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UISetRotation"); return CallNative(i, { a0, a1 }); }
    inline Value UIWasClicked(Value a0 = {}) { static const int i = ResolveNative("UIWasClicked"); return CallNative(i, { a0 }); }
    inline Value UIValueChanged(Value a0 = {}) { static const int i = ResolveNative("UIValueChanged"); return CallNative(i, { a0 }); }
    inline Value UIGetEvents() { static const int i = ResolveNative("UIGetEvents"); return CallNative(i, {  }); }
    inline Value UIIsPointerOver() { static const int i = ResolveNative("UIIsPointerOver"); return CallNative(i, {  }); }
    inline Value UICreateCanvas(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UICreateCanvas"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UICreateElement(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("UICreateElement"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputValue(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputValue"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputPressed(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputPressed"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputReleased(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputReleased"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputMove(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputMove"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputLook(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputLook"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputIndex(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputIndex"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputVector(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputVector"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputPhase(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputPhase"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputStarted(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputStarted"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputPerformed(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputPerformed"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputCanceled(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputCanceled"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputSwitchMap(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputSwitchMap"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PlayerInputSwitchScheme(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerInputSwitchScheme"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value LoadDataAsset(Value a0 = {}) { static const int i = ResolveNative("LoadDataAsset"); return CallNative(i, { a0 }); }
    inline Value DataAssetGet(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("DataAssetGet"); return CallNative(i, { a0, a1 }); }
    inline Value CurveEvaluate(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("CurveEvaluate"); return CallNative(i, { a0, a1 }); }
    inline Value CurveTimeRange(Value a0 = {}) { static const int i = ResolveNative("CurveTimeRange"); return CallNative(i, { a0 }); }
    inline Value InputActionVector(Value a0 = {}) { static const int i = ResolveNative("InputActionVector"); return CallNative(i, { a0 }); }
    inline Value InputActionPhase(Value a0 = {}) { static const int i = ResolveNative("InputActionPhase"); return CallNative(i, { a0 }); }
    inline Value InputActionPerformed(Value a0 = {}) { static const int i = ResolveNative("InputActionPerformed"); return CallNative(i, { a0 }); }
    inline Value InputActionStarted(Value a0 = {}) { static const int i = ResolveNative("InputActionStarted"); return CallNative(i, { a0 }); }
    inline Value InputActionCanceled(Value a0 = {}) { static const int i = ResolveNative("InputActionCanceled"); return CallNative(i, { a0 }); }
    inline Value ClothGetBounds(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ClothGetBounds"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value VideoPlay(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("VideoPlay"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value VideoPause(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("VideoPause"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value VideoStop(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("VideoStop"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value VideoSeek(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("VideoSeek"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value VideoIsPlaying(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("VideoIsPlaying"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value VideoGetTime(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("VideoGetTime"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value VideoGetLength(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("VideoGetLength"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value VideoGetFrame(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("VideoGetFrame"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavAgentSetDestination(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("NavAgentSetDestination"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value NavResume(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavResume"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavWarp(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavWarp"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavRemainingDistance(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavRemainingDistance"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavIsOnNavMesh(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavIsOnNavMesh"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavSamplePosition(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavSamplePosition"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavFindPath(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}) { static const int i = ResolveNative("NavFindPath"); return CallNative(i, { a0, a1, a2, a3, a4, a5 }); }
    inline Value NavRaycast(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}) { static const int i = ResolveNative("NavRaycast"); return CallNative(i, { a0, a1, a2, a3, a4, a5 }); }
    inline Value NavAgent2DSetTarget(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavAgent2DSetTarget"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavAgent2DIsFinished(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavAgent2DIsFinished"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavAgent2DIsReachable(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavAgent2DIsReachable"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavAgent2DGetNextPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavAgent2DGetNextPosition"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavAgent2DGetVelocity(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavAgent2DGetVelocity"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavAgent2DGetPathLength(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavAgent2DGetPathLength"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavAgent2DDistanceToTarget(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavAgent2DDistanceToTarget"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value NavAgent2DGetPath(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("NavAgent2DGetPath"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value Nav2DFindPath(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("Nav2DFindPath"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value Nav2DIsWalkable(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Nav2DIsWalkable"); return CallNative(i, { a0, a1 }); }
    inline Value Nav2DClosestPoint(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("Nav2DClosestPoint"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value Nav2DBake() { static const int i = ResolveNative("Nav2DBake"); return CallNative(i, {  }); }
    inline Value GetBonePosition(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GetBonePosition"); return CallNative(i, { a0, a1 }); }
    inline Value GetBoneLocalPosition(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GetBoneLocalPosition"); return CallNative(i, { a0, a1 }); }
    inline Value PlayerJoin(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PlayerJoin"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntitySetColor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntitySetColor"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntityGetColor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetColor"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticlePlay(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ParticlePlay"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticlePause(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ParticlePause"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticleStop(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ParticleStop"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticleRestart(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ParticleRestart"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticleIsPlaying(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ParticleIsPlaying"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticleGetCount(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ParticleGetCount"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticleGetBounds(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ParticleGetBounds"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticleEmit(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ParticleEmit"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticleEmitAt(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ParticleEmitAt"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticleSetPreset(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ParticleSetPreset"); return CallNative(i, { a0, a1 }); }
    inline Value ParticleSetColor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ParticleSetColor"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ParticleSetRate(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ParticleSetRate"); return CallNative(i, { a0, a1 }); }
    inline Value VSTrace(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("VSTrace"); return CallNative(i, { a0, a1 }); }
    inline Value VSWatch(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("VSWatch"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value VSGetVar(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("VSGetVar"); return CallNative(i, { a0, a1, a2 }); }
    inline Value VSSetVar(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("VSSetVar"); return CallNative(i, { a0, a1, a2 }); }
    inline Value VSDispatchBind(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("VSDispatchBind"); return CallNative(i, { a0, a1, a2 }); }
    inline Value VSDispatchUnbind(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("VSDispatchUnbind"); return CallNative(i, { a0, a1, a2 }); }
    inline Value VSDispatchUnbindAll(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("VSDispatchUnbindAll"); return CallNative(i, { a0, a1 }); }
    inline Value VSDispatchCall(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("VSDispatchCall"); return CallNative(i, { a0, a1 }); }
    inline Value VSImplements(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("VSImplements"); return CallNative(i, { a0, a1 }); }
    inline Value VSDictMerge(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("VSDictMerge"); return CallNative(i, { a0, a1 }); }
    inline Value SendMessage(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SendMessage"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value InvokeMethod(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("InvokeMethod"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value BroadcastMessage(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("BroadcastMessage"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GetScriptField(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GetScriptField"); return CallNative(i, { a0, a1 }); }
    inline Value SetScriptField(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("SetScriptField"); return CallNative(i, { a0, a1, a2 }); }
    inline Value HasScript(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("HasScript"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value FindEntitiesWithScript(Value a0 = {}) { static const int i = ResolveNative("FindEntitiesWithScript"); return CallNative(i, { a0 }); }
    inline Value FindEntitiesWithComponent(Value a0 = {}) { static const int i = ResolveNative("FindEntitiesWithComponent"); return CallNative(i, { a0 }); }
    inline Value AddScript(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AddScript"); return CallNative(i, { a0, a1 }); }
    inline Value GlobalSet(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GlobalSet"); return CallNative(i, { a0, a1 }); }
    inline Value GlobalGet(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GlobalGet"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GlobalHas(Value a0 = {}) { static const int i = ResolveNative("GlobalHas"); return CallNative(i, { a0 }); }
    inline Value GetGamepadStyle() { static const int i = ResolveNative("GetGamepadStyle"); return CallNative(i, {  }); }
    inline Value IsUsingGamepad() { static const int i = ResolveNative("IsUsingGamepad"); return CallNative(i, {  }); }
    inline Value GetButtonGlyph(Value a0 = {}) { static const int i = ResolveNative("GetButtonGlyph"); return CallNative(i, { a0 }); }
    inline Value GetButtonLabel(Value a0 = {}) { static const int i = ResolveNative("GetButtonLabel"); return CallNative(i, { a0 }); }
    inline Value SetGlyphStyle(Value a0 = {}) { static const int i = ResolveNative("SetGlyphStyle"); return CallNative(i, { a0 }); }
    inline Value IsSteamDeck() { static const int i = ResolveNative("IsSteamDeck"); return CallNative(i, {  }); }
    inline Value AudioPlayOneShot(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AudioPlayOneShot"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AudioPlayOneShotAt(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AudioPlayOneShotAt"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AudioStopOneShot(Value a0 = {}) { static const int i = ResolveNative("AudioStopOneShot"); return CallNative(i, { a0 }); }
    inline Value AudioIsOneShotPlaying(Value a0 = {}) { static const int i = ResolveNative("AudioIsOneShotPlaying"); return CallNative(i, { a0 }); }
    inline Value AudioStopAllOneShots() { static const int i = ResolveNative("AudioStopAllOneShots"); return CallNative(i, {  }); }
    inline Value AudioPlayEntity(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AudioPlayEntity"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AudioStopEntity(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AudioStopEntity"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PopupMenuShow(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PopupMenuShow"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PopupMenuHide(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PopupMenuHide"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MenuSetItems(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MenuSetItems"); return CallNative(i, { a0, a1 }); }
    inline Value MenuBarAddMenu(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MenuBarAddMenu"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TabBarAddTab(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TabBarAddTab"); return CallNative(i, { a0, a1 }); }
    inline Value ItemListAddItem(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ItemListAddItem"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ItemListClear(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ItemListClear"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ItemListGetSelected(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ItemListGetSelected"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ItemListSelect(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ItemListSelect"); return CallNative(i, { a0, a1 }); }
    inline Value ItemListGetItemText(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ItemListGetItemText"); return CallNative(i, { a0, a1 }); }
    inline Value TreeAddItem(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TreeAddItem"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TreeClear(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TreeClear"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TreeGetSelected(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TreeGetSelected"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TreeGetItemText(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TreeGetItemText"); return CallNative(i, { a0, a1 }); }
    inline Value TreeSetCollapsed(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("TreeSetCollapsed"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DialogPopup(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("DialogPopup"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value DialogHide(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("DialogHide"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value FileDialogPopup(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("FileDialogPopup"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value FileDialogGetPath(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("FileDialogGetPath"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value FileDialogGetPaths(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("FileDialogGetPaths"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GraphEditConnect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("GraphEditConnect"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value GraphEditDisconnect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("GraphEditDisconnect"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value GraphEditGetConnections(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GraphEditGetConnections"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MusicSwitchToClip(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MusicSwitchToClip"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MusicGetCurrentClip(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MusicGetCurrentClip"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MusicSetLayerVolume(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MusicSetLayerVolume"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MusicGetPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MusicGetPosition"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value XRIsHeadsetActive() { static const int i = ResolveNative("XRIsHeadsetActive"); return CallNative(i, {  }); }
    inline Value XRGetHeadsetName() { static const int i = ResolveNative("XRGetHeadsetName"); return CallNative(i, {  }); }
    inline Value XRGetRuntimeName() { static const int i = ResolveNative("XRGetRuntimeName"); return CallNative(i, {  }); }
    inline Value XRGetHeadPosition() { static const int i = ResolveNative("XRGetHeadPosition"); return CallNative(i, {  }); }
    inline Value XRGetHandPosition(Value a0 = {}) { static const int i = ResolveNative("XRGetHandPosition"); return CallNative(i, { a0 }); }
    inline Value XRGetHeadRotation() { static const int i = ResolveNative("XRGetHeadRotation"); return CallNative(i, {  }); }
    inline Value XRGetHandRotation(Value a0 = {}) { static const int i = ResolveNative("XRGetHandRotation"); return CallNative(i, { a0 }); }
    inline Value XRGetButton(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("XRGetButton"); return CallNative(i, { a0, a1 }); }
    inline Value XRGetThumbstick(Value a0 = {}) { static const int i = ResolveNative("XRGetThumbstick"); return CallNative(i, { a0 }); }
    inline Value ARIsAvailable() { static const int i = ResolveNative("ARIsAvailable"); return CallNative(i, {  }); }
    inline Value ARGetTrackingState() { static const int i = ResolveNative("ARGetTrackingState"); return CallNative(i, {  }); }
    inline Value ARGetCameraPosition() { static const int i = ResolveNative("ARGetCameraPosition"); return CallNative(i, {  }); }
    inline Value ARGetCameraRotation() { static const int i = ResolveNative("ARGetCameraRotation"); return CallNative(i, {  }); }
    inline Value ARGetCameraFov() { static const int i = ResolveNative("ARGetCameraFov"); return CallNative(i, {  }); }
    inline Value ARGetPlanes() { static const int i = ResolveNative("ARGetPlanes"); return CallNative(i, {  }); }
    inline Value ARRaycast(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("ARRaycast"); return CallNative(i, { a0, a1 }); }
    inline Value XRHaptic(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("XRHaptic"); return CallNative(i, { a0, a1, a2 }); }
    inline Value AudioSetEntityVolume(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AudioSetEntityVolume"); return CallNative(i, { a0, a1 }); }
    inline Value AudioSetEntityPitch(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AudioSetEntityPitch"); return CallNative(i, { a0, a1 }); }
    inline Value AudioSetGroupVolume(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AudioSetGroupVolume"); return CallNative(i, { a0, a1 }); }
    inline Value AudioGetGroupVolume(Value a0 = {}) { static const int i = ResolveNative("AudioGetGroupVolume"); return CallNative(i, { a0 }); }
    inline Value AudioSetGroupMute(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AudioSetGroupMute"); return CallNative(i, { a0, a1 }); }
    inline Value AudioApplySnapshot(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AudioApplySnapshot"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PrefsSetInt(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PrefsSetInt"); return CallNative(i, { a0, a1 }); }
    inline Value PrefsGetInt(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PrefsGetInt"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PrefsSetFloat(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PrefsSetFloat"); return CallNative(i, { a0, a1 }); }
    inline Value PrefsGetFloat(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PrefsGetFloat"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PrefsSetString(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("PrefsSetString"); return CallNative(i, { a0, a1 }); }
    inline Value PrefsGetString(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PrefsGetString"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PrefsHasKey(Value a0 = {}) { static const int i = ResolveNative("PrefsHasKey"); return CallNative(i, { a0 }); }
    inline Value PrefsDeleteKey(Value a0 = {}) { static const int i = ResolveNative("PrefsDeleteKey"); return CallNative(i, { a0 }); }
    inline Value PrefsDeleteAll() { static const int i = ResolveNative("PrefsDeleteAll"); return CallNative(i, {  }); }
    inline Value PrefsSave() { static const int i = ResolveNative("PrefsSave"); return CallNative(i, {  }); }
    inline Value GetPersistentDataPath() { static const int i = ResolveNative("GetPersistentDataPath"); return CallNative(i, {  }); }
    inline Value StreamingSetPreloading(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("StreamingSetPreloading"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value StreamingIsPreloading(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("StreamingIsPreloading"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TextureStreamingInfo() { static const int i = ResolveNative("TextureStreamingInfo"); return CallNative(i, {  }); }
    inline Value Tr(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("Tr"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TrN(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TrN"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SetLocale(Value a0 = {}) { static const int i = ResolveNative("SetLocale"); return CallNative(i, { a0 }); }
    inline Value GetLocale() { static const int i = ResolveNative("GetLocale"); return CallNative(i, {  }); }
    inline Value GetLoadedLocales() { static const int i = ResolveNative("GetLoadedLocales"); return CallNative(i, {  }); }
    inline Value GetSystemLocale() { static const int i = ResolveNative("GetSystemLocale"); return CallNative(i, {  }); }
    inline Value ComputeSetTexture(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ComputeSetTexture"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ComputeSetFloat(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ComputeSetFloat"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ComputeSetInt(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ComputeSetInt"); return CallNative(i, { a0, a1, a2 }); }
    inline Value ComputeSetVector(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("ComputeSetVector"); return CallNative(i, { a0, a1, a2 }); }
    inline Value SignalSend(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SignalSend"); return CallNative(i, { a0, a1 }); }
    inline Value RayTracingDispatch(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("RayTracingDispatch"); return CallNative(i, { a0, a1 }); }
    inline Value ComputeDispatch(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ComputeDispatch"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SceneSetSkybox(Value a0 = {}) { static const int i = ResolveNative("SceneSetSkybox"); return CallNative(i, { a0 }); }
    inline Value RenderSettingSet(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("RenderSettingSet"); return CallNative(i, { a0, a1 }); }
    inline Value RenderSettingGet(Value a0 = {}) { static const int i = ResolveNative("RenderSettingGet"); return CallNative(i, { a0 }); }
    inline Value RenderSettingNames() { static const int i = ResolveNative("RenderSettingNames"); return CallNative(i, {  }); }
    inline Value CameraSetOrthographic(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CameraSetOrthographic"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CameraSetPerspective(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CameraSetPerspective"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CameraGetOrthographicSize(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CameraGetOrthographicSize"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CameraIsOrthographic(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CameraIsOrthographic"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CameraSetPrimary(Value a0 = {}) { static const int i = ResolveNative("CameraSetPrimary"); return CallNative(i, { a0 }); }
    inline Value CVarGet(Value a0 = {}) { static const int i = ResolveNative("CVarGet"); return CallNative(i, { a0 }); }
    inline Value CVarSet(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("CVarSet"); return CallNative(i, { a0, a1 }); }
    inline Value ConsoleCommand(Value a0 = {}) { static const int i = ResolveNative("ConsoleCommand"); return CallNative(i, { a0 }); }
    inline Value GetMainCamera() { static const int i = ResolveNative("GetMainCamera"); return CallNative(i, {  }); }
    inline Value TagAdd(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("TagAdd"); return CallNative(i, { a0, a1 }); }
    inline Value TagRemove(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TagRemove"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TagHas(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TagHas"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TagHasAny(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TagHasAny"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TagHasAll(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TagHasAll"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TagGetAll(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TagGetAll"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value FindEntitiesWithGameplayTag(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("FindEntitiesWithGameplayTag"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value DataTableGetRow(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("DataTableGetRow"); return CallNative(i, { a0, a1 }); }
    inline Value DataTableGetValue(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DataTableGetValue"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DataTableRowNames(Value a0 = {}) { static const int i = ResolveNative("DataTableRowNames"); return CallNative(i, { a0 }); }
    inline Value DataTableRows(Value a0 = {}) { static const int i = ResolveNative("DataTableRows"); return CallNative(i, { a0 }); }
    inline Value DataTableColumns(Value a0 = {}) { static const int i = ResolveNative("DataTableColumns"); return CallNative(i, { a0 }); }
    inline Value DataTableFindRows(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("DataTableFindRows"); return CallNative(i, { a0, a1, a2 }); }
    inline Value DataTableError(Value a0 = {}) { static const int i = ResolveNative("DataTableError"); return CallNative(i, { a0 }); }
    inline Value GameModeRestartPlayer(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameModeRestartPlayer"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GameModeRespawn(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameModeRespawn"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GameModeGetPawn() { static const int i = ResolveNative("GameModeGetPawn"); return CallNative(i, {  }); }
    inline Value GameModeFindPlayerStart(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameModeFindPlayerStart"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value LevelLoadAdditive(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("LevelLoadAdditive"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value LevelUnload(Value a0 = {}) { static const int i = ResolveNative("LevelUnload"); return CallNative(i, { a0 }); }
    inline Value LevelIsLoaded(Value a0 = {}) { static const int i = ResolveNative("LevelIsLoaded"); return CallNative(i, { a0 }); }
    inline Value LevelGetLoaded() { static const int i = ResolveNative("LevelGetLoaded"); return CallNative(i, {  }); }
    inline Value AttrGet(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AttrGet"); return CallNative(i, { a0, a1 }); }
    inline Value AttrGetBase(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AttrGetBase"); return CallNative(i, { a0, a1 }); }
    inline Value AttrSetBase(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("AttrSetBase"); return CallNative(i, { a0, a1, a2 }); }
    inline Value AttrAdd(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("AttrAdd"); return CallNative(i, { a0, a1, a2 }); }
    inline Value AttrDefine(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AttrDefine"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EffectApply(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EffectApply"); return CallNative(i, { a0, a1 }); }
    inline Value EffectApplyFromTable(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("EffectApplyFromTable"); return CallNative(i, { a0, a1, a2 }); }
    inline Value EffectRemove(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EffectRemove"); return CallNative(i, { a0, a1 }); }
    inline Value EffectStacks(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EffectStacks"); return CallNative(i, { a0, a1 }); }
    inline Value EffectHas(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EffectHas"); return CallNative(i, { a0, a1 }); }
    inline Value AbilityGrant(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AbilityGrant"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AbilityTryActivate(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AbilityTryActivate"); return CallNative(i, { a0, a1 }); }
    inline Value AbilityCooldown(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AbilityCooldown"); return CallNative(i, { a0, a1 }); }
    inline Value AbilityLastFailure(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AbilityLastFailure"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimMontagePlay(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimMontagePlay"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimMontageStop(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimMontageStop"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimMontageIsPlaying(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimMontageIsPlaying"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimMontageGetName(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimMontageGetName"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimMontageJumpToSection(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AnimMontageJumpToSection"); return CallNative(i, { a0, a1 }); }
    inline Value AnimMontageSetNextSection(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("AnimMontageSetNextSection"); return CallNative(i, { a0, a1, a2 }); }
    inline Value AnimMontageGetSection(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimMontageGetSection"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimMontageGetPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimMontageGetPosition"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimMontageGetWeight(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimMontageGetWeight"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimGetState(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimGetState"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EntitySetModel(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EntitySetModel"); return CallNative(i, { a0, a1 }); }
    inline Value EntityGetModel(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EntityGetModel"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AudioGetOcclusion(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AudioGetOcclusion"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AudioIsOccluded(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AudioIsOccluded"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EQSQuery(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("EQSQuery"); return CallNative(i, { a0, a1 }); }
    inline Value EQSRunAsset(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EQSRunAsset"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value EQSDebugDraw(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("EQSDebugDraw"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SignalConnect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SignalConnect"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SignalDisconnect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("SignalDisconnect"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value SignalIsConnected(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}) { static const int i = ResolveNative("SignalIsConnected"); return CallNative(i, { a0, a1, a2, a3 }); }
    inline Value SignalEmit(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("SignalEmit"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value SignalConnectionCount(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("SignalConnectionCount"); return CallNative(i, { a0, a1 }); }
    inline Value TweenTo(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TweenTo"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TweenKill(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TweenKill"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TweenKillAll(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TweenKillAll"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TweenIsActive(Value a0 = {}) { static const int i = ResolveNative("TweenIsActive"); return CallNative(i, { a0 }); }
    inline Value TweenPause(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TweenPause"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TweenCount() { static const int i = ResolveNative("TweenCount"); return CallNative(i, {  }); }
    inline Value Ease(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("Ease"); return CallNative(i, { a0, a1 }); }
    inline Value MultiMeshCount(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MultiMeshCount"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MultiMeshSetCount(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MultiMeshSetCount"); return CallNative(i, { a0, a1 }); }
    inline Value MultiMeshAdd(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MultiMeshAdd"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MultiMeshSetTransform(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MultiMeshSetTransform"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MultiMeshSetColor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MultiMeshSetColor"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MultiMeshGetPosition(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MultiMeshGetPosition"); return CallNative(i, { a0, a1 }); }
    inline Value MultiMeshClear(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MultiMeshClear"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RayCastIsColliding(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RayCastIsColliding"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RayCastGetPoint(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RayCastGetPoint"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RayCastGetNormal(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RayCastGetNormal"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RayCastGetCollider(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RayCastGetCollider"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RayCastGetDistance(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RayCastGetDistance"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RayCastSetTarget(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RayCastSetTarget"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RayCastForceUpdate(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RayCastForceUpdate"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ShapeCastIsColliding(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ShapeCastIsColliding"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ShapeCastGetCollisionCount(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ShapeCastGetCollisionCount"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ShapeCastGetPoint(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ShapeCastGetPoint"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ShapeCastGetNormal(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ShapeCastGetNormal"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ShapeCastGetCollider(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ShapeCastGetCollider"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ShapeCastGetSafeFraction(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ShapeCastGetSafeFraction"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ShapeCastSetTarget(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ShapeCastSetTarget"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ShapeCastForceUpdate(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ShapeCastForceUpdate"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CharacterBody2DMoveAndSlide(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CharacterBody2DMoveAndSlide"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CharacterBody2DSetVelocity(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CharacterBody2DSetVelocity"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CharacterBody2DGetVelocity(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CharacterBody2DGetVelocity"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CharacterBody2DGetRealVelocity(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CharacterBody2DGetRealVelocity"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CharacterBody2DIsOnFloor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CharacterBody2DIsOnFloor"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CharacterBody2DIsOnWall(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CharacterBody2DIsOnWall"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CharacterBody2DIsOnCeiling(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CharacterBody2DIsOnCeiling"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CharacterBody2DGetFloorNormal(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CharacterBody2DGetFloorNormal"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CharacterBody2DGetWallNormal(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CharacterBody2DGetWallNormal"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value DontDestroyOnLoad(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("DontDestroyOnLoad"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value IsPersistent(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("IsPersistent"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GetAutoload(Value a0 = {}) { static const int i = ResolveNative("GetAutoload"); return CallNative(i, { a0 }); }
    inline Value GameWindowShow(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameWindowShow"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GameWindowHide(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameWindowHide"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GameWindowIsVisible(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameWindowIsVisible"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GameWindowSetTitle(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameWindowSetTitle"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GameWindowSetSize(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameWindowSetSize"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GameWindowGetSize(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameWindowGetSize"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GameWindowSetPosition(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameWindowSetPosition"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GameWindowGrabFocus(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameWindowGrabFocus"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value GameWindowHasFocus(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("GameWindowHasFocus"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PreloaderGetResource(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PreloaderGetResource"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PreloaderHasResource(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PreloaderHasResource"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PreloaderGetResourceList(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PreloaderGetResourceList"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PreloaderAddResource(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PreloaderAddResource"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value PreloaderRemoveResource(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("PreloaderRemoveResource"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimerStart(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimerStart"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimerStop(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimerStop"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimerIsStopped(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimerIsStopped"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimerGetTimeLeft(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimerGetTimeLeft"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimerSetPaused(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimerSetPaused"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value TimerSetWaitTime(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("TimerSetWaitTime"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value IsOnScreen(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("IsOnScreen"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RagdollActivate(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RagdollActivate"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RagdollDeactivate(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RagdollDeactivate"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RagdollIsActive(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RagdollIsActive"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value RagdollGetBodyCount(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("RagdollGetBodyCount"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value FractureBreak(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("FractureBreak"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value FractureIsBroken(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("FractureIsBroken"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value VertexPaintSphere(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("VertexPaintSphere"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value VertexPaintFill(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("VertexPaintFill"); return CallNative(i, { a0, a1 }); }
    inline Value VertexPaintGetColor(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("VertexPaintGetColor"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MeshGenerateLODs(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MeshGenerateLODs"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MeshGetLODTriangles(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MeshGetLODTriangles"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MeshGetCurrentLOD(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MeshGetCurrentLOD"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AnimGetNotifyCount(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AnimGetNotifyCount"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value LoadAssetBundle(Value a0 = {}) { static const int i = ResolveNative("LoadAssetBundle"); return CallNative(i, { a0 }); }
    inline Value UnloadAssetBundle(Value a0 = {}) { static const int i = ResolveNative("UnloadAssetBundle"); return CallNative(i, { a0 }); }
    inline Value AssetBundleContains(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("AssetBundleContains"); return CallNative(i, { a0, a1 }); }
    inline Value AssetBundleGetAssetNames(Value a0 = {}) { static const int i = ResolveNative("AssetBundleGetAssetNames"); return CallNative(i, { a0 }); }
    inline Value GetLoadedAssetBundles() { static const int i = ResolveNative("GetLoadedAssetBundles"); return CallNative(i, {  }); }
    inline Value MPCSetScalar(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MPCSetScalar"); return CallNative(i, { a0, a1, a2 }); }
    inline Value MPCSetVector(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("MPCSetVector"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MPCGetScalar(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MPCGetScalar"); return CallNative(i, { a0, a1 }); }
    inline Value MPCGetVector(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("MPCGetVector"); return CallNative(i, { a0, a1 }); }
    inline Value CanvasBegin(Value a0 = {}) { static const int i = ResolveNative("CanvasBegin"); return CallNative(i, { a0 }); }
    inline Value CanvasClear(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CanvasClear"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CanvasDrawRect(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CanvasDrawRect"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CanvasDrawText(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CanvasDrawText"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CanvasDrawTexture(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CanvasDrawTexture"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CanvasEnd() { static const int i = ResolveNative("CanvasEnd"); return CallNative(i, {  }); }
    inline Value StateGraphTrigger(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("StateGraphTrigger"); return CallNative(i, { a0, a1 }); }
    inline Value StateGraphSetVariable(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("StateGraphSetVariable"); return CallNative(i, { a0, a1, a2 }); }
    inline Value StateGraphGetState(Value a0 = {}) { static const int i = ResolveNative("StateGraphGetState"); return CallNative(i, { a0 }); }
    inline Value AssertTrue(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AssertTrue"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AssertFalse(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AssertFalse"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AssertEqual(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AssertEqual"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AssertNotEqual(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AssertNotEqual"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AssertNear(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AssertNear"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value AssertFail(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AssertFail"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value UIQuery(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("UIQuery"); return CallNative(i, { a0, a1 }); }
    inline Value BlackboardSet(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("BlackboardSet"); return CallNative(i, { a0, a1, a2 }); }
    inline Value BlackboardSetVector(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}) { static const int i = ResolveNative("BlackboardSetVector"); return CallNative(i, { a0, a1, a2, a3, a4 }); }
    inline Value BlackboardGet(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("BlackboardGet"); return CallNative(i, { a0, a1 }); }
    inline Value ForceFeedbackPlay(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ForceFeedbackPlay"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ForceFeedbackStop(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("ForceFeedbackStop"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value ForceFeedbackCurrent() { static const int i = ResolveNative("ForceFeedbackCurrent"); return CallNative(i, {  }); }
    inline Value TouchInterfaceActivate(Value a0 = {}) { static const int i = ResolveNative("TouchInterfaceActivate"); return CallNative(i, { a0 }); }
    inline Value TouchInterfaceDeactivate() { static const int i = ResolveNative("TouchInterfaceDeactivate"); return CallNative(i, {  }); }
    inline Value CameraShakePlay(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("CameraShakePlay"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value CurveTableEvaluate(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("CurveTableEvaluate"); return CallNative(i, { a0, a1, a2 }); }
    inline Value AddMovementInput(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("AddMovementInput"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    inline Value MetaSoundPlay(Value a0 = {}) { static const int i = ResolveNative("MetaSoundPlay"); return CallNative(i, { a0 }); }
    inline Value MetaSoundStop(Value a0 = {}) { static const int i = ResolveNative("MetaSoundStop"); return CallNative(i, { a0 }); }
    inline Value MetaSoundSetFloat(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("MetaSoundSetFloat"); return CallNative(i, { a0, a1, a2 }); }
    inline Value SetBlendShapeWeight(Value a0 = {}, Value a1 = {}, Value a2 = {}) { static const int i = ResolveNative("SetBlendShapeWeight"); return CallNative(i, { a0, a1, a2 }); }
    inline Value GetBlendShapeWeight(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GetBlendShapeWeight"); return CallNative(i, { a0, a1 }); }
    inline Value GetBlendShapeCount(Value a0 = {}) { static const int i = ResolveNative("GetBlendShapeCount"); return CallNative(i, { a0 }); }
    inline Value GetBlendShapeName(Value a0 = {}, Value a1 = {}) { static const int i = ResolveNative("GetBlendShapeName"); return CallNative(i, { a0, a1 }); }
    inline Value SoundMixPush(Value a0 = {}) { static const int i = ResolveNative("SoundMixPush"); return CallNative(i, { a0 }); }
    inline Value SoundMixPop(Value a0 = {}) { static const int i = ResolveNative("SoundMixPop"); return CallNative(i, { a0 }); }
    inline Value DialoguePlay(Value a0 = {}, Value a1 = {}, Value a2 = {}, Value a3 = {}, Value a4 = {}, Value a5 = {}, Value a6 = {}, Value a7 = {}) { static const int i = ResolveNative("DialoguePlay"); return CallNative(i, { a0, a1, a2, a3, a4, a5, a6, a7 }); }
    namespace Key
    {
        inline constexpr long long A = 65;
        inline constexpr long long B = 66;
        inline constexpr long long Backspace = 259;
        inline constexpr long long C = 67;
        inline constexpr long long D = 68;
        inline constexpr long long Down = 264;
        inline constexpr long long E = 69;
        inline constexpr long long Enter = 257;
        inline constexpr long long Escape = 256;
        inline constexpr long long F = 70;
        inline constexpr long long F1 = 290;
        inline constexpr long long F10 = 299;
        inline constexpr long long F11 = 300;
        inline constexpr long long F12 = 301;
        inline constexpr long long F2 = 291;
        inline constexpr long long F3 = 292;
        inline constexpr long long F4 = 293;
        inline constexpr long long F5 = 294;
        inline constexpr long long F6 = 295;
        inline constexpr long long F7 = 296;
        inline constexpr long long F8 = 297;
        inline constexpr long long F9 = 298;
        inline constexpr long long G = 71;
        inline constexpr long long H = 72;
        inline constexpr long long I = 73;
        inline constexpr long long J = 74;
        inline constexpr long long K = 75;
        inline constexpr long long L = 76;
        inline constexpr long long Left = 263;
        inline constexpr long long LeftAlt = 342;
        inline constexpr long long LeftControl = 341;
        inline constexpr long long LeftShift = 340;
        inline constexpr long long M = 77;
        inline constexpr long long N = 78;
        inline constexpr long long Num0 = 48;
        inline constexpr long long Num1 = 49;
        inline constexpr long long Num2 = 50;
        inline constexpr long long Num3 = 51;
        inline constexpr long long Num4 = 52;
        inline constexpr long long Num5 = 53;
        inline constexpr long long Num6 = 54;
        inline constexpr long long Num7 = 55;
        inline constexpr long long Num8 = 56;
        inline constexpr long long Num9 = 57;
        inline constexpr long long O = 79;
        inline constexpr long long P = 80;
        inline constexpr long long Q = 81;
        inline constexpr long long R = 82;
        inline constexpr long long Right = 262;
        inline constexpr long long RightControl = 345;
        inline constexpr long long RightShift = 344;
        inline constexpr long long S = 83;
        inline constexpr long long Space = 32;
        inline constexpr long long T = 84;
        inline constexpr long long Tab = 258;
        inline constexpr long long U = 85;
        inline constexpr long long Up = 265;
        inline constexpr long long V = 86;
        inline constexpr long long W = 87;
        inline constexpr long long X = 88;
        inline constexpr long long Y = 89;
        inline constexpr long long Z = 90;
    }
    namespace Mouse
    {
        inline constexpr long long Left = 0;
        inline constexpr long long Middle = 2;
        inline constexpr long long Right = 1;
    }
    namespace Math
    {
        inline constexpr double Deg2Rad = 0.017453292509999999;
        inline constexpr double E = 2.7182818284590451;
        inline constexpr double Infinity = 1e+30;
        inline constexpr double PI = 3.1415926535897931;
        inline constexpr double Rad2Deg = 57.295779513100001;
        inline constexpr double TAU = 6.2831853071795862;
    }
    template<typename T>
    T LoadDataAsset(const std::string& path)
    {
        static_assert(std::is_base_of_v<DataAsset, T>, "LoadDataAsset<T>: T must derive from cq::DataAsset");
        T asset;
        asset.assetPath = path;
        auto it = detail::Classes().find(detail::ClassAccess<T>::Name());
        if (it == detail::Classes().end()) return asset;
        for (auto& f : it->second.Fields)
        {
            Value v = DataAssetGet(Value(path), Value(f.Name));
            if (!v.IsNull()) f.Set(&asset, v);
        }
        return asset;
    }
}
