#ifdef CQ_D3D11_ENABLED

#include "DxShaderPrewarm.h"

#include "Core/Logging/Log.h"
#include "Core/Debug/StartupTrace.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <d3d11.h>
#include <dxgi.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

namespace Conqueror::DxGL
{
    namespace
    {
        namespace fs = std::filesystem;

        struct Prewarm
        {
            std::vector<std::thread> Threads;
            std::vector<IUnknown*> Objects;   // kept until shutdown
            std::mutex Lock;
            std::atomic<bool> Stop{ false };
            std::atomic<size_t> Next{ 0 };
            std::atomic<int> Made{ 0 }, Active{ 0 };
            std::vector<fs::path> Files;
            ID3D11Device* Device = nullptr;
            std::chrono::steady_clock::time_point Begin;
        };

        Prewarm& P()
        {
            static auto* p = new Prewarm();
            return *p;
        }

        // The program type of a DXBC blob: the first dword of its SHEX / SHDR chunk (bits 16 - 31: 0 pixel, 1 vertex, 2 geometry, 3 hull, 4 domain, 5 compute)
        int ShaderType(const std::vector<uint8_t>& b)
        {
            if (b.size() < 32 || std::memcmp(b.data(), "DXBC", 4) != 0)
                return -1;
            uint32_t chunks = 0;
            std::memcpy(&chunks, b.data() + 28, 4);
            for (uint32_t i = 0; i < chunks && 32 + 4 * (size_t)i + 4 <= b.size(); ++i)
            {
                uint32_t off = 0;
                std::memcpy(&off, b.data() + 32 + 4 * (size_t)i, 4);
                if ((size_t)off + 12 > b.size())
                    continue;
                if (std::memcmp(b.data() + off, "SHEX", 4) == 0 || std::memcmp(b.data() + off, "SHDR", 4) == 0)
                {
                    uint32_t version = 0;
                    std::memcpy(&version, b.data() + off + 8, 4);
                    return (int)(version >> 16);
                }
            }
            return -1;
        }

        void Worker(ID3D11Device* device)
        {
            Prewarm& p = P();
            // Below the main thread: the window, the scripts and the project load come first
            SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_BELOW_NORMAL);
            // The editor's start (liste 4: on a laptop the card sometimes closed and the editor never opened, a silent process death in the scene load
            // with these threads compiling in the graphics driver): the workers begin once the editor has shown its first frame (the Launcher's own prewarm,
            // which ran while the project was chosen, and the driver's disk cache have the programs ready for the start itself); 30 s at most
            for (int waited = 0; StartupTrace::StartingUp() && !p.Stop.load() && waited < 600; ++waited)
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            for (;;)
            {
                if (p.Stop.load())
                    break;
                const size_t i = p.Next.fetch_add(1);
                if (i >= p.Files.size())
                    break;
                std::ifstream in(p.Files[i], std::ios::binary);
                if (!in)
                    continue;
                std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
                IUnknown* made = nullptr;
                switch (ShaderType(bytes))
                {
                    case 0: { ID3D11PixelShader* s = nullptr; if (SUCCEEDED(device->CreatePixelShader(bytes.data(), bytes.size(), nullptr, &s))) made = s; break; }
                    case 1: { ID3D11VertexShader* s = nullptr; if (SUCCEEDED(device->CreateVertexShader(bytes.data(), bytes.size(), nullptr, &s))) made = s; break; }
                    case 5: { ID3D11ComputeShader* s = nullptr; if (SUCCEEDED(device->CreateComputeShader(bytes.data(), bytes.size(), nullptr, &s))) made = s; break; }
                    default: break;
                }
                if (made)
                {
                    std::lock_guard<std::mutex> lock(p.Lock);
                    p.Objects.push_back(made);
                    ++p.Made;
                }
            }
            if (--p.Active == 0)
                CQ_CORE_INFO("[DxGL] shader prewarm: {0} of {1} cached programs made ready in {2} ms (worker threads)", p.Made.load(), p.Files.size(),
                             (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - p.Begin).count());
        }
    }

    void StartShaderPrewarm(ID3D11Device* device)
    {
        Prewarm& p = P();
        if (!device || !p.Threads.empty() || std::getenv("CQ_NO_SHADER_PREWARM"))
            return;
        // A software device (WARP, 'Microsoft Basic Render Driver') has no driver compile to hide: there the prewarm only competes with the main thread for the
        // processor (measured on the CI runner: with 286 cached programs the editor stopped after the scene load, without the prewarm it opened)
        // The workers get a device of their own on the same adapter: the shader objects are made from several threads while the main thread uses the main
        // device (its context, its objects), and a rare silent death of the editor in the middle of the scene load with the prewarm running (Intel HD 620, 0.59.4)
        // and a dead editor on the CI runner with 286 cached programs pointed at the shared device. The driver's compiled shader cache is shared between devices
        // (and processes), so the main device's later links still find what the workers compiled.
        ID3D11Device* workerDevice = nullptr;
        {
            IDXGIDevice* dxgiDevice = nullptr;
            bool software = false;
            if (SUCCEEDED(device->QueryInterface(__uuidof(IDXGIDevice), reinterpret_cast<void**>(&dxgiDevice))) && dxgiDevice)
            {
                IDXGIAdapter* adapter = nullptr;
                if (SUCCEEDED(dxgiDevice->GetAdapter(&adapter)) && adapter)
                {
                    DXGI_ADAPTER_DESC desc{};
                    if (SUCCEEDED(adapter->GetDesc(&desc)))
                        software = desc.VendorId == 0x1414 || (desc.VendorId == 0 && desc.DeviceId == 0);   // Microsoft (WARP / basic render driver)
                    if (!software)
                    {
                        D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_1, D3D_FEATURE_LEVEL_11_0 };
                        D3D_FEATURE_LEVEL got{};
                        if (FAILED(D3D11CreateDevice(adapter, D3D_DRIVER_TYPE_UNKNOWN, nullptr, 0, levels, 2, D3D11_SDK_VERSION, &workerDevice, &got, nullptr)))
                            workerDevice = nullptr;
                    }
                    adapter->Release();
                }
                dxgiDevice->Release();
            }
            if (software)
            {
                CQ_CORE_INFO("[DxGL] shader prewarm skipped: software device");
                return;
            }
            if (!workerDevice)
            {
                CQ_CORE_INFO("[DxGL] shader prewarm skipped: no second device for the workers");
                return;
            }
        }
        // The cache folders (DxShaderTranslate.cpp): CQ_DXBC_CACHE_DIR, <executable folder>/ShaderCache/dxbc, %LOCALAPPDATA%/ConquerorEngine/ShaderCache/dxbc
        std::vector<fs::path> dirs;
        if (const char* env = std::getenv("CQ_DXBC_CACHE_DIR"); env && *env)
            dirs.emplace_back(env);
        wchar_t exe[MAX_PATH * 2] = {};
        if (GetModuleFileNameW(nullptr, exe, (DWORD)(sizeof(exe) / sizeof(exe[0]))) > 0)
            dirs.push_back(fs::path(exe).parent_path() / "ShaderCache" / "dxbc");
        if (const char* local = std::getenv("LOCALAPPDATA"))
            dirs.push_back(fs::path(local) / "ConquerorEngine" / "ShaderCache" / "dxbc");
        std::vector<std::pair<fs::file_time_type, fs::path>> files;
        std::error_code ec;
        for (const fs::path& d : dirs)
            for (auto& e : fs::directory_iterator(d, ec))
                if (e.path().extension() == ".dxbc")
                    files.emplace_back(e.last_write_time(ec), e.path());
        if (files.empty())
        {
            workerDevice->Release();
            return;
        }
        std::sort(files.begin(), files.end(), [](auto& a, auto& b) { return a.first < b.first; });   // oldest first: the order of the editor's own start
        for (auto& f : files)
            p.Files.push_back(f.second);
        p.Begin = std::chrono::steady_clock::now();
        unsigned n = std::thread::hardware_concurrency();
        n = std::max(1u, std::min(n > 1 ? n - 1 : 1u, 3u));
        p.Active = (int)n;
        p.Device = workerDevice;   // released in StopShaderPrewarm
        for (unsigned i = 0; i < n; ++i)
            p.Threads.emplace_back(Worker, workerDevice);
        CQ_CORE_INFO("[DxGL] shader prewarm started: {0} cached programs, {1} worker threads", p.Files.size(), n);
    }

    void StopShaderPrewarm()
    {
        Prewarm& p = P();
        if (p.Threads.empty())
            return;
        p.Stop = true;
        for (auto& t : p.Threads)
            if (t.joinable())
                t.join();
        p.Threads.clear();
        if (p.Device)
        {
            p.Device->Release();
            p.Device = nullptr;
        }
        {
            std::lock_guard<std::mutex> lock(p.Lock);
            for (IUnknown* o : p.Objects)
                o->Release();
            p.Objects.clear();
        }
    }
}

#endif
