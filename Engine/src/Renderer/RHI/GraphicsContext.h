#pragma once

namespace Conqueror
{
    class GraphicsContext
    {
    public:
        virtual ~GraphicsContext() = default;

        // false: the back end could not start on this system (the window is rebuilt with OpenGL)
        virtual bool Init() = 0;
        virtual void SwapBuffers() = 0;
        virtual void SetVSync(bool enabled) { (void)enabled; }
        virtual const char* GetName() const = 0;

        static GraphicsContext* Create(void* window);
    };
}
