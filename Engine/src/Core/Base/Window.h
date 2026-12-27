#pragma once

#include "Core/Base/Base.h"
#include "Core/Events/Event.h"

#include <string>
#include <functional>

namespace Conqueror
{
    class GraphicsContext;

    struct WindowProps
    {
        std::string Title;
        uint32_t Width;
        uint32_t Height;
        bool Maximized = false;
        bool Visible = true;   // false: the window is created hidden (editor: only the splash window shows while the project loads, 270)

        WindowProps(const std::string& title = "Conqueror Engine",
                   uint32_t width = 1920,
                   uint32_t height = 1080)
            : Title(title), Width(width), Height(height)
        {
        }
    };

    class CQ_API Window
    {
    public:
        using EventCallbackFn = std::function<void(Event&)>;

        virtual ~Window() = default;

        virtual void OnUpdate() = 0;

        virtual uint32_t GetWidth() const = 0;
        virtual uint32_t GetHeight() const = 0;

        virtual void SetEventCallback(const EventCallbackFn& callback) = 0;
        virtual void SetVSync(bool enabled) = 0;
        virtual bool IsVSync() const = 0;

        // Built-game window settings (Player Settings)
        virtual void SetTitle(const std::string& title) { (void)title; }
        // 0 windowed, 1 borderless full-screen window, 2 exclusive full screen
        virtual void SetFullscreenMode(int mode) { (void)mode; }
        virtual void SetResizable(bool resizable) { (void)resizable; }
        virtual bool SetIcon(const std::string& pngPath) { (void)pngPath; return false; }
        // Shows a window that started hidden (WindowProps::Visible = false): the Launcher shows itself when its first frame is drawn
        virtual void Show() {}
        // Hides the window at once (Windows Launcher: the moment the editor is started, the Launcher's slow shut-down must not stay on screen behind the editor's card)
        virtual void Hide() {}

        virtual void* GetNativeWindow() const = 0;
        virtual GraphicsContext* GetGraphicsContext() const { return nullptr; }

        static Window* Create(const WindowProps& props = WindowProps());
    };
}
