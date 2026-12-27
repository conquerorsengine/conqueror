#include "GraphicsContext.h"
#include "Core/Base/Base.h"
#include "Renderer/GraphicsAPIs/OpenGL/OpenGLContext.h"
#include "Renderer/Renderer.h"

#include <algorithm>
#ifdef CQ_VULKAN_ENABLED
    #include "Renderer/GraphicsAPIs/Vulkan/VulkanContext.h"
#endif
#ifdef CQ_METAL_ENABLED
    #include "Renderer/GraphicsAPIs/Metal/MetalContext.h"
#endif
#ifdef CQ_WEBGPU_ENABLED
    #include "Renderer/GraphicsAPIs/WebGPU/WebGPUContext.h"
#endif
#ifdef CQ_D3D12_ENABLED
    #include "Renderer/GraphicsAPIs/DirectX/D3D12/D3D12Context.h"
#endif
#ifdef CQ_D3D11_ENABLED
    #include "Renderer/GraphicsAPIs/DirectX/D3D11/D3D11Context.h"
#endif

namespace Conqueror
{
    GraphicsContext* GraphicsContext::Create(void* window)
    {
        switch (Renderer::GetAPI())
        {
            case RendererAPI::API::None:    CQ_CORE_ASSERT(false, "RendererAPI::None is currently not supported!"); return nullptr;
            case RendererAPI::API::OpenGL:
            case RendererAPI::API::Vulkan:
#ifdef CQ_VULKAN_ENABLED
                if (RendererAPI::GetBackend() == RendererAPI::Backend::Vulkan)
                    return new VulkanContext(static_cast<GLFWwindow*>(window));
#endif
#ifdef CQ_METAL_ENABLED
                if (RendererAPI::GetBackend() == RendererAPI::Backend::Metal)
                    return new MetalContext(static_cast<GLFWwindow*>(window));
#endif
#ifdef CQ_WEBGPU_ENABLED
                if (RendererAPI::GetBackend() == RendererAPI::Backend::WebGPU)
                    return new WebGPUContext(static_cast<GLFWwindow*>(window));
#endif
#ifdef CQ_D3D12_ENABLED
                if (RendererAPI::GetBackend() == RendererAPI::Backend::Direct3D12)
                    return new D3D12Context(static_cast<GLFWwindow*>(window));
#endif
#ifdef CQ_D3D11_ENABLED
                if (RendererAPI::GetBackend() == RendererAPI::Backend::Direct3D11)
                    return new D3D11Context(static_cast<GLFWwindow*>(window));
#endif
                return new OpenGLContext(static_cast<GLFWwindow*>(window));
        }

        CQ_CORE_ASSERT(false, "Unknown RendererAPI!");
        return nullptr;
    }

    void WindowProbe::Measure(const uint8_t* pixels, uint32_t width, uint32_t height, size_t rowBytes, bool bottomUp, bool blueFirst)
    {
        const uint32_t x0 = width / 4, y0 = height / 4, w = std::max(1u, width / 2), h = std::max(2u, height / 2);
        double part[2] = {}, blue = 0.0;
        for (uint32_t y = 0; y < h; ++y)
            for (uint32_t x = x0; x < x0 + w; ++x)
            {
                const uint8_t* p = pixels + std::min(y0 + y, height - 1) * rowBytes + (size_t)x * 4;
                part[y < h / 2 ? 0 : 1] += (p[0] + p[1] + p[2]) / 3.0;
                blue += blueFirst ? p[0] - p[2] : p[2] - p[0];
            }
        const double first = part[0] / ((double)w * (h / 2)), second = part[1] / ((double)w * (h - h / 2));
        Mean = (float)((part[0] + part[1]) / ((double)w * h));
        Blue = (float)(blue / ((double)w * h));
        Top = (float)(bottomUp ? second : first);
        Bottom = (float)(bottomUp ? first : second);
    }
}
