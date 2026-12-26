#include "OpenGLRendererAPI.h"
#include "Renderer/PassSplit.h"
#include "Core/Base/Base.h"
#include "Core/Logging/Log.h"
#include "Renderer/RHI/VertexArray.h"

#include <glad/glad.h>

#include <cstdlib>
#include <cstring>

namespace Conqueror
{
    void OpenGLMessageCallback(
        [[maybe_unused]] unsigned source,
        [[maybe_unused]] unsigned type,
        [[maybe_unused]] unsigned id,
        unsigned severity,
        [[maybe_unused]] int length,
        const char* message,
        [[maybe_unused]] const void* userParam)
    {
        // The message is not passed as a format string (GL messages containing {} would throw a fmt exception). GL errors
        // produce no crash dump: a critical log + a file dialog would freeze the engine. The shader compiler's warnings (Mesa
        // reports them with high severity, e.g. "used uninitialized" in FSR 2's passes compiled at run time) are not errors:
        // they must not show as red errors in the console
        if (message && std::strstr(message, ": warning:"))
        {
            CQ_CORE_WARN("[GL] {0}", message);
            return;
        }
        switch (severity)
        {
            case GL_DEBUG_SEVERITY_HIGH:         CQ_CORE_ERROR("[GL] {0}", message); return;
            case GL_DEBUG_SEVERITY_MEDIUM:       CQ_CORE_WARN("[GL] {0}", message); return;
            case GL_DEBUG_SEVERITY_LOW:
            case GL_DEBUG_SEVERITY_NOTIFICATION:
            default:
                // CQ_GL_DEBUG=2: the driver's info messages go to the Log too (radeonsi's "Shader Stats" for every compiled shader: VGPRs, wave
                // count)
                if (userParam)
                    CQ_CORE_INFO("[GL] {0}", message);
                else
                    CQ_CORE_TRACE("[GL] {0}", message);
                return;
        }
    }

    void OpenGLRendererAPI::Init()
    {
        bool debugOutput = false;
        #ifdef CQ_DEBUG
            debugOutput = true;
        #endif
        // In release builds too: CQ_GL_DEBUG=1 (performance / API warnings to the Log panel); CQ_GL_DEBUG=2 with the driver's info
        // messages
        bool verbose = false;
        if (const char* dbg = std::getenv("CQ_GL_DEBUG"); dbg && (dbg[0] == '1' || dbg[0] == '2'))
        {
            debugOutput = true;
            verbose = dbg[0] == '2';
        }
        if (debugOutput && glDebugMessageCallback)
        {
            glEnable(GL_DEBUG_OUTPUT);
            glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            static int s_Verbose = 1;
            glDebugMessageCallback(OpenGLMessageCallback, verbose ? &s_Verbose : nullptr);

            if (!verbose)
                glDebugMessageControl(GL_DONT_CARE, GL_DONT_CARE, GL_DEBUG_SEVERITY_NOTIFICATION, 0, NULL, GL_FALSE);
            CQ_CORE_INFO("[GL] Debug output enabled");
        }

        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        glEnable(GL_DEPTH_TEST);
        glEnable(GL_LINE_SMOOTH);
        
        // Enable MSAA (Multi-Sample Anti-Aliasing)
        glEnable(GL_MULTISAMPLE);
    }

    void OpenGLRendererAPI::SetViewport(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
    {
        glViewport(x, y, width, height);
    }

    void OpenGLRendererAPI::SetClearColor(const glm::vec4& color)
    {
        glClearColor(color.r, color.g, color.b, color.a);
    }

    void OpenGLRendererAPI::Clear()
    {
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    }

    void OpenGLRendererAPI::DrawIndexed(const std::shared_ptr<VertexArray>& vertexArray, uint32_t indexCount)
    {
        vertexArray->Bind();
        uint32_t count = indexCount ? indexCount : vertexArray->GetIndexBuffer()->GetCount();
        PassSplit::BeforeDraw(vertexArray.get());
        glDrawElements(GL_TRIANGLES, count, GL_UNSIGNED_INT, nullptr);
    }

    void OpenGLRendererAPI::DrawLines(const std::shared_ptr<VertexArray>& vertexArray, uint32_t vertexCount)
    {
        vertexArray->Bind();
        PassSplit::BeforeDraw(vertexArray.get());
        glDrawArrays(GL_LINES, 0, vertexCount);
    }

    void OpenGLRendererAPI::SetLineWidth(float width)
    {
        // In the core profile the only portable line width is 1.0; larger values are deprecated and
        // the driver prints a warning on every call. Remove the cause: clamp it (one line of info
        // the first time).
        if (width != 1.0f)
        {
            static bool s_Warned = false;
            if (!s_Warned)
            {
                s_Warned = true;
                CQ_CORE_WARN("OpenGL core profile only supports line width 1.0; clamping {0}", width);
            }
            width = 1.0f;
        }
        glLineWidth(width);
    }
}
