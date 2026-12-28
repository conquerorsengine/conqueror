// Android has no GLFW: the GLFW functions the engine uses are implemented here with NativeActivity + EGL.
// Window = an EGL surface on the ANativeWindow (OpenGL ES 3.2, otherwise 3.1 / 3.0); touch becomes the primary
// mouse button and the cursor, the hardware keyboard / gamepad are turned into the GLFW key and gamepad state.
// When the app goes to the background the surface is released and glfwPollEvents waits until the window comes
// back (the game loop pauses).
#ifdef __ANDROID__

#include "AndroidPlatform.h"
#include "Core/Input/Touches.h"
#include "Core/Logging/Log.h"

#include <android/asset_manager.h>
#include <android/configuration.h>
#include <android/input.h>
#include <android/keycodes.h>
#include <android/log.h>
#include <android/native_activity.h>
#include <android/native_window.h>
#include <android/window.h>
#include <android_native_app_glue.h>
#include <EGL/egl.h>

#ifndef GLFW_INCLUDE_NONE
    #define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>

#include <dlfcn.h>
#include <sys/stat.h>
#include <unistd.h>

#include <algorithm>
#include <atomic>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

struct GLFWwindow
{
    EGLSurface Surface = EGL_NO_SURFACE;
    EGLContext Context = EGL_NO_CONTEXT;
    int Width = 0, Height = 0;                 // the whole EGL surface
    // The content area not covered by the system UI (top-left origin). The engine sees the window at this
    // size; on Android Automotive the vehicle bars stay on top of the surface, the game is drawn into the
    // area between them
    int ContentX = 0, ContentY = 0, ContentW = 0, ContentH = 0;
    void* User = nullptr;
    bool ShouldClose = false;
    double CursorX = 0.0, CursorY = 0.0;
    unsigned char Keys[GLFW_KEY_LAST + 1] = {};
    unsigned char Mouse[GLFW_MOUSE_BUTTON_LAST + 1] = {};
    GLFWkeyfun KeyCallback = nullptr;
    GLFWcharfun CharCallback = nullptr;
    GLFWmousebuttonfun MouseButtonCallback = nullptr;
    GLFWcursorposfun CursorPosCallback = nullptr;
    GLFWscrollfun ScrollCallback = nullptr;
    GLFWwindowsizefun SizeCallback = nullptr;
    GLFWwindowclosefun CloseCallback = nullptr;
    // The engine reads the key / button state per frame: a release in the same frame as the press (a tap, adb
    // input) is deferred to the next frame, otherwise the click would never be seen
    uint64_t KeyPressFrame[GLFW_KEY_LAST + 1] = {};
    uint64_t MousePressFrame[GLFW_MOUSE_BUTTON_LAST + 1] = {};
    std::vector<std::pair<int, int>> DeferredKeyUps;   // (key, scan code)
    std::vector<int> DeferredMouseUps;
};

struct GLFWmonitor
{
    int Dummy = 0;
};

namespace
{
    struct State
    {
        android_app* App = nullptr;
        EGLDisplay Display = EGL_NO_DISPLAY;
        EGLConfig Config = nullptr;
        GLFWwindow* Window = nullptr;
        bool SurfaceLost = false;   // the last swap failed
        GLFWwindow* Current = nullptr;
        GLFWerrorfun ErrorCallback = nullptr;
        GLFWmonitor Monitor;
        GLFWvidmode Mode{};
        int ClientApi = GLFW_OPENGL_ES_API;
        int MinorHint = 2;
        bool Focused = true;
        bool Destroy = false;
        uint64_t Frame = 1;   // glfwPollEvents counter
        uint64_t PadPressFrame[GLFW_GAMEPAD_BUTTON_LAST + 1] = {};
        std::vector<int> DeferredPadUps;
        std::string Clipboard;
        // Gamepad (GLFW layout)
        bool Gamepad = false;
        unsigned char Buttons[GLFW_GAMEPAD_BUTTON_LAST + 1] = {};
        float Axes[GLFW_GAMEPAD_AXIS_LAST + 1] = { 0, 0, 0, 0, -1, -1 };
        timespec Start{};
    };
    State s;
    std::atomic<android_app*> s_GlueApp{ nullptr };   // the glue code's app, for the UI thread

    float DensityScale()
    {
        if (!s.App || !s.App->config) return 1.0f;
        const int32_t density = AConfiguration_getDensity(s.App->config);
        return density > 0 && density != ACONFIGURATION_DENSITY_NONE && density != ACONFIGURATION_DENSITY_ANY ? (float)density / 160.0f : 1.0f;
    }

    void LogInfo(const char* fmt, const char* a = "")
    {
        __android_log_print(ANDROID_LOG_INFO, "Conqueror", fmt, a);
    }

    int MapKey(int32_t key)
    {
        if (key >= AKEYCODE_A && key <= AKEYCODE_Z) return GLFW_KEY_A + (key - AKEYCODE_A);
        if (key >= AKEYCODE_0 && key <= AKEYCODE_9) return GLFW_KEY_0 + (key - AKEYCODE_0);
        if (key >= AKEYCODE_F1 && key <= AKEYCODE_F12) return GLFW_KEY_F1 + (key - AKEYCODE_F1);
        switch (key)
        {
            case AKEYCODE_SPACE: return GLFW_KEY_SPACE;
            case AKEYCODE_ENTER: case AKEYCODE_NUMPAD_ENTER: return GLFW_KEY_ENTER;
            case AKEYCODE_DEL: return GLFW_KEY_BACKSPACE;
            case AKEYCODE_FORWARD_DEL: return GLFW_KEY_DELETE;
            case AKEYCODE_TAB: return GLFW_KEY_TAB;
            case AKEYCODE_ESCAPE: case AKEYCODE_BACK: return GLFW_KEY_ESCAPE;
            // Android TV / Google TV remote: the centre (OK) key confirms (UI Submit)
            case AKEYCODE_DPAD_CENTER: return GLFW_KEY_ENTER;
            case AKEYCODE_DPAD_UP: return GLFW_KEY_UP;
            case AKEYCODE_DPAD_DOWN: return GLFW_KEY_DOWN;
            case AKEYCODE_DPAD_LEFT: return GLFW_KEY_LEFT;
            case AKEYCODE_DPAD_RIGHT: return GLFW_KEY_RIGHT;
            case AKEYCODE_SHIFT_LEFT: return GLFW_KEY_LEFT_SHIFT;
            case AKEYCODE_SHIFT_RIGHT: return GLFW_KEY_RIGHT_SHIFT;
            case AKEYCODE_CTRL_LEFT: return GLFW_KEY_LEFT_CONTROL;
            case AKEYCODE_CTRL_RIGHT: return GLFW_KEY_RIGHT_CONTROL;
            case AKEYCODE_ALT_LEFT: return GLFW_KEY_LEFT_ALT;
            case AKEYCODE_ALT_RIGHT: return GLFW_KEY_RIGHT_ALT;
            case AKEYCODE_MINUS: return GLFW_KEY_MINUS;
            case AKEYCODE_EQUALS: return GLFW_KEY_EQUAL;
            case AKEYCODE_LEFT_BRACKET: return GLFW_KEY_LEFT_BRACKET;
            case AKEYCODE_RIGHT_BRACKET: return GLFW_KEY_RIGHT_BRACKET;
            case AKEYCODE_BACKSLASH: return GLFW_KEY_BACKSLASH;
            case AKEYCODE_SEMICOLON: return GLFW_KEY_SEMICOLON;
            case AKEYCODE_APOSTROPHE: return GLFW_KEY_APOSTROPHE;
            case AKEYCODE_COMMA: return GLFW_KEY_COMMA;
            case AKEYCODE_PERIOD: return GLFW_KEY_PERIOD;
            case AKEYCODE_SLASH: return GLFW_KEY_SLASH;
            case AKEYCODE_GRAVE: return GLFW_KEY_GRAVE_ACCENT;
            case AKEYCODE_PAGE_UP: return GLFW_KEY_PAGE_UP;
            case AKEYCODE_PAGE_DOWN: return GLFW_KEY_PAGE_DOWN;
            case AKEYCODE_MOVE_HOME: return GLFW_KEY_HOME;
            case AKEYCODE_MOVE_END: return GLFW_KEY_END;
            case AKEYCODE_INSERT: return GLFW_KEY_INSERT;
            default: return GLFW_KEY_UNKNOWN;
        }
    }

    int MapGamepadButton(int32_t key)
    {
        switch (key)
        {
            case AKEYCODE_BUTTON_A: return GLFW_GAMEPAD_BUTTON_A;
            case AKEYCODE_BUTTON_B: return GLFW_GAMEPAD_BUTTON_B;
            case AKEYCODE_BUTTON_X: return GLFW_GAMEPAD_BUTTON_X;
            case AKEYCODE_BUTTON_Y: return GLFW_GAMEPAD_BUTTON_Y;
            case AKEYCODE_BUTTON_L1: return GLFW_GAMEPAD_BUTTON_LEFT_BUMPER;
            case AKEYCODE_BUTTON_R1: return GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER;
            case AKEYCODE_BUTTON_SELECT: return GLFW_GAMEPAD_BUTTON_BACK;
            case AKEYCODE_BUTTON_START: return GLFW_GAMEPAD_BUTTON_START;
            case AKEYCODE_BUTTON_MODE: return GLFW_GAMEPAD_BUTTON_GUIDE;
            case AKEYCODE_BUTTON_THUMBL: return GLFW_GAMEPAD_BUTTON_LEFT_THUMB;
            case AKEYCODE_BUTTON_THUMBR: return GLFW_GAMEPAD_BUTTON_RIGHT_THUMB;
            default: return -1;
        }
    }

    // A simple ASCII character from the hardware keyboard (the software keyboard is on the Java side; games mostly look
    // at the key state)
    unsigned int CharFor(int32_t key, int32_t meta)
    {
        const bool shift = (meta & AMETA_SHIFT_ON) != 0;
        if (key >= AKEYCODE_A && key <= AKEYCODE_Z) return (unsigned int)((shift ? 'A' : 'a') + (key - AKEYCODE_A));
        if (key >= AKEYCODE_0 && key <= AKEYCODE_9 && !shift) return (unsigned int)('0' + (key - AKEYCODE_0));
        switch (key)
        {
            case AKEYCODE_SPACE: return ' ';
            case AKEYCODE_MINUS: return shift ? '_' : '-';
            case AKEYCODE_EQUALS: return shift ? '+' : '=';
            case AKEYCODE_COMMA: return shift ? '<' : ',';
            case AKEYCODE_PERIOD: return shift ? '>' : '.';
            case AKEYCODE_SLASH: return shift ? '?' : '/';
            case AKEYCODE_SEMICOLON: return shift ? ':' : ';';
            case AKEYCODE_APOSTROPHE: return shift ? '"' : '\'';
            default: return 0;
        }
    }

    int Mods(int32_t meta)
    {
        int m = 0;
        if (meta & AMETA_SHIFT_ON) m |= GLFW_MOD_SHIFT;
        if (meta & AMETA_CTRL_ON) m |= GLFW_MOD_CONTROL;
        if (meta & AMETA_ALT_ON) m |= GLFW_MOD_ALT;
        return m;
    }

    void SetMouse(GLFWwindow* w, int button, bool down, int mods = 0)
    {
        if (!w || button < 0 || button > GLFW_MOUSE_BUTTON_LAST) return;
        const unsigned char state = down ? GLFW_PRESS : GLFW_RELEASE;
        if (w->Mouse[button] == state) return;
        if (down)
            w->MousePressFrame[button] = s.Frame;
        else if (w->MousePressFrame[button] == s.Frame)
        {
            w->DeferredMouseUps.push_back(button);
            return;
        }
        w->Mouse[button] = state;
        if (w->MouseButtonCallback) w->MouseButtonCallback(w, button, state, mods);
    }

    void SetKey(GLFWwindow* w, int key, int scancode, bool down, int mods)
    {
        if (down)
        {
            const bool repeat = w->Keys[key] == GLFW_PRESS;
            w->Keys[key] = GLFW_PRESS;
            if (!repeat)
                w->KeyPressFrame[key] = s.Frame;
            if (w->KeyCallback) w->KeyCallback(w, key, scancode, repeat ? GLFW_REPEAT : GLFW_PRESS, mods);
            return;
        }
        if (w->KeyPressFrame[key] == s.Frame)
        {
            w->DeferredKeyUps.push_back({ key, scancode });
            return;
        }
        w->Keys[key] = GLFW_RELEASE;
        if (w->KeyCallback) w->KeyCallback(w, key, scancode, GLFW_RELEASE, mods);
    }

    void SetPadButton(int button, bool down)
    {
        if (down)
        {
            if (s.Buttons[button] != GLFW_PRESS)
                s.PadPressFrame[button] = s.Frame;
            s.Buttons[button] = GLFW_PRESS;
        }
        else if (s.PadPressFrame[button] == s.Frame)
            s.DeferredPadUps.push_back(button);
        else
            s.Buttons[button] = GLFW_RELEASE;
    }

    // A new frame: the releases deferred in the previous frame are applied
    void SyncWindowSize(GLFWwindow* w);

    void BeginFrame()
    {
        ++s.Frame;
        for (int b : s.DeferredPadUps)
            s.Buttons[b] = GLFW_RELEASE;
        s.DeferredPadUps.clear();
        GLFWwindow* w = s.Window;
        if (!w)
            return;
        // A window resized by dragging follows its new size every frame (even without an event)
        if (w->Surface != EGL_NO_SURFACE)
            SyncWindowSize(w);
        for (auto [key, scancode] : w->DeferredKeyUps)
            if (w->Keys[key] == GLFW_PRESS)
            {
                w->Keys[key] = GLFW_RELEASE;
                if (w->KeyCallback) w->KeyCallback(w, key, scancode, GLFW_RELEASE, 0);
            }
        w->DeferredKeyUps.clear();
        for (int button : w->DeferredMouseUps)
            if (w->Mouse[button] == GLFW_PRESS)
            {
                w->Mouse[button] = GLFW_RELEASE;
                if (w->MouseButtonCallback) w->MouseButtonCallback(w, button, GLFW_RELEASE, 0);
            }
        w->DeferredMouseUps.clear();
    }

    void SetCursor(GLFWwindow* w, double x, double y)
    {
        if (!w) return;
        x -= w->ContentX;
        y -= w->ContentY;
        w->CursorX = x;
        w->CursorY = y;
        if (w->CursorPosCallback) w->CursorPosCallback(w, x, y);
    }

    // ---- Input events are taken on the app's UI thread the moment they come and handled by the game in its next frame.
    // The glue code reads them between two frames: a touch while the game loads, or on a phone that needs seconds for one frame, waited for more than
    // 5 s and Android ended the game with "isn't responding" (28 December, the Android 14 and 16 emulators on GitHub)
    struct InputEvent
    {
        struct Finger { int32_t Id; float X, Y; };
        int32_t Type = 0, Source = 0, Action = 0;             // Action: with the pointer's index
        int32_t KeyCode = 0, Meta = 0, Buttons = 0;
        std::vector<Finger> Fingers;
        float AxisX = 0, AxisY = 0, AxisZ = 0, AxisRZ = 0, LeftTrigger = 0, RightTrigger = 0, HatX = 0, HatY = 0, ScrollX = 0, ScrollY = 0;
    };
    std::mutex s_InputMutex;
    std::vector<InputEvent> s_Input;   // in the order they came
    ALooper* s_UILooper = nullptr;

    // UI thread. False: Android handles it itself (volume keys)
    bool TakeInput(const AInputEvent* event)
    {
        InputEvent e;
        e.Type = AInputEvent_getType(event);
        e.Source = AInputEvent_getSource(event);
        if (e.Type == AINPUT_EVENT_TYPE_MOTION)
        {
            auto axis = [event](int32_t which) { return AMotionEvent_getAxisValue(event, which, 0); };
            e.Action = AMotionEvent_getAction(event);
            e.Buttons = AMotionEvent_getButtonState(event);
            const size_t count = AMotionEvent_getPointerCount(event);
            e.Fingers.reserve(count);
            for (size_t i = 0; i < count; ++i)
                e.Fingers.push_back({ AMotionEvent_getPointerId(event, i), AMotionEvent_getX(event, i), AMotionEvent_getY(event, i) });
            if ((e.Source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK)
            {
                e.AxisX = axis(AMOTION_EVENT_AXIS_X);
                e.AxisY = axis(AMOTION_EVENT_AXIS_Y);
                e.AxisZ = axis(AMOTION_EVENT_AXIS_Z);
                e.AxisRZ = axis(AMOTION_EVENT_AXIS_RZ);
                e.LeftTrigger = std::max(axis(AMOTION_EVENT_AXIS_LTRIGGER), axis(AMOTION_EVENT_AXIS_BRAKE));
                e.RightTrigger = std::max(axis(AMOTION_EVENT_AXIS_RTRIGGER), axis(AMOTION_EVENT_AXIS_GAS));
                e.HatX = axis(AMOTION_EVENT_AXIS_HAT_X);
                e.HatY = axis(AMOTION_EVENT_AXIS_HAT_Y);
            }
            else if ((e.Action & AMOTION_EVENT_ACTION_MASK) == AMOTION_EVENT_ACTION_SCROLL)
            {
                e.ScrollX = axis(AMOTION_EVENT_AXIS_HSCROLL);
                e.ScrollY = axis(AMOTION_EVENT_AXIS_VSCROLL);
            }
        }
        else if (e.Type == AINPUT_EVENT_TYPE_KEY)
        {
            e.KeyCode = AKeyEvent_getKeyCode(event);
            e.Action = AKeyEvent_getAction(event);
            e.Meta = AKeyEvent_getMetaState(event);
            if (MapGamepadButton(e.KeyCode) < 0 && MapKey(e.KeyCode) == GLFW_KEY_UNKNOWN)
                return false;
        }
        else
            return false;
        std::lock_guard<std::mutex> lock(s_InputMutex);
        s_Input.push_back(std::move(e));
        return true;
    }

    int OnInputAvailable(int, int, void* data)
    {
        auto* queue = static_cast<AInputQueue*>(data);
        AInputEvent* event = nullptr;
        bool any = false;
        while (AInputQueue_getEvent(queue, &event) >= 0)
        {
            if (AInputQueue_preDispatchEvent(queue, event))
                continue;   // the keyboard on the screen takes it first and gives it back if it is not for it
            const bool taken = TakeInput(event);
            AInputQueue_finishEvent(queue, event, taken ? 1 : 0);
            any |= taken;
        }
        // The game may be waiting for an event (the app is in the background, glfwWaitEvents)
        if (android_app* app = s_GlueApp.load(); any && app && app->looper)
            ALooper_wake(app->looper);
        return 1;   // stay registered
    }

    void OnInputQueueCreated(ANativeActivity*, AInputQueue* queue)
    {
        AInputQueue_attachLooper(queue, s_UILooper, ALOOPER_POLL_CALLBACK, &OnInputAvailable, queue);
    }
    void OnInputQueueDestroyed(ANativeActivity*, AInputQueue* queue) { AInputQueue_detachLooper(queue); }

    void HandleInput(const InputEvent& event)
    {
        GLFWwindow* w = s.Window;
        const int32_t source = event.Source;
        if (event.Type == AINPUT_EVENT_TYPE_MOTION)
        {
            const int32_t action = event.Action & AMOTION_EVENT_ACTION_MASK;
            if ((source & AINPUT_SOURCE_JOYSTICK) == AINPUT_SOURCE_JOYSTICK)
            {
                s.Gamepad = true;
                s.Axes[GLFW_GAMEPAD_AXIS_LEFT_X] = event.AxisX;
                s.Axes[GLFW_GAMEPAD_AXIS_LEFT_Y] = event.AxisY;
                s.Axes[GLFW_GAMEPAD_AXIS_RIGHT_X] = event.AxisZ;
                s.Axes[GLFW_GAMEPAD_AXIS_RIGHT_Y] = event.AxisRZ;
                s.Axes[GLFW_GAMEPAD_AXIS_LEFT_TRIGGER] = event.LeftTrigger * 2.0f - 1.0f;
                s.Axes[GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER] = event.RightTrigger * 2.0f - 1.0f;
                s.Buttons[GLFW_GAMEPAD_BUTTON_DPAD_LEFT] = event.HatX < -0.5f;
                s.Buttons[GLFW_GAMEPAD_BUTTON_DPAD_RIGHT] = event.HatX > 0.5f;
                s.Buttons[GLFW_GAMEPAD_BUTTON_DPAD_UP] = event.HatY < -0.5f;
                s.Buttons[GLFW_GAMEPAD_BUTTON_DPAD_DOWN] = event.HatY > 0.5f;
                return;
            }
            const size_t count = event.Fingers.size();
            if (!w || count == 0) return;
            if (action == AMOTION_EVENT_ACTION_SCROLL)
            {
                if (w->ScrollCallback)
                    w->ScrollCallback(w, event.ScrollX, event.ScrollY);
                return;
            }
            if ((source & AINPUT_SOURCE_MOUSE) == AINPUT_SOURCE_MOUSE)
            {
                SetCursor(w, event.Fingers[0].X, event.Fingers[0].Y);
                const int32_t buttons = event.Buttons;
                // A press coming without a button state (some touch surfaces, an injected click): a left click until released
                static bool s_ImplicitPrimary = false;
                if (action == AMOTION_EVENT_ACTION_DOWN && buttons == 0)
                    s_ImplicitPrimary = true;
                else if (action == AMOTION_EVENT_ACTION_UP || action == AMOTION_EVENT_ACTION_CANCEL)
                    s_ImplicitPrimary = false;
                SetMouse(w, GLFW_MOUSE_BUTTON_LEFT, (buttons & AMOTION_EVENT_BUTTON_PRIMARY) != 0 || s_ImplicitPrimary);
                SetMouse(w, GLFW_MOUSE_BUTTON_RIGHT, (buttons & AMOTION_EVENT_BUTTON_SECONDARY) != 0);
                SetMouse(w, GLFW_MOUSE_BUTTON_MIDDLE, (buttons & AMOTION_EVENT_BUTTON_TERTIARY) != 0);
                return;
            }
            // Touch: every finger for the scripts (Touches); the first finger = the left mouse button until it leaves the screen
            static int32_t s_MouseFinger = -1;
            const size_t changed = std::min<size_t>((event.Action & AMOTION_EVENT_ACTION_POINTER_INDEX_MASK) >> AMOTION_EVENT_ACTION_POINTER_INDEX_SHIFT, count - 1);
            auto finger = [&](size_t i, Conqueror::TouchPhase phase)
            {
                const int32_t id = event.Fingers[i].Id;
                const float px = event.Fingers[i].X, py = event.Fingers[i].Y;
                Conqueror::Touches::Feed(id, px - (float)w->ContentX, py - (float)w->ContentY, phase);
                if (action == AMOTION_EVENT_ACTION_DOWN)
                    s_MouseFinger = id;
                if (id != s_MouseFinger)
                    return;
                SetCursor(w, px, py);
                if (action == AMOTION_EVENT_ACTION_DOWN)
                    SetMouse(w, GLFW_MOUSE_BUTTON_LEFT, true);
                else if (phase == Conqueror::TouchPhase::Ended || phase == Conqueror::TouchPhase::Canceled)
                {
                    SetMouse(w, GLFW_MOUSE_BUTTON_LEFT, false);
                    s_MouseFinger = -1;
                }
            };
            switch (action)
            {
                case AMOTION_EVENT_ACTION_DOWN:
                case AMOTION_EVENT_ACTION_POINTER_DOWN:
                    finger(changed, Conqueror::TouchPhase::Began);
                    break;
                case AMOTION_EVENT_ACTION_MOVE:
                    for (size_t i = 0; i < count; ++i) finger(i, Conqueror::TouchPhase::Moved);
                    break;
                case AMOTION_EVENT_ACTION_UP:
                case AMOTION_EVENT_ACTION_POINTER_UP:
                    finger(changed, Conqueror::TouchPhase::Ended);
                    break;
                case AMOTION_EVENT_ACTION_CANCEL:
                    for (size_t i = 0; i < count; ++i) finger(i, Conqueror::TouchPhase::Canceled);
                    break;
                default:
                    break;
            }
            return;
        }
        if (event.Type == AINPUT_EVENT_TYPE_KEY)
        {
            const int32_t code = event.KeyCode, meta = event.Meta;
            const bool down = event.Action == AKEY_EVENT_ACTION_DOWN;
            const int button = MapGamepadButton(code);
            if (button >= 0)
            {
                s.Gamepad = true;
                SetPadButton(button, down);
                return;
            }
            if ((source & AINPUT_SOURCE_GAMEPAD) == AINPUT_SOURCE_GAMEPAD && code >= AKEYCODE_DPAD_UP && code <= AKEYCODE_DPAD_RIGHT)
            {
                s.Gamepad = true;
                const int dpad = code == AKEYCODE_DPAD_UP ? GLFW_GAMEPAD_BUTTON_DPAD_UP : code == AKEYCODE_DPAD_DOWN ? GLFW_GAMEPAD_BUTTON_DPAD_DOWN
                               : code == AKEYCODE_DPAD_LEFT ? GLFW_GAMEPAD_BUTTON_DPAD_LEFT : GLFW_GAMEPAD_BUTTON_DPAD_RIGHT;
                SetPadButton(dpad, down);
                return;
            }
            const int key = MapKey(code);
            if (!w || key == GLFW_KEY_UNKNOWN) return;
            SetKey(w, key, code, down, Mods(meta));
            if (down && w->CharCallback)
                if (unsigned int c = CharFor(code, meta))
                    w->CharCallback(w, c);
        }
    }

    void UpdateContentRect(GLFWwindow* w, bool notify)
    {
        if (!w) return;
        int cx = 0, cy = 0, cw = w->Width, ch = w->Height;
        if (s.App)
        {
            const ARect r = s.App->contentRect;
            if (r.right > r.left && r.bottom > r.top)
            {
                cx = std::clamp(r.left, 0, w->Width);
                cy = std::clamp(r.top, 0, w->Height);
                cw = std::clamp(r.right, 0, w->Width) - cx;
                ch = std::clamp(r.bottom, 0, w->Height) - cy;
                if (cw <= 0 || ch <= 0)
                {
                    cx = cy = 0;
                    cw = w->Width;
                    ch = w->Height;
                }
            }
        }
        const bool changed = cw != w->ContentW || ch != w->ContentH;
        w->ContentX = cx;
        w->ContentY = cy;
        w->ContentW = cw;
        w->ContentH = ch;
        if (changed && notify && w->SizeCallback)
            w->SizeCallback(w, cw, ch);
    }

    // Window size: the size of the EGL surface changes only after the next swap; in a free-form window (ChromeOS, desktop
    // mode, multi-window) the correct one is read from the ANativeWindow at resize time
    void SyncWindowSize(GLFWwindow* w)
    {
        if (!w || !s.App || !s.App->window)
            return;
        const int width = ANativeWindow_getWidth(s.App->window), height = ANativeWindow_getHeight(s.App->window);
        if (width > 0 && height > 0 && (width != w->Width || height != w->Height))
        {
            w->Width = width;
            w->Height = height;
            s.Mode.width = width;
            s.Mode.height = height;
        }
        UpdateContentRect(w, true);
    }

    bool CreateSurface(GLFWwindow* w)
    {
        if (!s.App || !s.App->window || s.Display == EGL_NO_DISPLAY) return false;
        w->Surface = eglCreateWindowSurface(s.Display, s.Config, s.App->window, nullptr);
        if (w->Surface == EGL_NO_SURFACE) return false;
        eglQuerySurface(s.Display, w->Surface, EGL_WIDTH, &w->Width);
        eglQuerySurface(s.Display, w->Surface, EGL_HEIGHT, &w->Height);
        s.Mode.width = w->Width;
        s.Mode.height = w->Height;
        UpdateContentRect(w, false);
        if (s.Current == w)
            eglMakeCurrent(s.Display, w->Surface, w->Surface, w->Context);
        return true;
    }

    void DestroySurface(GLFWwindow* w)
    {
        if (!w || w->Surface == EGL_NO_SURFACE) return;
        eglMakeCurrent(s.Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
        eglDestroySurface(s.Display, w->Surface);
        w->Surface = EGL_NO_SURFACE;
        s.SurfaceLost = false;
    }

    void HandleCommand(android_app* app, int32_t cmd)
    {
        switch (cmd)
        {
            case APP_CMD_INIT_WINDOW:
                // (the window may be gone again before the game reads this; glfwPollEvents tries again when the next one is there)
                if (s.Window && s.Window->Surface == EGL_NO_SURFACE && CreateSurface(s.Window) && s.Window->SizeCallback)
                    s.Window->SizeCallback(s.Window, s.Window->ContentW, s.Window->ContentH);
                break;
            case APP_CMD_TERM_WINDOW:
                DestroySurface(s.Window);
                break;
            case APP_CMD_WINDOW_RESIZED:
            case APP_CMD_CONFIG_CHANGED:
                if (s.Window && s.Window->Surface != EGL_NO_SURFACE)
                    SyncWindowSize(s.Window);
                break;
            case APP_CMD_CONTENT_RECT_CHANGED:
                UpdateContentRect(s.Window, true);
                break;
            case APP_CMD_GAINED_FOCUS: s.Focused = true; break;
            case APP_CMD_LOST_FOCUS: s.Focused = false; break;
            case APP_CMD_DESTROY:
                s.Destroy = true;
                if (s.Window)
                {
                    s.Window->ShouldClose = true;
                    if (s.Window->CloseCallback) s.Window->CloseCallback(s.Window);
                }
                break;
            default:
                break;
        }
        (void)app;
    }

    // Windows Android took back while the game was busy with a long frame (OnNativeWindowDestroyed): held until the game has let go of them
    std::vector<ANativeWindow*> s_GoneWindows;   // under the glue code's mutex
    void ReleaseGoneWindows()
    {
        pthread_mutex_lock(&s.App->mutex);
        std::erase_if(s_GoneWindows, [](ANativeWindow* window)
        {
            if (window == s.App->window)
                return false;
            ANativeWindow_release(window);
            return true;
        });
        pthread_mutex_unlock(&s.App->mutex);
    }

    // timeoutMs: 0 = no wait, -1 = until an event comes
    void PumpEvents(int timeoutMs)
    {
        if (!s.App) return;
        int events = 0;
        android_poll_source* source = nullptr;
        for (;;)
        {
            const int result = ALooper_pollOnce(timeoutMs, nullptr, &events, (void**)&source);
            timeoutMs = 0;
            if (result == ALOOPER_POLL_WAKE)
                continue;   // the UI thread took an input event: no more waiting, but the commands that are there are read
            if (result < 0)
                break;
            if (source) source->process(s.App, source);
            if (s.App->destroyRequested) { s.Destroy = true; break; }
        }
        ReleaseGoneWindows();
        std::vector<InputEvent> input;
        {
            std::lock_guard<std::mutex> lock(s_InputMutex);
            input.swap(s_Input);
        }
        for (const InputEvent& event : input)
            HandleInput(event);
    }

    bool InitDisplay()
    {
        if (s.Display != EGL_NO_DISPLAY) return true;
        s.Display = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        if (s.Display == EGL_NO_DISPLAY || !eglInitialize(s.Display, nullptr, nullptr)) return false;
        const EGLint attribs[] = {
            EGL_RENDERABLE_TYPE, 0x40 /* EGL_OPENGL_ES3_BIT */, EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
            EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_DEPTH_SIZE, 24, EGL_STENCIL_SIZE, 8, EGL_NONE,
        };
        EGLint count = 0;
        if (!eglChooseConfig(s.Display, attribs, &s.Config, 1, &count) || count == 0)
        {
            const EGLint fallback[] = { EGL_RENDERABLE_TYPE, 0x40, EGL_SURFACE_TYPE, EGL_WINDOW_BIT, EGL_DEPTH_SIZE, 16, EGL_NONE };
            if (!eglChooseConfig(s.Display, fallback, &s.Config, 1, &count) || count == 0) return false;
        }
        return true;
    }
}

namespace
{
    // The whole screen for the game (Unity: Hide Navigation Bar + Render outside safe area, both on by default): the navigation bar comes back for a
    // moment when swiped in from the edge, and the picture goes on beside the camera hole. Without it a black band stayed along the edges of
    // the screen. Android allows this only on its main thread: called from the activity's callbacks, which run there
    void HideSystemBars(ANativeActivity* activity)
    {
        JNIEnv* env = activity->env;
        const auto failed = [env]
        {
            if (!env->ExceptionCheck())
                return false;
            env->ExceptionClear();
            return true;
        };
        env->PushLocalFrame(24);
        const jclass activityClass = env->GetObjectClass(activity->clazz);
        const jobject window = env->CallObjectMethod(activity->clazz, env->GetMethodID(activityClass, "getWindow", "()Landroid/view/Window;"));
        if (!failed() && window)
        {
            const jclass windowClass = env->GetObjectClass(window);
            if (activity->sdkVersion >= 28)
            {
                const jobject attributes = env->CallObjectMethod(window, env->GetMethodID(windowClass, "getAttributes", "()Landroid/view/WindowManager$LayoutParams;"));
                const jclass attributesClass = env->GetObjectClass(attributes);
                const jfieldID mode = env->GetFieldID(attributesClass, "layoutInDisplayCutoutMode", "I");
                if (!failed() && env->GetIntField(attributes, mode) != 1)
                {
                    env->SetIntField(attributes, mode, 1);   // LAYOUT_IN_DISPLAY_CUTOUT_MODE_SHORT_EDGES
                    env->CallVoidMethod(window, env->GetMethodID(windowClass, "setAttributes", "(Landroid/view/WindowManager$LayoutParams;)V"), attributes);
                    failed();
                }
            }
            if (activity->sdkVersion >= 30)
            {
                env->CallVoidMethod(window, env->GetMethodID(windowClass, "setDecorFitsSystemWindows", "(Z)V"), JNI_FALSE);
                const jobject controller = failed() ? nullptr : env->CallObjectMethod(window, env->GetMethodID(windowClass, "getInsetsController", "()Landroid/view/WindowInsetsController;"));
                if (!failed() && controller)
                {
                    const jclass controllerClass = env->FindClass("android/view/WindowInsetsController"), typeClass = env->FindClass("android/view/WindowInsets$Type");
                    env->CallVoidMethod(controller, env->GetMethodID(controllerClass, "setSystemBarsBehavior", "(I)V"), 2);   // BEHAVIOR_SHOW_TRANSIENT_BARS_BY_SWIPE
                    env->CallVoidMethod(controller, env->GetMethodID(controllerClass, "hide", "(I)V"), env->CallStaticIntMethod(typeClass, env->GetStaticMethodID(typeClass, "systemBars", "()I")));
                    failed();
                }
            }
            else
            {
                const jobject view = env->CallObjectMethod(window, env->GetMethodID(windowClass, "getDecorView", "()Landroid/view/View;"));
                if (!failed() && view)
                {
                    // IMMERSIVE_STICKY | FULLSCREEN | HIDE_NAVIGATION and the three LAYOUT flags (the picture keeps its size when a bar comes back)
                    env->CallVoidMethod(view, env->GetMethodID(env->GetObjectClass(view), "setSystemUiVisibility", "(I)V"), 0x1000 | 0x4 | 0x2 | 0x100 | 0x200 | 0x400);
                    failed();
                }
            }
        }
        env->PopLocalFrame(nullptr);
    }

    // ---- The app's UI thread does not wait for the game. The glue code lets it wait for the game's next frame at every step into the background
    // (pause, stop, saved state, window), and at the start until the game's files are extracted. With frames of 4 s that was 16 s and
    // Android ended the game with "isn't responding" (28 December, the Android 16 emulator on GitHub)
    void Send(ANativeActivity* activity, int8_t command)
    {
        const auto* app = static_cast<const android_app*>(activity->instance);
        while (write(app->msgwrite, &command, sizeof(command)) < 0 && errno == EINTR) {}
    }
    bool IsCar(const android_app* app) { return app->config && AConfiguration_getUiModeType(app->config) == ACONFIGURATION_UI_MODE_TYPE_CAR; }

    void OnStart(ANativeActivity* activity) { Send(activity, APP_CMD_START); }
    void OnResume(ANativeActivity* activity) { Send(activity, APP_CMD_RESUME); }
    void OnPause(ANativeActivity* activity) { Send(activity, APP_CMD_PAUSE); }
    void OnStop(ANativeActivity* activity) { Send(activity, APP_CMD_STOP); }
    void* OnSaveInstanceState(ANativeActivity*, size_t* size)   // the engine keeps nothing there
    {
        *size = 0;
        return nullptr;
    }

    bool s_Car = false;
    void OnWindowFocusChanged(ANativeActivity* activity, int focused)
    {
        if (focused && !s_Car)
            HideSystemBars(activity);
        Send(activity, focused ? APP_CMD_GAINED_FOCUS : APP_CMD_LOST_FOCUS);
    }
    void OnNativeWindowCreated(ANativeActivity* activity, ANativeWindow* window)
    {
        if (!s_Car)
            HideSystemBars(activity);
        auto* app = static_cast<android_app*>(activity->instance);
        __android_log_print(ANDROID_LOG_INFO, "Conqueror", "window %p opened", (void*)window);
        pthread_mutex_lock(&app->mutex);
        app->pendingWindow = window;
        Send(activity, APP_CMD_INIT_WINDOW);
        pthread_mutex_unlock(&app->mutex);
    }
    void OnNativeWindowDestroyed(ANativeActivity* activity, ANativeWindow* window)
    {
        // The only wait: the game should not draw into the window any more. After 2 s the UI thread goes on, the game's reference keeps the
        // window in memory and EGL answers its last frame with an error
        auto* app = static_cast<android_app*>(activity->instance);
        timespec end{};
        clock_gettime(CLOCK_REALTIME, &end);
        end.tv_sec += 2;
        pthread_mutex_lock(&app->mutex);
        app->pendingWindow = nullptr;
        Send(activity, APP_CMD_TERM_WINDOW);
        while (app->window == window)
            if (pthread_cond_timedwait(&app->cond, &app->mutex, &end) == ETIMEDOUT)
            {
                if (app->window == window)
                {
                    ANativeWindow_acquire(window);
                    s_GoneWindows.push_back(window);
                }
                break;
            }
        const bool waiting = app->window == window;
        pthread_mutex_unlock(&app->mutex);
        __android_log_print(ANDROID_LOG_INFO, "Conqueror", "window %p closed%s", (void*)window, waiting ? ", the game is still in a frame" : "");
    }
}

namespace Conqueror::Android
{
    void TakeActivity(ANativeActivity* activity)
    {
        s_UILooper = ALooper_forThread();
        {
            std::lock_guard<std::mutex> lock(s_InputMutex);
            s_Input.clear();   // the process may outlive an activity
        }
        auto* app = static_cast<android_app*>(activity->instance);
        s_GlueApp = app;
        s_Car = IsCar(app);
        ANativeActivityCallbacks& callbacks = *activity->callbacks;
        callbacks.onStart = &OnStart;
        callbacks.onResume = &OnResume;
        callbacks.onPause = &OnPause;
        callbacks.onStop = &OnStop;
        callbacks.onSaveInstanceState = &OnSaveInstanceState;
        callbacks.onWindowFocusChanged = &OnWindowFocusChanged;
        callbacks.onNativeWindowCreated = &OnNativeWindowCreated;
        callbacks.onNativeWindowDestroyed = &OnNativeWindowDestroyed;
        callbacks.onInputQueueCreated = &OnInputQueueCreated;
        callbacks.onInputQueueDestroyed = &OnInputQueueDestroyed;
    }

    void SetApp(android_app* app)
    {
        s.App = app;
        app->onAppCmd = &HandleCommand;
        clock_gettime(CLOCK_MONOTONIC, &s.Start);
        // Game: fullscreen, the screen must not dim while playing. In a car (Android Automotive) the system bars
        // cannot be hidden: the window goes into the area between the bars (otherwise the bottom of the game stays
        // behind the bars)
        if (app->activity)
            ANativeActivity_setWindowFlags(app->activity, AWINDOW_FLAG_KEEP_SCREEN_ON | (IsCar(app) ? 0 : AWINDOW_FLAG_FULLSCREEN), 0);
    }

    android_app* GetApp() { return s.App; }

    std::string FilesDirectory()
    {
        return s.App && s.App->activity && s.App->activity->internalDataPath ? s.App->activity->internalDataPath : "/data/local/tmp";
    }


    bool DestroyRequested() { return s.Destroy; }

    bool OutputViewport(int& x, int& y, int& width, int& height)
    {
        const GLFWwindow* w = s.Window;
        if (!w || (w->ContentW == w->Width && w->ContentH == w->Height))
            return false;
        x = w->ContentX;
        y = w->Height - (w->ContentY + w->ContentH);
        width = w->ContentW;
        height = w->ContentH;
        return true;
    }

    bool ExtractAssets(const std::string& destination)
    {
        if (!s.App || !s.App->activity) return false;
        AAssetManager* mgr = s.App->activity->assetManager;
        AAsset* list = AAssetManager_open(mgr, "cq_files.txt", AASSET_MODE_BUFFER);
        if (!list) { LogInfo("cq_files.txt missing in APK assets%s"); return false; }
        std::string manifest((const char*)AAsset_getBuffer(list), (size_t)AAsset_getLength(list));
        AAsset_close(list);
        const std::string version = manifest.substr(0, manifest.find('\n'));
        namespace fs = std::filesystem;
        std::error_code ec;
        fs::create_directories(destination, ec);
        {
            std::ifstream stamp(destination + "/.cq_assets_version");
            std::string have;
            std::getline(stamp, have);
            if (have == version) return true;
        }
        size_t pos = manifest.find('\n');
        int extracted = 0;
        while (pos != std::string::npos && pos + 1 < manifest.size())
        {
            const size_t end = manifest.find('\n', pos + 1);
            const std::string rel = manifest.substr(pos + 1, (end == std::string::npos ? manifest.size() : end) - pos - 1);
            pos = end;
            if (rel.empty()) continue;
            AAsset* a = AAssetManager_open(mgr, rel.c_str(), AASSET_MODE_STREAMING);
            if (!a) continue;
            const fs::path out = fs::path(destination) / rel;
            fs::create_directories(out.parent_path(), ec);
            std::ofstream f(out, std::ios::binary);
            char buf[64 * 1024];
            int n;
            while ((n = AAsset_read(a, buf, sizeof(buf))) > 0)
                f.write(buf, n);
            AAsset_close(a);
            ++extracted;
        }
        std::ofstream(destination + "/.cq_assets_version") << version << "\n";
        __android_log_print(ANDROID_LOG_INFO, "Conqueror", "Extracted %d asset files to %s", extracted, destination.c_str());
        return true;
    }
}

// ══════════════════════════════════════════ GLFW API
extern "C"
{
    int glfwInit(void)
    {
        if (s.Start.tv_sec == 0 && s.Start.tv_nsec == 0)
            clock_gettime(CLOCK_MONOTONIC, &s.Start);
        s.Mode.refreshRate = 60;
        s.Mode.redBits = s.Mode.greenBits = s.Mode.blueBits = 8;
        return GLFW_TRUE;
    }

    void glfwTerminate(void)
    {
        if (s.Window) glfwDestroyWindow(s.Window);
        if (s.Display != EGL_NO_DISPLAY) eglTerminate(s.Display);
        s.Display = EGL_NO_DISPLAY;
    }

    GLFWerrorfun glfwSetErrorCallback(GLFWerrorfun callback)
    {
        GLFWerrorfun prev = s.ErrorCallback;
        s.ErrorCallback = callback;
        return prev;
    }

    int glfwGetPlatform(void) { return GLFW_PLATFORM_NULL; }

    void glfwDefaultWindowHints(void)
    {
        s.ClientApi = GLFW_OPENGL_ES_API;
        s.MinorHint = 2;
    }

    void glfwWindowHint(int hint, int value)
    {
        if (hint == GLFW_CONTEXT_VERSION_MINOR && s.ClientApi == GLFW_OPENGL_ES_API) s.MinorHint = value;
        if (hint == GLFW_CLIENT_API && value == GLFW_OPENGL_ES_API) s.ClientApi = value;
    }

    void glfwWindowHintString(int, const char*) {}

    GLFWwindow* glfwCreateWindow(int, int, const char*, GLFWmonitor*, GLFWwindow*)
    {
        if (s.Window) return nullptr;   // a single window
        // Wait for the activity window
        while (s.App && !s.App->window && !s.Destroy)
            PumpEvents(-1);
        // Every step can fail for a moment while the phone is busy with the app's first start (display, context) or takes the window away
        // to turn the screen (surface): the game ended at once with "Could not create the window" and opened at the second try. Tried
        // again for 10 s; without a window (the player left the game) it waits until it is back
        auto* w = new GLFWwindow();
        const char* step = "";
        auto attempt = [&]
        {
            step = "display / configuration";
            if (!InitDisplay()) return false;
            step = "OpenGL ES 3 context";
            for (int minor = std::max(s.MinorHint, 2); minor >= 0 && w->Context == EGL_NO_CONTEXT; --minor)
            {
                const EGLint ctx[] = { 0x3098 /* EGL_CONTEXT_MAJOR_VERSION */, 3, 0x30FB /* EGL_CONTEXT_MINOR_VERSION */, minor, EGL_NONE };
                w->Context = eglCreateContext(s.Display, s.Config, EGL_NO_CONTEXT, ctx);
            }
            if (w->Context == EGL_NO_CONTEXT) return false;
            step = "window surface";
            return CreateSurface(w);
        };
        bool ready = false;
        for (int tries = 0; !(ready = attempt());)
        {
            const EGLint error = eglGetError();
            const bool window = s.App && s.App->window;
            if (tries == 0 || tries == 500)
                CQ_CORE_WARN("[Android] {0} failed (EGL error {1:#x}, window {2}), trying again", step, (unsigned)error, window ? "there" : "gone");
            if (s.Destroy || !s.App || (window && ++tries > 500))
                break;
            PumpEvents(window ? 20 : -1);
        }
        if (!ready)
        {
            CQ_CORE_ERROR("[Android] No window: {0}", step);
            if (w->Context != EGL_NO_CONTEXT) eglDestroyContext(s.Display, w->Context);
            delete w;
            return nullptr;
        }
        s.Window = w;
        return w;
    }

    void glfwDestroyWindow(GLFWwindow* w)
    {
        if (!w) return;
        DestroySurface(w);
        if (w->Context != EGL_NO_CONTEXT) eglDestroyContext(s.Display, w->Context);
        if (s.Window == w) s.Window = nullptr;
        if (s.Current == w) s.Current = nullptr;
        delete w;
    }

    int glfwWindowShouldClose(GLFWwindow* w) { return w && (w->ShouldClose || s.Destroy) ? GLFW_TRUE : GLFW_FALSE; }
    void glfwSetWindowShouldClose(GLFWwindow* w, int value) { if (w) w->ShouldClose = value != 0; }

    void glfwMakeContextCurrent(GLFWwindow* w)
    {
        s.Current = w;
        if (w) eglMakeCurrent(s.Display, w->Surface, w->Surface, w->Context);
        else eglMakeCurrent(s.Display, EGL_NO_SURFACE, EGL_NO_SURFACE, EGL_NO_CONTEXT);
    }

    GLFWwindow* glfwGetCurrentContext(void) { return s.Current; }

    void glfwSwapBuffers(GLFWwindow* w)
    {
        if (!w || w->Surface == EGL_NO_SURFACE || eglSwapBuffers(s.Display, w->Surface))
            return;
        // A surface that failed once stays broken: back from the background the game went on drawing into it without a picture (28 December, the Android 9
        // emulator on GitHub). glfwPollEvents opens a new one: until then the context stays current for what the frame still does
        const EGLint error = eglGetError();
        if (error == EGL_BAD_SURFACE || error == EGL_BAD_NATIVE_WINDOW)
            s.SurfaceLost = true;
    }

    void glfwSwapInterval(int interval)
    {
        if (s.Display != EGL_NO_DISPLAY) eglSwapInterval(s.Display, interval);
    }

    // In EGL 1.4 eglGetProcAddress does not have to return the core GLES functions: from libGLESv3 first
    GLFWglproc glfwGetProcAddress(const char* name)
    {
        static void* gles = dlopen("libGLESv3.so", RTLD_NOW | RTLD_LOCAL);
        if (gles)
            if (void* p = dlsym(gles, name))
                return (GLFWglproc)p;
        return (GLFWglproc)eglGetProcAddress(name);
    }

    void glfwPollEvents(void)
    {
        BeginFrame();
        PumpEvents(0);
        if (std::exchange(s.SurfaceLost, false) && s.Window && s.Window->Surface != EGL_NO_SURFACE)
        {
            static int s_Logged = 0;
            if (s_Logged++ < 8)
                __android_log_print(ANDROID_LOG_INFO, "Conqueror", "the window's surface is lost, a new one is opened");
            DestroySurface(s.Window);
        }
        // In the background (no surface): wait until the window comes back or quitting is requested
        while (s.Window && s.Window->Surface == EGL_NO_SURFACE && !s.Destroy)
        {
            // The new window's surface can fail in the same way (glfwCreateWindow): the game stayed black then, no further event came
            const bool window = s.App && s.App->window;
            if (window && CreateSurface(s.Window))
            {
                if (s.Window->SizeCallback) s.Window->SizeCallback(s.Window, s.Window->ContentW, s.Window->ContentH);
                break;
            }
            PumpEvents(window ? 20 : -1);
        }
    }

    void glfwWaitEvents(void) { PumpEvents(-1); }

    void glfwSetWindowUserPointer(GLFWwindow* w, void* p) { if (w) w->User = p; }
    void* glfwGetWindowUserPointer(GLFWwindow* w) { return w ? w->User : nullptr; }

    void glfwGetWindowSize(GLFWwindow* w, int* width, int* height)
    {
        if (width) *width = w ? w->ContentW : 0;
        if (height) *height = w ? w->ContentH : 0;
    }
    void glfwGetFramebufferSize(GLFWwindow* w, int* width, int* height) { glfwGetWindowSize(w, width, height); }
    void glfwGetWindowPos(GLFWwindow*, int* x, int* y) { if (x) *x = 0; if (y) *y = 0; }
    void glfwSetWindowPos(GLFWwindow*, int, int) {}
    void glfwSetWindowSize(GLFWwindow*, int, int) {}
    void glfwSetWindowTitle(GLFWwindow*, const char*) {}
    void glfwSetWindowIcon(GLFWwindow*, int, const GLFWimage*) {}
    void glfwSetWindowAttrib(GLFWwindow*, int, int) {}
    void glfwSetWindowMonitor(GLFWwindow*, GLFWmonitor*, int, int, int, int, int) {}
    GLFWmonitor* glfwGetPrimaryMonitor(void) { return &s.Monitor; }
    void glfwGetMonitorPos(GLFWmonitor*, int* x, int* y) { if (x) *x = 0; if (y) *y = 0; }
    const GLFWvidmode* glfwGetVideoMode(GLFWmonitor*) { return &s.Mode; }
    int glfwGetWindowAttrib(GLFWwindow*, int attrib) { return attrib == GLFW_FOCUSED ? (s.Focused ? GLFW_TRUE : GLFW_FALSE) : 0; }

    GLFWkeyfun glfwSetKeyCallback(GLFWwindow* w, GLFWkeyfun cb) { GLFWkeyfun p = w->KeyCallback; w->KeyCallback = cb; return p; }
    GLFWcharfun glfwSetCharCallback(GLFWwindow* w, GLFWcharfun cb) { GLFWcharfun p = w->CharCallback; w->CharCallback = cb; return p; }
    GLFWmousebuttonfun glfwSetMouseButtonCallback(GLFWwindow* w, GLFWmousebuttonfun cb) { GLFWmousebuttonfun p = w->MouseButtonCallback; w->MouseButtonCallback = cb; return p; }
    GLFWcursorposfun glfwSetCursorPosCallback(GLFWwindow* w, GLFWcursorposfun cb) { GLFWcursorposfun p = w->CursorPosCallback; w->CursorPosCallback = cb; return p; }
    GLFWscrollfun glfwSetScrollCallback(GLFWwindow* w, GLFWscrollfun cb) { GLFWscrollfun p = w->ScrollCallback; w->ScrollCallback = cb; return p; }
    GLFWwindowsizefun glfwSetWindowSizeCallback(GLFWwindow* w, GLFWwindowsizefun cb) { GLFWwindowsizefun p = w->SizeCallback; w->SizeCallback = cb; return p; }
    GLFWwindowclosefun glfwSetWindowCloseCallback(GLFWwindow* w, GLFWwindowclosefun cb) { GLFWwindowclosefun p = w->CloseCallback; w->CloseCallback = cb; return p; }

    int glfwGetKey(GLFWwindow* w, int key) { return w && key >= 0 && key <= GLFW_KEY_LAST ? w->Keys[key] : GLFW_RELEASE; }
    int glfwGetMouseButton(GLFWwindow* w, int button) { return w && button >= 0 && button <= GLFW_MOUSE_BUTTON_LAST ? w->Mouse[button] : GLFW_RELEASE; }
    void glfwGetCursorPos(GLFWwindow* w, double* x, double* y)
    {
        if (x) *x = w ? w->CursorX : 0.0;
        if (y) *y = w ? w->CursorY : 0.0;
    }
    void glfwSetCursorPos(GLFWwindow* w, double x, double y) { if (w) { w->CursorX = x; w->CursorY = y; } }
    void glfwSetInputMode(GLFWwindow*, int, int) {}
    int glfwRawMouseMotionSupported(void) { return GLFW_FALSE; }

    double glfwGetTime(void)
    {
        timespec now{};
        clock_gettime(CLOCK_MONOTONIC, &now);
        return (double)(now.tv_sec - s.Start.tv_sec) + (double)(now.tv_nsec - s.Start.tv_nsec) * 1e-9;
    }
    uint64_t glfwGetTimerValue(void)
    {
        timespec now{};
        clock_gettime(CLOCK_MONOTONIC, &now);
        return (uint64_t)now.tv_sec * 1000000000ull + (uint64_t)now.tv_nsec;
    }
    uint64_t glfwGetTimerFrequency(void) { return 1000000000ull; }

    int glfwJoystickPresent(int jid) { return jid == GLFW_JOYSTICK_1 && s.Gamepad ? GLFW_TRUE : GLFW_FALSE; }
    int glfwJoystickIsGamepad(int jid) { return glfwJoystickPresent(jid); }
    const char* glfwGetJoystickName(int jid) { return glfwJoystickPresent(jid) ? "Android Gamepad" : nullptr; }
    const char* glfwGetGamepadName(int jid) { return glfwGetJoystickName(jid); }
    const unsigned char* glfwGetJoystickButtons(int jid, int* count)
    {
        if (!glfwJoystickPresent(jid)) { if (count) *count = 0; return nullptr; }
        if (count) *count = GLFW_GAMEPAD_BUTTON_LAST + 1;
        return s.Buttons;
    }
    const float* glfwGetJoystickAxes(int jid, int* count)
    {
        if (!glfwJoystickPresent(jid)) { if (count) *count = 0; return nullptr; }
        if (count) *count = GLFW_GAMEPAD_AXIS_LAST + 1;
        return s.Axes;
    }
    int glfwGetGamepadState(int jid, GLFWgamepadstate* state)
    {
        if (!glfwJoystickPresent(jid) || !state) return GLFW_FALSE;
        std::memcpy(state->buttons, s.Buttons, sizeof(state->buttons));
        std::memcpy(state->axes, s.Axes, sizeof(state->axes));
        return GLFW_TRUE;
    }

    // ── The rest of the functions the ImGui GLFW back end uses (no cursor, clipboard or multi-monitor on
    // Android)
    int glfwGetError(const char** description)
    {
        if (description) *description = nullptr;
        return GLFW_NO_ERROR;
    }
    const char* glfwGetVersionString(void) { return "3.4.0 Android (Conqueror NativeActivity/EGL)"; }
    GLFWcursor* glfwCreateCursor(const GLFWimage*, int, int) { return nullptr; }
    GLFWcursor* glfwCreateStandardCursor(int) { return nullptr; }
    void glfwDestroyCursor(GLFWcursor*) {}
    void glfwSetCursor(GLFWwindow*, GLFWcursor*) {}
    int glfwGetInputMode(GLFWwindow*, int mode) { return mode == GLFW_CURSOR ? GLFW_CURSOR_NORMAL : GLFW_FALSE; }
    const char* glfwGetKeyName(int, int) { return nullptr; }
    const char* glfwGetClipboardString(GLFWwindow*) { return s.Clipboard.c_str(); }
    void glfwSetClipboardString(GLFWwindow*, const char* text) { s.Clipboard = text ? text : ""; }
    void glfwFocusWindow(GLFWwindow*) {}
    void glfwRestoreWindow(GLFWwindow*) {}
    void glfwShowWindow(GLFWwindow*) {}
    void glfwHideWindow(GLFWwindow*) {}   // a single fullscreen window: extra windows (the Window component) do not open on this platform
    void glfwSetWindowOpacity(GLFWwindow*, float) {}
    GLFWmonitor** glfwGetMonitors(int* count)
    {
        static GLFWmonitor* monitors[1] = { &s.Monitor };
        if (count) *count = 1;
        return monitors;
    }
    void glfwGetMonitorWorkarea(GLFWmonitor*, int* x, int* y, int* width, int* height)
    {
        if (x) *x = 0;
        if (y) *y = 0;
        if (width) *width = s.Mode.width;
        if (height) *height = s.Mode.height;
    }
    // Screen density (160 dpi = 1.0): the ImGui and UI scale
    void glfwGetMonitorContentScale(GLFWmonitor*, float* xscale, float* yscale)
    {
        const float scale = DensityScale();
        if (xscale) *xscale = scale;
        if (yscale) *yscale = scale;
    }
    void glfwGetWindowContentScale(GLFWwindow*, float* xscale, float* yscale) { glfwGetMonitorContentScale(nullptr, xscale, yscale); }
    GLFWdropfun glfwSetDropCallback(GLFWwindow*, GLFWdropfun) { return nullptr; }
    GLFWcursorenterfun glfwSetCursorEnterCallback(GLFWwindow*, GLFWcursorenterfun) { return nullptr; }
    GLFWwindowfocusfun glfwSetWindowFocusCallback(GLFWwindow*, GLFWwindowfocusfun) { return nullptr; }
    GLFWwindowposfun glfwSetWindowPosCallback(GLFWwindow*, GLFWwindowposfun) { return nullptr; }
    GLFWmonitorfun glfwSetMonitorCallback(GLFWmonitorfun) { return nullptr; }
    int glfwVulkanSupported(void) { return GLFW_FALSE; }
    // No Vulkan surface (OpenGL ES on Android): VK_ERROR_EXTENSION_NOT_PRESENT
    int glfwCreateWindowSurface(void*, GLFWwindow*, const void*, void*) { return -7; }
}

#endif
