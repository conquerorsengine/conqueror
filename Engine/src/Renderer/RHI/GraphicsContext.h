#pragma once

#include <cstddef>
#include <cstdint>

struct GLFWwindow;

namespace Conqueror
{
    // What a further window shows, measured before it is presented (tests): average brightness (0-255) of the middle half and of its upper and lower part,
    // and how much more blue than red there is
    struct WindowProbe
    {
        float Mean = -1.0f, Top = -1.0f, Bottom = -1.0f, Blue = -1000.0f;

        // Four bytes per pixel, red first (blueFirst: blue first); bottomUp: the first row is the lowest one
        void Measure(const uint8_t* pixels, uint32_t width, uint32_t height, size_t rowBytes, bool bottomUp, bool blueFirst);
    };

    class GraphicsContext
    {
    public:
        virtual ~GraphicsContext() = default;

        // false: the back end could not start on this system (the window is rebuilt with OpenGL)
        virtual bool Init() = 0;
        virtual void SwapBuffers() = 0;
        virtual void SetVSync(bool enabled) { (void)enabled; }
        virtual const char* GetName() const = 0;

        // Further windows of the program (GameWindowComponent). OpenGL: such a window has a context of its own that shares the textures, the component draws
        // in it. The other back ends show a texture (its name in the GL layer, row 0 = bottom; 0: black) in the window themselves. They never wait for the
        // window's display: while it is not ready the window keeps its picture (false)
        virtual bool HasWindowContexts() const { return false; }
        virtual bool ShowInWindow(GLFWwindow* window, uint32_t texture, WindowProbe* probe) { (void)window; (void)texture; (void)probe; return false; }
        // Before the window is destroyed
        virtual void ReleaseWindow(GLFWwindow* window) { (void)window; }

        static GraphicsContext* Create(void* window);
    };
}
