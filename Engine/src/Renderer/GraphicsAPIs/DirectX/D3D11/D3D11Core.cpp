#ifdef CQ_D3D11_ENABLED

#include "D3D11Core.h"
#include "DxShaderPrewarm.h"
#include "Core/Logging/Log.h"
#include "Renderer/RHI/GraphicsContext.h"
#include "../Common/DxShared.h"

#define GLFW_EXPOSE_NATIVE_WIN32
#include <GLFW/glfw3.h>
#include <GLFW/glfw3native.h>

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace Conqueror::DX
{
    namespace
    {
        const char* kBlitHLSL = R"(
Texture2D g_Src : register(t0);
SamplerState g_Smp : register(s0);
struct VSOut { float4 Pos : SV_Position; float2 UV : TEXCOORD0; };
VSOut VSMain(uint id : SV_VertexID)
{
    VSOut o;
    float2 p = float2((id << 1) & 2, id & 2);
    o.Pos = float4(p * float2(2.0, -2.0) + float2(-1.0, 1.0), 0.0, 1.0);
    o.UV = float2(p.x, 1.0 - p.y);   // GL orientation (row 0 = bottom) -> screen (row 0 = top)
    return o;
}
float4 PSMain(VSOut i) : SV_Target { return float4(g_Src.SampleLevel(g_Smp, i.UV, 0).rgb, 1.0); }
)";

        std::string Narrow(const wchar_t* w)
        {
            std::string out;
            if (!w)
                return out;
            const int len = WideCharToMultiByte(CP_UTF8, 0, w, -1, nullptr, 0, nullptr, nullptr);
            if (len > 1)
            {
                out.resize((size_t)len - 1);
                WideCharToMultiByte(CP_UTF8, 0, w, -1, out.data(), len, nullptr, nullptr);
            }
            return out;
        }

        void FramebufferSize(GLFWwindow* window, uint32_t& width, uint32_t& height)
        {
            int w = 0, h = 0;
            glfwGetFramebufferSize(window, &w, &h);
            width = (uint32_t)std::max(w, 1);
            height = (uint32_t)std::max(h, 1);
        }

        template <typename T>
        void Release(T*& p)
        {
            if (p)
            {
                p->Release();
                p = nullptr;
            }
        }
    }

    Core& Core::Get()
    {
        static Core s;
        return s;
    }

    bool Core::CompileHLSL(const std::string& source, const char* name, const char* entry, const char* target, std::vector<uint8_t>& out, std::string& errors)
    {
        return DXCommon::CompileHLSL(source, name, entry, target, out, errors);
    }

    bool Core::Init(GLFWwindow* window, std::string& error)
    {
        m_Window = window;
        m_Main.Window = window;
        m_Main.Hwnd = glfwGetWin32Window(window);
        if (!m_Main.Hwnd)
        {
            error = "No Win32 window handle";
            return false;
        }

        UINT flags = D3D11_CREATE_DEVICE_BGRA_SUPPORT;
        if (const char* dbg = std::getenv("CQ_D3D_DEBUG"); dbg && dbg[0] == '1')
            flags |= D3D11_CREATE_DEVICE_DEBUG;
        const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
        HRESULT hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels, 2, D3D11_SDK_VERSION, &m_Device, &m_FeatureLevel, &m_Context);
        if (hr == E_INVALIDARG)   // runtime that does not know 11.1
            hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels + 1, 1, D3D11_SDK_VERSION, &m_Device, &m_FeatureLevel, &m_Context);
        if (FAILED(hr) && (flags & D3D11_CREATE_DEVICE_DEBUG))
        {
            CQ_CORE_WARN("[D3D11] Debug layer unavailable, creating a release device");
            flags &= ~D3D11_CREATE_DEVICE_DEBUG;
            hr = D3D11CreateDevice(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, flags, levels + 1, 1, D3D11_SDK_VERSION, &m_Device, &m_FeatureLevel, &m_Context);
        }
        if (FAILED(hr) || !m_Device)
        {
            error = "D3D11CreateDevice failed (feature level 11_0 required)";
            return false;
        }
        m_Context->QueryInterface(__uuidof(ID3D11DeviceContext1), (void**)&m_Context1);

        IDXGIDevice* dxgiDevice = nullptr;
        IDXGIAdapter* adapter = nullptr;
        if (SUCCEEDED(m_Device->QueryInterface(__uuidof(IDXGIDevice), (void**)&dxgiDevice)) && SUCCEEDED(dxgiDevice->GetAdapter(&adapter)))
        {
            DXGI_ADAPTER_DESC desc{};
            if (SUCCEEDED(adapter->GetDesc(&desc)))
            {
                m_DeviceName = Narrow(desc.Description);
                m_VendorId = desc.VendorId;
                m_VideoMemory = desc.DedicatedVideoMemory ? desc.DedicatedVideoMemory : desc.SharedSystemMemory;
            }
            adapter->GetParent(__uuidof(IDXGIFactory2), (void**)&m_Factory);
        }
        Release(adapter);
        Release(dxgiDevice);
        if (!m_Factory)
        {
            error = "DXGI 1.2 factory unavailable";
            return false;
        }
        if (!CreateSwapchain(m_Main, error) || !CreatePresentResources(error))
            return false;

        D3D11_QUERY_DESC qd{ D3D11_QUERY_TIMESTAMP_DISJOINT, 0 };
        for (auto& q : m_Disjoint)
            m_Device->CreateQuery(&qd, &q);
        BeginTiming();

        DxGL::StartShaderPrewarm(m_Device);   // worker threads make the cached programs ready while the main thread loads (DxShaderPrewarm.cpp)
        CQ_CORE_INFO("[D3D11] Device: {0} (feature level {1}.{2}, {3} MB){4}", m_DeviceName, (m_FeatureLevel >> 12) & 0xF, (m_FeatureLevel >> 8) & 0xF,
                     m_VideoMemory / (1024 * 1024), m_FlipModel ? "" : " [bitblt swap chain]");
        return true;
    }

    bool Core::CreateSwapchain(WindowTarget& t, std::string& error)
    {
        DXGI_SWAP_CHAIN_DESC1 sd{};
        FramebufferSize(t.Window, sd.Width, sd.Height);
        sd.Format = DXGI_FORMAT_R8G8B8A8_UNORM;   // the engine's output is already sRGB-encoded
        sd.SampleDesc.Count = 1;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.BufferCount = m_FlipModel ? 2 : 1;
        sd.SwapEffect = m_FlipModel ? DXGI_SWAP_EFFECT_FLIP_DISCARD : DXGI_SWAP_EFFECT_DISCARD;
        sd.Scaling = DXGI_SCALING_STRETCH;
        const bool further = &t != &m_Main && m_FlipModel;
        if (further)
        {
            sd.BufferCount = 3;
            sd.Flags = DXGI_SWAP_CHAIN_FLAG_FRAME_LATENCY_WAITABLE_OBJECT;   // Windows 8.1
        }
        HRESULT hr = m_Factory->CreateSwapChainForHwnd(m_Device, t.Hwnd, &sd, nullptr, nullptr, &t.Swapchain);
        if (FAILED(hr) && further)
        {
            sd.Flags = 0;
            hr = m_Factory->CreateSwapChainForHwnd(m_Device, t.Hwnd, &sd, nullptr, nullptr, &t.Swapchain);
        }
        if (FAILED(hr) && m_FlipModel && &t == &m_Main)
        {
            // Windows 7/8 or an environment without the flip model
            m_FlipModel = false;
            sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
            sd.BufferCount = 1;
            hr = m_Factory->CreateSwapChainForHwnd(m_Device, t.Hwnd, &sd, nullptr, nullptr, &t.Swapchain);
        }
        if (FAILED(hr) || !t.Swapchain)
        {
            error = "CreateSwapChainForHwnd failed";
            return false;
        }
        m_Factory->MakeWindowAssociation(t.Hwnd, DXGI_MWA_NO_ALT_ENTER);   // GLFW manages fullscreen
        t.Width = sd.Width;
        t.Height = sd.Height;
        t.Flags = sd.Flags;
        IDXGISwapChain2* waitable = nullptr;
        if (t.Flags && SUCCEEDED(t.Swapchain->QueryInterface(__uuidof(IDXGISwapChain2), (void**)&waitable)) && waitable)
        {
            waitable->SetMaximumFrameLatency(2);
            t.Free = waitable->GetFrameLatencyWaitableObject();
        }
        Release(waitable);
        return CreateBackbufferView(t);
    }

    bool Core::CreateBackbufferView(WindowTarget& t)
    {
        Release(t.View);
        ID3D11Texture2D* back = nullptr;
        if (FAILED(t.Swapchain->GetBuffer(0, __uuidof(ID3D11Texture2D), (void**)&back)) || !back)
            return false;
        const HRESULT hr = m_Device->CreateRenderTargetView(back, nullptr, &t.View);
        back->Release();
        return SUCCEEDED(hr);
    }

    bool Core::CreatePresentResources(std::string& error)
    {
        std::vector<uint8_t> vs, ps;
        std::string err;
        if (!CompileHLSL(kBlitHLSL, "present_vs", "VSMain", "vs_5_0", vs, err) || !CompileHLSL(kBlitHLSL, "present_ps", "PSMain", "ps_5_0", ps, err))
        {
            error = "Present shader compile failed: " + err;
            return false;
        }
        m_Device->CreateVertexShader(vs.data(), vs.size(), nullptr, &m_BlitVS);
        m_Device->CreatePixelShader(ps.data(), ps.size(), nullptr, &m_BlitPS);
        D3D11_SAMPLER_DESC smp{};
        smp.Filter = D3D11_FILTER_MIN_MAG_MIP_LINEAR;
        smp.AddressU = smp.AddressV = smp.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
        smp.MaxLOD = D3D11_FLOAT32_MAX;
        m_Device->CreateSamplerState(&smp, &m_BlitSampler);
        D3D11_RASTERIZER_DESC rs{};
        rs.FillMode = D3D11_FILL_SOLID;
        rs.CullMode = D3D11_CULL_NONE;
        rs.DepthClipEnable = TRUE;
        m_Device->CreateRasterizerState(&rs, &m_BlitRaster);
        D3D11_DEPTH_STENCIL_DESC ds{};
        ds.DepthEnable = FALSE;
        ds.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
        ds.DepthFunc = D3D11_COMPARISON_ALWAYS;
        m_Device->CreateDepthStencilState(&ds, &m_BlitDepth);
        D3D11_BLEND_DESC bd{};
        bd.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
        m_Device->CreateBlendState(&bd, &m_BlitBlend);
        return m_BlitVS && m_BlitPS && m_BlitSampler && m_BlitRaster && m_BlitDepth && m_BlitBlend;
    }

    uint32_t Core::FramebufferWidth() const
    {
        uint32_t w = 0, h = 0;
        FramebufferSize(m_Window, w, h);
        return w;
    }

    uint32_t Core::FramebufferHeight() const
    {
        uint32_t w = 0, h = 0;
        FramebufferSize(m_Window, w, h);
        return h;
    }

    void Core::BeginTiming()
    {
        if (!m_Disjoint[m_TimingIndex] || m_DisjointActive)
            return;
        m_Context->Begin(m_Disjoint[m_TimingIndex]);
        m_DisjointActive = true;
        m_DisjointUsed[m_TimingIndex] = true;
    }

    void Core::EndTiming()
    {
        if (!m_DisjointActive)
            return;
        m_Context->End(m_Disjoint[m_TimingIndex]);
        m_DisjointActive = false;
    }

    bool Core::TimingFrequency(uint32_t frame, bool wait, uint64_t& frequency, bool& disjoint)
    {
        frequency = 0;
        disjoint = true;
        frame %= kTimingFrames;
        if (!m_Disjoint[frame] || !m_DisjointUsed[frame])
            return true;
        if (frame == m_TimingIndex && m_DisjointActive)
        {
            if (!wait)
                return false;
            EndTiming();   // close the frame early for the result (a new interval starts next frame)
        }
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT data{};
        for (;;)
        {
            const HRESULT hr = m_Context->GetData(m_Disjoint[frame], &data, sizeof(data), wait ? 0 : D3D11_ASYNC_GETDATA_DONOTFLUSH);
            if (hr == S_OK)
                break;
            if (!wait || FAILED(hr))
                return false;
            Sleep(0);
        }
        frequency = data.Frequency;
        disjoint = data.Disjoint != FALSE;
        return true;
    }

    void Core::DrawTo(WindowTarget& t, ID3D11ShaderResourceView* source)
    {
        uint32_t fw = 0, fh = 0;
        FramebufferSize(t.Window, fw, fh);
        if (fw != t.Width || fh != t.Height)
        {
            m_Context->OMSetRenderTargets(0, nullptr, nullptr);
            Release(t.View);
            m_Context->Flush();
            if (SUCCEEDED(t.Swapchain->ResizeBuffers(0, fw, fh, DXGI_FORMAT_UNKNOWN, t.Flags)))
            {
                t.Width = fw;
                t.Height = fh;
            }
            CreateBackbufferView(t);
        }
        if (!t.View || !source)
            return;
        m_Context->OMSetRenderTargets(1, &t.View, nullptr);
        D3D11_VIEWPORT vp{ 0.0f, 0.0f, (float)t.Width, (float)t.Height, 0.0f, 1.0f };
        m_Context->RSSetViewports(1, &vp);
        m_Context->RSSetState(m_BlitRaster);
        m_Context->OMSetDepthStencilState(m_BlitDepth, 0);
        m_Context->OMSetBlendState(m_BlitBlend, nullptr, 0xFFFFFFFF);
        m_Context->IASetInputLayout(nullptr);
        m_Context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
        m_Context->VSSetShader(m_BlitVS, nullptr, 0);
        m_Context->PSSetShader(m_BlitPS, nullptr, 0);
        m_Context->PSSetShaderResources(0, 1, &source);
        m_Context->PSSetSamplers(0, 1, &m_BlitSampler);
        m_Context->Draw(3, 0);
        ID3D11ShaderResourceView* none = nullptr;
        m_Context->PSSetShaderResources(0, 1, &none);
    }

    void Core::Present(ID3D11ShaderResourceView* source, uint32_t width, uint32_t height)
    {
        (void)width;
        (void)height;
        if (!m_Main.Swapchain)
            return;
        EndTiming();
        DrawTo(m_Main, source);
        const HRESULT hr = m_Main.Swapchain->Present(m_VSync ? 1 : 0, 0);
        if (hr == DXGI_ERROR_DEVICE_REMOVED || hr == DXGI_ERROR_DEVICE_RESET)
            CQ_CORE_ERROR("[D3D11] Device lost (0x{0:x})", (unsigned)m_Device->GetDeviceRemovedReason());
        ++m_FrameSerial;
        m_TimingIndex = (m_TimingIndex + 1) % kTimingFrames;
        BeginTiming();
    }

    bool Core::ShowInWindow(GLFWwindow* window, ID3D11ShaderResourceView* source, WindowProbe* probe)
    {
        auto it = std::find_if(m_Windows.begin(), m_Windows.end(), [window](const WindowTarget& w) { return w.Window == window; });
        if (it == m_Windows.end())
        {
            WindowTarget t;
            t.Window = window;
            t.Hwnd = glfwGetWin32Window(window);
            std::string error;
            if (!t.Hwnd || !CreateSwapchain(t, error))
            {
                CQ_CORE_ERROR("[D3D11] No swap chain for the window: {0}", error);   // (kept without one: said once)
                Destroy(t);
            }
            it = m_Windows.insert(m_Windows.end(), t);
        }
        WindowTarget& t = *it;
        if (!t.Swapchain)
            return false;
        if (t.Free && !t.HasRoom)
        {
            if (WaitForSingleObject(t.Free, 0) != WAIT_OBJECT_0)
                return false;
            t.HasRoom = true;
        }
        DrawTo(t, source);
        if (!t.View)
            return false;
        if (!source)
        {
            const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
            m_Context->ClearRenderTargetView(t.View, black);
        }
        if (probe)
        {
            ID3D11Resource* back = nullptr;
            t.View->GetResource(&back);
            D3D11_TEXTURE2D_DESC desc{};
            desc.Width = t.Width;
            desc.Height = t.Height;
            desc.MipLevels = desc.ArraySize = desc.SampleDesc.Count = 1;
            desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
            desc.Usage = D3D11_USAGE_STAGING;
            desc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
            ID3D11Texture2D* copy = nullptr;
            D3D11_MAPPED_SUBRESOURCE mapped{};
            if (SUCCEEDED(m_Device->CreateTexture2D(&desc, nullptr, &copy)))
            {
                m_Context->CopyResource(copy, back);
                if (SUCCEEDED(m_Context->Map(copy, 0, D3D11_MAP_READ, 0, &mapped)))
                {
                    probe->Measure((const uint8_t*)mapped.pData, t.Width, t.Height, mapped.RowPitch, false, false);
                    m_Context->Unmap(copy, 0);
                }
            }
            Release(copy);
            Release(back);
        }
        m_Context->OMSetRenderTargets(0, nullptr, nullptr);
        if (FAILED(t.Swapchain->Present(0, 0)))
            return false;
        t.HasRoom = false;
        return true;
    }

    void Core::Destroy(WindowTarget& t)
    {
        Release(t.View);
        Release(t.Swapchain);
        if (t.Free)
            CloseHandle(t.Free);
        t.Free = nullptr;
        t.HasRoom = false;
    }

    void Core::ReleaseWindow(GLFWwindow* window)
    {
        auto it = std::find_if(m_Windows.begin(), m_Windows.end(), [window](const WindowTarget& w) { return w.Window == window; });
        if (it == m_Windows.end())
            return;
        m_Context->OMSetRenderTargets(0, nullptr, nullptr);
        Destroy(*it);
        m_Context->Flush();   // a swap chain goes away only when the context has let go of it
        m_Windows.erase(it);
    }

    void Core::Shutdown()
    {
        if (!m_Device)
            return;
        DxGL::StopShaderPrewarm();
        EndTiming();
        if (m_Context)
        {
            m_Context->ClearState();
            m_Context->Flush();
        }
        for (auto& q : m_Disjoint)
            Release(q);
        Release(m_BlitVS);
        Release(m_BlitPS);
        Release(m_BlitSampler);
        Release(m_BlitRaster);
        Release(m_BlitDepth);
        Release(m_BlitBlend);
        for (WindowTarget& w : m_Windows)
            Destroy(w);
        m_Windows.clear();
        Destroy(m_Main);
        Release(m_Factory);
        Release(m_Context1);
        Release(m_Context);
        Release(m_Device);
    }
}

#endif
