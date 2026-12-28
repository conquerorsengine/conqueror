#include "AntiAliasing.h"

#include "Core/Logging/Log.h"
#include "GraphicsAPIs/OpenGL/GLProfile.h"
#include "RHI/RendererAPI.h"
#include "Upscalers/DLSSUpscaler.h"
#include "Upscalers/XeSSUpscaler.h"
#include "Upscalers/MetalFXUpscaler.h"

#include <glad/glad.h>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>

namespace Conqueror::AntiAliasing
{
    namespace
    {
        using M = AntiAliasingMode;
        using U = UpscalerMode;
        using G = Group;

        // The order is the same as the enum (the values are stored as numbers in scene files)
        const ModeInfo s_Modes[] = {
            { M::None,     "None",       "No Anti-Aliasing",                               G::PostProcess,   "No anti-aliasing is applied." },
            { M::FXAA,     "FXAA",       "Fast Approximate Anti-Aliasing",                 G::PostProcess,   "NVIDIA FXAA 3.11 quality preset 39: finds edges in the tonemapped image and blends across them by the estimated sub-pixel offset." },
            { M::SMAA,     "SMAA",       "Subpixel Morphological Anti-Aliasing",           G::PostProcess,   "Jimenez SMAA 1x (Ultra): edge detection, area and search textures for the blend weights, then neighborhood blending." },
            { M::TAA,      "TAA",        "Temporal Anti-Aliasing",                         G::Temporal,      "Sub-pixel jitter plus depth reprojection of previous frames (the Unreal and Unity default)." },
            { M::TAA_FXAA, "TAA + FXAA", "Temporal Anti-Aliasing + FXAA",                  G::Temporal,      "TAA with an extra FXAA pass on fast-moving pixels and on newly revealed areas that have no history yet." },
            { M::MSAA,     "MSAA",       "Multisample Anti-Aliasing",                      G::Multisample,   "Hardware multisampling (2x / 4x / 8x) with a tonemap-weighted (Karis) resolve for HDR." },
            { M::CSAA,     "CSAA",       "Coverage Sampled Anti-Aliasing",                 G::Multisample,   "NVIDIA: more coverage samples than color samples (8x color / 16x coverage)." },
            { M::SSAA,     "SSAA",       "Supersampling Anti-Aliasing",                    G::Supersampling, "Renders the scene at 'SSAA Scale' times the resolution per axis and downsamples it with a Lanczos-2 filter." },
            { M::FSAA,     "FSAA",       "Full Scene Anti-Aliasing",                       G::Supersampling, "2x2 supersampling of the whole scene (the historical name of SSAA), downsampled with a tent filter." },
            { M::EQAA,     "EQAA",       "Enhanced Quality Anti-Aliasing",                 G::Multisample,   "AMD: more coverage samples than stored color samples (for example 8 coverage / 4 color)." },
            { M::MLAA,     "MLAA",       "Morphological Anti-Aliasing",                    G::PostProcess,   "Reshetov / Jimenez GPU MLAA: area-based blending of horizontal and vertical edge patterns." },
            { M::CMAA,     "CMAA",       "Conservative Morphological Anti-Aliasing",       G::PostProcess,   "Intel CMAA2: shape-based smoothing of clear edges only, without blurring the rest of the image." },
            { M::TXAA,     "TXAA",       "Temporal Multisample Anti-Aliasing",             G::Temporal,      "NVIDIA TXAA style: 4x MSAA with a wide tent resolve plus TAA accumulation (softer, more stable edges)." },
            { M::TSAA,     "TSAA",       "Temporal Super Sampling Anti-Aliasing",          G::Temporal,      "Two jitter positions; equal-weight reprojected average of two frames (2x temporal supersampling)." },
            { M::TAAU,     "TAAU",       "Temporal Anti-Aliasing Upsampling",              G::Legacy,        "Moved to Upscaling > TAAU." },
            { M::SMAA_T2X, "SMAA T2x",   "SMAA Temporal 2x",                               G::Temporal,      "SMAA 1x plus a temporal resolve with two sub-sample positions." },
            { M::TSRAA,    "TSRAA",      "Temporal Super Resolution Anti-Aliasing",        G::Temporal,      "TSR at native resolution (anti-aliasing only)." },
            { M::TSR,      "TSR",        "Temporal Super Resolution",                      G::Legacy,        "Moved to Upscaling > TSR." },
            { M::DLSS,     "DLSS",       "Deep Learning Super Sampling",                   G::Legacy,        "Moved to Upscaling > DLSS." },
            { M::DLAA,     "DLAA",       "Deep Learning Anti-Aliasing (NVIDIA)",           G::VendorNative,  "DLSS at native resolution (anti-aliasing only)." },
            { M::FSR,      "FSR",        "FidelityFX Super Resolution",                    G::Legacy,        "Moved to Upscaling > FSR 1." },
            { M::XeSS,     "XeSS",       "Xe Super Sampling",                              G::Legacy,        "Moved to Upscaling > XeSS." },
            { M::PSSR,     "PSSR",       "PlayStation Spectral Super Resolution",          G::Legacy,        "Moved to Upscaling > PSSR." },
            { M::MetalFX,  "MetalFX",    "MetalFX",                                        G::Legacy,        "Moved to Upscaling > MetalFX." },
            { M::NIS,      "NIS",        "NVIDIA Image Scaling",                           G::Legacy,        "Moved to Upscaling > NIS." },
            { M::CAS,      "CAS",        "Contrast Adaptive Sharpening",                   G::Legacy,        "Moved to Sharpening > CAS (and Upscaling > CAS)." },
            { M::FSRAA,    "FSR AA",     "FidelityFX Super Resolution Native AA (AMD)",    G::VendorNative,  "AMD FSR 2.2 at native resolution (anti-aliasing only, temporal)." },
            { M::XeSSAA,   "XeSS AA",    "XeSS Native AA / XeAA (Intel)",                  G::VendorNative,  "XeSS at native resolution (anti-aliasing only)." },
            { M::OGSSAA,   "OGSSAA",     "Ordered Grid Supersampling Anti-Aliasing",       G::Supersampling, "Integer ordered-grid supersampling (2x2 / 3x3 / 4x4), downsampled with a box filter." },
            { M::SGSSAA,   "SGSSAA",     "Sparse Grid Supersampling Anti-Aliasing",        G::Supersampling, "Shades every sample at the sparse-grid positions of 8x MSAA (true supersampling)." },
            { M::RGSS,     "RGSS",       "Rotated Grid Super Sampling",                    G::Supersampling, "Shades every sample at 4x rotated-grid positions." },
            { M::TSSAA,    "TSSAA",      "Temporal Super Sampling Anti-Aliasing",          G::Temporal,      "id Tech 8TX style: 8 jitter positions, standard variance clipping and edge-preserving accumulation." },
            { M::DEAA,     "DEAA",       "Directionally Enhanced Anti-Aliasing",           G::PostProcess,   "Finds the edge direction (Sobel) and smooths only along the edge with short and long taps." },
            { M::GBAA,     "GBAA",       "Geometry Buffer Anti-Aliasing",                  G::PostProcess,   "Humus GBAA: the geometry pass writes the distance to the triangle edge; pixels blend with their neighbor by that coverage." },
            { M::SRAA,     "SRAA",       "Subpixel Reconstruction Anti-Aliasing",          G::Multisample,   "Multisampled depth and normals with single-sample shading; sub-samples are reconstructed by geometric similarity." },
        };
        static_assert(sizeof(s_Modes) / sizeof(s_Modes[0]) == (size_t)AntiAliasingMode::Count, "AA mode table out of sync");

        const UpscalerInfo s_Upscalers[] = {
            { U::None,    "None",    "Native Resolution",                               "Renders at the output resolution (no upscaling).", false },
            { U::FSR1,    "FSR 1",   "AMD FidelityFX Super Resolution 1.0",             "Spatial upscaler: EASU edge-adaptive upscaling plus RCAS sharpening (open source, any GPU). With a temporal anti-aliasing method (TAA, DLAA, XeSS AA, or FXAA / SMAA with Temporal Stability) that method upscales and FSR 1 only sharpens (RCAS); with FSR AA, FSR 2 upscales and sharpens with its own RCAS.", false },
            { U::CAS,     "CAS",     "AMD FidelityFX Contrast Adaptive Sharpening",     "Spatial upscaler: contrast adaptive sharpening with scaling (open source, any GPU). With a temporal anti-aliasing method (TAA, DLAA, XeSS AA, or FXAA / SMAA with Temporal Stability) that method upscales and CAS only sharpens; with FSR AA, FSR 2 upscales and sharpens with its own RCAS.", false },
            { U::NIS,     "NIS",     "NVIDIA Image Scaling",                            "Spatial upscaler: 6-tap directional scaling plus adaptive sharpening (open source, any GPU; at most 2x per axis). With a temporal anti-aliasing method (TAA, DLAA, XeSS AA, or FXAA / SMAA with Temporal Stability) that method upscales and NIS only sharpens (NVSharpen), like the NIS plugin for Unreal next to temporal upscaling; with FSR AA, FSR 2 upscales and sharpens with its own RCAS.", false },
            { U::TAAU,    "TAAU",    "Temporal Anti-Aliasing Upsampling",               "TAA reconstructs the output resolution from jittered low-resolution frames.", true },
            { U::TSR,     "TSR",     "Temporal Super Resolution (Epic Games)",          "Temporal upscaler: reconstructs the output resolution from history (the Unreal Engine 5 default).", true },
            { U::DLSS,    "DLSS",    "Deep Learning Super Sampling (NVIDIA)",           "AI upscaling on NVIDIA RTX tensor cores.", true },
            { U::XeSS,    "XeSS",    "Xe Super Sampling (Intel)",                       "AI upscaling on Intel XMX / DP4a.", true },
            { U::MetalFX, "MetalFX", "MetalFX (Apple)",                                 "Apple Metal spatial / temporal upscaling.", true },
            { U::PSSR,    "PSSR",    "PlayStation Spectral Super Resolution (Sony)",    "PS5 Pro AI upscaling.", true },
            { U::FSR2,    "FSR 2",   "AMD FidelityFX Super Resolution 2.2",             "Temporal upscaler: reconstructs the output resolution from jittered frames, depth and motion vectors (open source, any GPU).", true },
            { U::Bilinear, "Bilinear", "Bilinear Scaling",                              "Plain bilinear upscaling (Unity URP Upscaling Filter: Bilinear).", false },
            { U::NearestNeighbor, "Nearest", "Nearest-Neighbor Scaling",               "Blocky pixel upscaling for pixel art (Unity URP Upscaling Filter: Nearest-Neighbor).", false },
            { U::Lanczos, "Lanczos", "Lanczos-2 Scaling",                               "Sharp 4x4 Lanczos upscaling with ringing suppression (Unreal secondary spatial upscaler, Godot).", false },
            { U::SGSR,    "SGSR",    "Snapdragon Game Super Resolution 1 (Qualcomm)",   "Spatial upscaler: edge-directed 12-tap Lanczos on edges only, single pass (open source, any GPU).", false },
            { U::SGSR2,   "SGSR 2",  "Snapdragon Game Super Resolution 2 (Qualcomm)",   "Temporal upscaler made for mobile GPUs: jittered frames, depth and motion vectors; 5-tap Lanczos plus a variance-clipped history in two fragment-shader passes (open source, any GPU, no compute shaders: also WebGL 2 / WebGPU).", true },
        };
        static_assert(sizeof(s_Upscalers) / sizeof(s_Upscalers[0]) == (size_t)UpscalerMode::Count, "Upscaler table out of sync");


        Caps s_Caps;            // the real GPU
        Caps s_SimCaps;         // the simulated GPU
        bool s_SimActive = false;
        std::string s_SimName;

        // GPU simulation presets: the names and capabilities the drivers report (to try the menu and selection rules)
        const GPUPreset s_Presets[] = {
            // Id           Vendor                Renderer                                                       CSAA   EQAA   SmpSh  MaxS  Comp   MSTex  NGX    XeSS
            { "rtx4090",   "NVIDIA Corporation", "NVIDIA GeForce RTX 4090/PCIe/SSE2",                            true,  false, true,  32,   true,  true,  true,  false },
            { "rtx2060",   "NVIDIA Corporation", "NVIDIA GeForce RTX 2060/PCIe/SSE2",                            true,  false, true,  32,   true,  true,  true,  false },
            { "gtx1080",   "NVIDIA Corporation", "NVIDIA GeForce GTX 1080/PCIe/SSE2",                            true,  false, true,  32,   true,  true,  true,  false },
            { "rx7900",    "AMD",                "AMD Radeon RX 7900 XTX (radeonsi, navi31, ACO, DRM 3.61)",     false, true,  true,  8,    true,  true,  false, false },
            { "rx580",     "AMD",                "AMD Radeon RX 580 Series (radeonsi, polaris10, ACO, DRM 3.64)", false, true, true,  8,    true,  true,  false, false },
            { "arc_a770",  "Intel",              "Mesa Intel(R) Arc(tm) A770 Graphics (DG2)",                    false, false, true,  16,   true,  true,  false, true  },
            { "uhd630",    "Intel",              "Mesa Intel(R) UHD Graphics 630 (CFL GT2)",                     false, false, true,  16,   true,  true,  false, false },
            { "apple_m2",  "Apple",              "Apple M2 (macOS OpenGL 4.1)",                                  false, false, true,  4,    false, true,  false, false },
            { "adreno740", "Qualcomm",           "Adreno (TM) 740",                                              false, false, true,  4,    true,  true,  false, false },
            { "mali_g715", "ARM",                "Mali-G715",                                                    false, false, true,  4,    true,  true,  false, false },
            { "llvmpipe",  "Mesa",               "llvmpipe (LLVM 19.1.7, 256 bits)",                             false, false, true,  8,    true,  true,  false, false },
            { "apple_software", "Apple Inc.",    "Apple Software Renderer",                                      false, false, true,  16,   false, true,  false, false },
            { "webgl2",    "WebKit",             "WebKit WebGL (WebGL 2)",                                       false, false, false, 4,    false, false, false, false },
        };

        bool Contains(const std::string& lower, const char* what) { return lower.find(what) != std::string::npos; }

        // The vendor and class from the names (GL_VENDOR / GL_RENDERER; the device name in the Vulkan /
        // Direct3D layers)
        void Classify(Caps& c)
        {
            std::string lower = c.Vendor + " " + c.Renderer;
            std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
            c.Software = Contains(lower, "llvmpipe") || Contains(lower, "softpipe") || Contains(lower, "lavapipe") || Contains(lower, "swiftshader") ||
                         Contains(lower, "microsoft basic render") || Contains(lower, "gdi generic") ||
                         Contains(lower, "apple software renderer");
            c.LongShaders = !Contains(lower, "apple software renderer");
            c.NVIDIA = Contains(lower, "nvidia");
            c.AMD = Contains(lower, "amd") || Contains(lower, "radeon") || Contains(lower, "ati ");
            c.Intel = Contains(lower, "intel");
            c.Apple = Contains(lower, "apple");
            c.Qualcomm = Contains(lower, "qualcomm") || Contains(lower, "adreno");
            c.ARM = Contains(lower, "mali") || c.Vendor == "ARM";
            // NVIDIA cards with tensor cores have RTX in their name (GeForce RTX, Quadro RTX, NVIDIA RTX A / Ada); not in the GTX 16
            // series
            c.NVIDIARTX = c.NVIDIA && Contains(lower, "rtx");
            c.IntelArc = c.Intel && (Contains(lower, " arc") || Contains(lower, "dg2") || Contains(lower, "bmg") || Contains(lower, "battlemage") ||
                                     Contains(lower, "lnl"));
        }

        bool HasExtension(const char* name)
        {
            GLint n = 0;
            glGetIntegerv(GL_NUM_EXTENSIONS, &n);
            for (GLint i = 0; i < n; ++i)
            {
                const char* e = (const char*)glGetStringi(GL_EXTENSIONS, (GLuint)i);
                if (e && std::strcmp(e, name) == 0)
                    return true;
            }
            return false;
        }

        // The reason texts contain the GPU name: kept persistently (the UI holds the pointer until the next
        // call)
        const char* Intern(const std::string& text)
        {
            static std::set<std::string> s_Texts;
            return s_Texts.insert(text).first->c_str();
        }

        // The decision order with what the card itself is asked: vendor, RTX (tensor cores), NVIDIA's NGX runtime, the engine integration
        // The decision order with what the card itself is asked: vendor, RTX (tensor cores), NVIDIA's NGX runtime, whether the DLSS plug-in
        // was built, and finally NGX's own answer (SuperSampling.Available)
        Availability DLSSAvailability(const Caps& c)
        {
            if (!c.NVIDIA)
                return { false, Intern("Requires an NVIDIA RTX GPU (tensor cores); this GPU is " + c.Renderer + ".") };
            if (!c.NVIDIARTX)
                return { false, Intern("Requires an NVIDIA RTX GPU with tensor cores (GeForce RTX 20 series or newer); " + c.Renderer + " has none.") };
            if (!c.NGXRuntime)
                return { false, "This RTX GPU can run DLSS, but the NVIDIA NGX runtime that loads it was not found: update the NVIDIA driver." };
            if (!DLSSUpscaler::IsCompiled())
                return { false, "This RTX GPU and its NGX runtime can run DLSS, but this engine build does not include the optional NVIDIA DLSS "
                                "plugin (Tools/DLSS/fetch-dlss-sdk.sh, then build with -DCQ_DLSS_SDK_DIR)." };
            if (!c.Simulated.empty())
                return {};   // a simulated GPU: the real NGX is not asked (drawing uses the real GPU's counterpart)
            std::string reason;
            if (!DLSSUpscaler::IsAvailable(reason))
                return { false, Intern(reason) };
            return {};
        }
        // Windows: was libxess.dll found, then XeSS itself is asked (Vulkan device, context)
        Availability XeSSAvailability(const Caps& c)
        {
#if defined(_WIN32)
            if (!c.XeSSRuntime)
                return { false, "The Intel XeSS runtime (libxess.dll) was not found next to the game (Tools/XeSS/fetch-xess.sh)." };
            if (!c.Simulated.empty())
                return {};
            std::string reason;
            if (!XeSSUpscaler::IsAvailable(reason))
                return { false, Intern(reason) };
            return {};
#else
            (void)c;
            return { false, "The Intel XeSS SDK runs only on Windows (Direct3D 11 / 12, Vulkan); there is no Linux, macOS or OpenGL version." };
#endif
        }
        Availability MetalFXAvailability(const Caps& c)
        {
            if (!c.Apple || RendererAPI::GetBackend() != RendererAPI::Backend::Metal)
                return { false, "Runs only on Apple GPUs with the Metal graphics API (macOS 13 / iOS 16 or newer)." };
            if (!c.Simulated.empty())
                return {};
            std::string reason;
            if (!MetalFXUpscaler::IsAvailable(reason))
                return { false, Intern(reason) };
            return {};
        }
        constexpr const char* kComputeReason = "Uses compute shaders (OpenGL 4.3 / OpenGL ES 3.1); not available on this system (macOS OpenGL 4.1, "
                                               "WebGL 2, WebGPU).";
        constexpr const char* kLongShaderReason = "This Mac draws with Apple's software OpenGL, which needs many minutes to compile this method's shader.";
        constexpr const char* kFSR2ESReason = "FSR 2 writes images in formats OpenGL ES does not have; it runs with Vulkan (Build Settings, Graphics API).";
        constexpr const char* kPSSRReason = "Runs only on PlayStation 5 Pro (Sony's NDA SDK).";
        constexpr const char* kTSRReason = "Epic's TSR source is only available under the Unreal Engine EULA and cannot be shipped in another engine.";

        // The Upscaling counterpart of an old upscaler in the AA list
        UpscalerMode LegacyUpscaler(AntiAliasingMode mode)
        {
            switch (mode)
            {
                case M::FSR:     return U::FSR1;
                case M::NIS:     return U::NIS;
                case M::TAAU:    return U::TAAU;
                case M::TSR:     return U::TSR;
                case M::DLSS:    return U::DLSS;
                case M::XeSS:    return U::XeSS;
                case M::PSSR:    return U::PSSR;
                case M::MetalFX: return U::MetalFX;
                default:         return U::None;
            }
        }
    }

    namespace Detail
    {
        bool FindNGXRuntime();    // AntiAliasingRuntimes.cpp
        bool FindXeSSRuntime();
    }

    const Caps& GetRealCaps()
    {
        if (s_Caps.Queried)
            return s_Caps;
        s_Caps.Queried = true;
        const char* vendor = (const char*)glGetString(GL_VENDOR);
        const char* renderer = (const char*)glGetString(GL_RENDERER);
        s_Caps.Vendor = vendor ? vendor : "";
        s_Caps.Renderer = renderer ? renderer : "unknown GPU";
        const std::string v = s_Caps.Vendor + " " + s_Caps.Renderer;
        Classify(s_Caps);
        s_Caps.NGXRuntime = s_Caps.NVIDIA && Detail::FindNGXRuntime();
        s_Caps.XeSSRuntime = Detail::FindXeSSRuntime();
        s_Caps.NVCoverage = HasExtension("GL_NV_framebuffer_multisample_coverage");
        s_Caps.AMDAdvancedMS = HasExtension("GL_AMD_framebuffer_multisample_advanced") && glNamedRenderbufferStorageMultisampleAdvancedAMD != nullptr;
        // The version from the GL profile (--gl=3.3: the 3.3 rules even on a 4.6 driver); per-sample shading on desktop GL 4.0+ (not used
        // on ES)
        s_Caps.SampleShading = !GLProfile::Current().ES && GLProfile::Current().Major >= 4 && glMinSampleShading != nullptr;
        {
            const auto& prof = GLProfile::Current();
            s_Caps.Compute = prof.ES ? (prof.Major > 3 || (prof.Major == 3 && prof.Minor >= 1))
                                     : (prof.Major > 4 || (prof.Major == 4 && prof.Minor >= 3));
            // The GL translation layers (Vulkan, Direct3D 11 / 12, Metal, WebGPU): a layer that translates compute shaders reports
            // GL_ARB_compute_shader (307; Vulkan); on a layer that does not, NIS / CMAA2 / FSR 2 are off
            if (RendererAPI::GetBackend() != RendererAPI::Backend::OpenGL)
                s_Caps.Compute = HasExtension("GL_ARB_compute_shader");
            // Image atomics are part of GL 4.3; a translation layer that supports them reports GL_CQ_image_atomics (Metal: texture atomics need
            // Metal 3.1 and an Apple7+ / Mac2 GPU; on other GPUs SPIRV-Cross's emulation would need the texture bound to a buffer, and it would be
            // silently wrong)
            s_Caps.ImageAtomics = s_Caps.Compute &&
                                  (RendererAPI::GetBackend() == RendererAPI::Backend::OpenGL || HasExtension("GL_CQ_image_atomics"));
            // OpenGL ES knows only r32f, rgba8, rgba16f, rgba32f and their integer kin as image formats. FSR 2 was tried there nevertheless: its programs did not
            // compile, and Mesa's compiler crashed over them
            s_Caps.SmallImageFormats = !prof.ES || RendererAPI::GetBackend() != RendererAPI::Backend::OpenGL;
            s_Caps.MultisampleTextures = prof.MultisampleTextures;
            if (RendererAPI::GetBackend() == RendererAPI::Backend::WebGPU)
                s_Caps.MultisampleTextures = false;   // The WebGPU layer does not translate sampler2DMS (yet)
        }
        GLint maxSamples = 4;
        glGetIntegerv(GL_MAX_SAMPLES, &maxSamples);
        s_Caps.MaxSamples = std::max(1, (int)maxSamples);
        CQ_CORE_INFO("AntiAliasing: {0} | CSAA {1}, EQAA {2}, sample shading {3}, max samples {4}, compute {5}, multisample textures {6}, "
                     "RTX {7}, NGX runtime {8}, XeSS runtime {9}", v, s_Caps.NVCoverage, s_Caps.AMDAdvancedMS, s_Caps.SampleShading, s_Caps.MaxSamples,
                     s_Caps.Compute, s_Caps.MultisampleTextures, s_Caps.NVIDIARTX, s_Caps.NGXRuntime, s_Caps.XeSSRuntime);
        // Test setting: GPU simulation at startup with an environment variable
        if (const char* sim = std::getenv("CQ_SIMULATE_GPU"); sim && *sim && !SetSimulatedGPU(sim))
            CQ_CORE_WARN("AntiAliasing: unknown CQ_SIMULATE_GPU preset '{0}'", sim);
        return s_Caps;
    }

    const Caps& GetCaps()
    {
        const Caps& real = GetRealCaps();
        return s_SimActive ? s_SimCaps : real;
    }

    bool SetSimulatedGPU(const std::string& preset)
    {
        std::string id = preset;
        std::transform(id.begin(), id.end(), id.begin(), [](unsigned char ch) { return (char)std::tolower(ch); });
        if (id.empty() || id == "off" || id == "real" || id == "none")
        {
            if (s_SimActive)
                CQ_CORE_INFO("AntiAliasing: GPU simulation off ({0})", GetRealCaps().Renderer);
            s_SimActive = false;
            s_SimName.clear();
            return true;
        }
        for (const GPUPreset& p : s_Presets)
            if (id == p.Id)
            {
                Caps c = GetRealCaps();
                c.Vendor = p.Vendor;
                c.Renderer = p.Renderer;
                Classify(c);
                c.NVCoverage = p.NVCoverage;
                c.AMDAdvancedMS = p.AMDAdvancedMS;
                c.SampleShading = p.SampleShading;
                c.MaxSamples = p.MaxSamples;
                c.Compute = p.Compute;
                c.ImageAtomics = p.Compute;
                c.MultisampleTextures = p.MultisampleTextures;
                c.NGXRuntime = p.NGXRuntime;
                c.XeSSRuntime = p.XeSSRuntime;
                c.Simulated = p.Id;
                s_SimCaps = c;
                s_SimActive = true;
                s_SimName = p.Id;
                CQ_CORE_INFO("AntiAliasing: simulating GPU '{0}' ({1}): menus and selection rules follow it, rendering still uses {2}", p.Id,
                             p.Renderer, GetRealCaps().Renderer);
                return true;
            }
        return false;
    }

    const std::string& GetSimulatedGPU() { return s_SimName; }
    int GetGPUPresetCount() { return (int)(sizeof(s_Presets) / sizeof(s_Presets[0])); }
    const GPUPreset& GetGPUPreset(int index) { return s_Presets[std::clamp(index, 0, GetGPUPresetCount() - 1)]; }

    int GetModeCount() { return (int)AntiAliasingMode::Count; }

    const ModeInfo& GetInfo(AntiAliasingMode mode)
    {
        int i = std::clamp((int)mode, 0, (int)AntiAliasingMode::Count - 1);
        return s_Modes[i];
    }

    const char* GetGroupName(Group group)
    {
        switch (group)
        {
            case Group::PostProcess:   return "Post-Process";
            case Group::Multisample:   return "Multisample";
            case Group::Supersampling: return "Supersampling";
            case Group::Temporal:      return "Temporal";
            case Group::VendorNative:  return "Vendor Native AA";
            case Group::Legacy:        return "Legacy";
        }
        return "";
    }

    bool IsSupersampling(AntiAliasingMode mode)
    {
        return mode == M::SSAA || mode == M::FSAA || mode == M::OGSSAA;
    }

    bool IsSingleFrame(AntiAliasingMode mode)
    {
        switch (mode)
        {
            case M::FXAA: case M::SMAA: case M::MSAA: case M::CSAA: case M::SSAA: case M::FSAA: case M::EQAA: case M::MLAA:
            case M::CMAA: case M::OGSSAA: case M::SGSSAA: case M::RGSS: case M::DEAA: case M::GBAA: case M::SRAA:
                return true;
            default:
                return false;
        }
    }

    bool IsPostProcess(AntiAliasingMode mode)
    {
        return mode == M::FXAA || mode == M::SMAA || mode == M::MLAA || mode == M::CMAA || mode == M::DEAA;
    }

    bool HasTemporalStability() { return GetCaps().LongShaders && GetRealCaps().LongShaders; }

    bool IsLegacyUpscaler(AntiAliasingMode mode)
    {
        return GetInfo(mode).Category == Group::Legacy;
    }

    static Availability UpscalerAvailabilityFor(UpscalerMode mode, const Caps& c);

    static Availability AvailabilityFor(AntiAliasingMode mode, const Caps& c)
    {
        switch (mode)
        {
            case M::CSAA:
                if (!c.NVCoverage)
                    return { false, "NVIDIA only (GL_NV_framebuffer_multisample_coverage), not available on this GPU. If selected, the closest equivalent is used (EQAA on AMD, 8x MSAA elsewhere)." };
                return {};
            case M::EQAA:
                if (!c.AMDAdvancedMS)
                    return { false, "AMD only (GL_AMD_framebuffer_multisample_advanced), not available on this GPU. If selected, 8x MSAA is used." };
                return {};
            case M::SGSSAA:
            case M::RGSS:
                if (!c.SampleShading || c.MaxSamples < (mode == M::SGSSAA ? 8 : 4))
                    return { false, "Requires per-sample shading (OpenGL 4.0) and enough MSAA samples." };
                return {};
            case M::TAA:
            case M::TAA_FXAA:
            case M::TSAA:
            case M::TSSAA:
                if (!c.LongShaders)
                    return { false, kLongShaderReason };
                return {};
            case M::TXAA:
                if (!c.LongShaders)
                    return { false, kLongShaderReason };
                if (c.MaxSamples < 4)
                    return { false, "4x MSAA is not supported." };
                return {};
            case M::DLAA:
                return DLSSAvailability(c);
            case M::XeSSAA:
                return XeSSAvailability(c);
            case M::TSRAA:
                return { false, kTSRReason };
            case M::SRAA:
                if (!c.MultisampleTextures)
                    return { false, "Requires multisample textures (OpenGL 3.2 / OpenGL ES 3.1); WebGL 2 does not have them." };
                if (c.MaxSamples < 4)
                    return { false, "4x MSAA textures are not supported." };
                return {};
            case M::CMAA:
                if (!c.Compute)
                    return { false, "CMAA 2 uses compute shaders (OpenGL 4.3 / OpenGL ES 3.1); not available on this system (macOS OpenGL 4.1, WebGL 2, WebGPU)." };
                if (!c.ImageAtomics)
                    return { false, "CMAA 2 uses image atomics; on Metal they need texture atomics (Metal 3.1, Apple A14 / M1 or newer)." };
                return {};
            case M::FSRAA:
                if (!c.Compute)
                    return { false, "FSR 2 uses compute shaders (OpenGL 4.3 / OpenGL ES 3.1); not available on this system (macOS OpenGL 4.1, WebGL 2, WebGPU)." };
                if (!c.ImageAtomics)
                    return { false, "FSR 2 uses image atomics; on Metal they need texture atomics (Metal 3.1, Apple A14 / M1 or newer)." };
                if (!c.SmallImageFormats)
                    return { false, kFSR2ESReason };
                return {};
            default:
                if (IsLegacyUpscaler(mode))
                    return mode == M::CAS ? Availability{} : UpscalerAvailabilityFor(LegacyUpscaler(mode), c);
                return {};
        }
    }

    Availability GetAvailability(AntiAliasingMode mode) { return AvailabilityFor(mode, GetCaps()); }

    // The nearest counterpart of a method that cannot run (by the given GPU capabilities)
    static AntiAliasingMode FallbackFor(AntiAliasingMode mode, const Caps& c)
    {
        switch (mode)
        {
            case M::CSAA:     return c.AMDAdvancedMS ? M::EQAA : M::MSAA;
            case M::EQAA:     return M::MSAA;
            case M::SGSSAA:
            case M::RGSS:     return M::MSAA;
            case M::TXAA:     return c.LongShaders ? M::TAA : M::MSAA;
            case M::CMAA:
            case M::SMAA_T2X:
            case M::GBAA:
            case M::SRAA:     return M::SMAA;
            default:          return c.LongShaders ? M::TAA : M::SMAA;   // DLAA / XeSS AA / FSR AA / TSRAA: temporal at native resolution
        }
    }

    AntiAliasingMode ResolveForThisSystem(AntiAliasingMode mode)
    {
        if ((int)mode < 0 || (int)mode >= (int)AntiAliasingMode::Count)
            mode = AntiAliasingMode::TAA;
        if (IsLegacyUpscaler(mode))
            mode = AntiAliasingMode::TAA;   // an old AA-list upscaler: the anti-aliasing is TAA, the upscaler in GetPlan
        AntiAliasingMode result = mode;
        if (!GetAvailability(mode).Available)
        {
            result = FallbackFor(mode, GetCaps());
            static std::set<std::string> s_Logged;
            if (s_Logged.insert(GetSimulatedGPU() + "/" + std::to_string((int)mode)).second)
                CQ_CORE_WARN("AntiAliasing: {0} is not available on this system ({1}); using {2}", GetInfo(mode).Name, GetAvailability(mode).Reason,
                             GetInfo(result).Name);
        }
        // In GPU simulation the menu chooses by the simulated GPU; drawing is done with the counterpart the real GPU can
        // run
        for (int guard = 0; s_SimActive && guard < 4 && !AvailabilityFor(result, GetRealCaps()).Available; ++guard)
        {
            const AntiAliasingMode real = FallbackFor(result, GetRealCaps());
            static std::set<std::string> s_LoggedSim;
            if (s_LoggedSim.insert(GetSimulatedGPU() + "/" + std::to_string((int)result)).second)
                CQ_CORE_INFO("AntiAliasing: {0} is selectable on the simulated GPU, this computer's GPU renders it as {1}", GetInfo(result).Name,
                             GetInfo(real).Name);
            result = real;
        }
        return result;
    }

    int GetUpscalerCount() { return (int)UpscalerMode::Count; }

    const UpscalerInfo& GetUpscalerInfo(UpscalerMode mode)
    {
        int i = std::clamp((int)mode, 0, (int)UpscalerMode::Count - 1);
        return s_Upscalers[i];
    }

    static Availability UpscalerAvailabilityFor(UpscalerMode mode, const Caps& c)
    {
        switch (mode)
        {
            case U::DLSS:    return DLSSAvailability(c);
            case U::XeSS:    return XeSSAvailability(c);
            case U::MetalFX: return MetalFXAvailability(c);
            case U::PSSR:    return { false, kPSSRReason };
            case U::TSR:     return { false, kTSRReason };
            case U::TAAU:
                if (!c.LongShaders)
                    return { false, kLongShaderReason };
                return {};
            case U::NIS:
            case U::FSR2:
                if (!c.Compute)
                    return { false, kComputeReason };
                if (mode == U::FSR2 && !c.ImageAtomics)
                    return { false, "FSR 2 uses image atomics; on Metal they need texture atomics (Metal 3.1, Apple A14 / M1 or newer)." };
                if (mode == U::FSR2 && !c.SmallImageFormats)
                    return { false, kFSR2ESReason };
                return {};
            default:         return {};
        }
    }

    Availability GetUpscalerAvailability(UpscalerMode mode) { return UpscalerAvailabilityFor(mode, GetCaps()); }

    UpscalerMode ResolveUpscalerForThisSystem(UpscalerMode mode)
    {
        if ((int)mode < 0 || (int)mode >= (int)UpscalerMode::Count)
            return UpscalerMode::None;
        if (GetUpscalerAvailability(mode).Available)
        {
            if (!s_SimActive || UpscalerAvailabilityFor(mode, GetRealCaps()).Available)
                return mode;
            static std::set<std::string> s_LoggedSim;
            if (s_LoggedSim.insert(GetSimulatedGPU() + "/" + std::to_string((int)mode)).second)
                CQ_CORE_INFO("AntiAliasing: upscaler {0} is selectable on the simulated GPU, this computer's GPU renders it as {1}", GetUpscalerInfo(mode).Name,
                             GetUpscalerInfo(UpscalerMode::FSR1).Name);
            return UpscalerMode::FSR1;
        }
        // An upscaler that cannot run: the spatial FSR 1 that runs on every GPU (with the same
        // internal resolution)
        static std::set<std::string> s_Logged;
        if (s_Logged.insert(GetSimulatedGPU() + "/" + std::to_string((int)mode)).second)
            CQ_CORE_WARN("AntiAliasing: upscaler {0} is not available on this system ({1}); using {2}", GetUpscalerInfo(mode).Name,
                         GetUpscalerAvailability(mode).Reason, GetUpscalerInfo(UpscalerMode::FSR1).Name);
        return UpscalerMode::FSR1;
    }

    const char* GetQualityModeName(UpscaleQualityMode mode)
    {
        switch (mode)
        {
            case UpscaleQualityMode::UltraQuality:     return "Ultra Quality (77%)";
            case UpscaleQualityMode::Quality:          return "Quality (67%)";
            case UpscaleQualityMode::Balanced:         return "Balanced (59%)";
            case UpscaleQualityMode::Performance:      return "Performance (50%)";
            case UpscaleQualityMode::UltraPerformance: return "Ultra Performance (33%)";
            case UpscaleQualityMode::Custom:           return "Custom";
            default:                                   return "";
        }
    }

    float GetQualityModeScale(UpscaleQualityMode mode, float customScale)
    {
        switch (mode)
        {
            case UpscaleQualityMode::UltraQuality:     return 1.0f / 1.3f;
            case UpscaleQualityMode::Quality:          return 1.0f / 1.5f;
            case UpscaleQualityMode::Balanced:         return 1.0f / 1.7f;
            case UpscaleQualityMode::Performance:      return 0.5f;
            case UpscaleQualityMode::UltraPerformance: return 1.0f / 3.0f;
            default:                                   return std::clamp(customScale, 0.33f, 1.0f);
        }
    }

    Plan GetPlan(const PostProcessSettings& settings)
    {
        Plan plan;
        plan.AA = settings.AntiAliasing;
        plan.Upscaler = settings.Upscaler;
        plan.CASSharpen = settings.Sharpen && settings.SharpenMode == SharpenMethod::CAS;
        if (IsLegacyUpscaler(settings.AntiAliasing))
        {
            plan.AA = AntiAliasingMode::TAA;
            if (settings.AntiAliasing == M::CAS)
            {
                if (settings.UpscaleRenderScale < 0.999f)
                    plan.Upscaler = U::CAS;
                else
                    plan.CASSharpen = true;
            }
            else
                plan.Upscaler = LegacyUpscaler(settings.AntiAliasing);
        }
        return plan;
    }

    bool MigrateLegacy(PostProcessSettings& settings)
    {
        if (!IsLegacyUpscaler(settings.AntiAliasing))
            return false;
        const AntiAliasingMode old = settings.AntiAliasing;
        settings.AntiAliasing = AntiAliasingMode::TAA;
        if (old == M::CAS)
        {
            if (settings.UpscaleRenderScale < 0.999f)
            {
                settings.Upscaler = U::CAS;
                settings.UpscaleQuality = UpscaleQualityMode::Custom;
            }
            else
            {
                settings.Sharpen = true;
                settings.SharpenMode = SharpenMethod::CAS;
                settings.SharpenAmount = settings.UpscaleSharpness;
            }
        }
        else
        {
            settings.Upscaler = LegacyUpscaler(old);
            settings.UpscaleQuality = UpscaleQualityMode::Custom;   // in the old version the internal resolution was UpscaleRenderScale directly
        }
        return true;
    }

    float RenderScale(const PostProcessSettings& settings, AntiAliasingMode resolvedAA, UpscalerMode resolvedUpscaler)
    {
        // Supersampling draws at a higher resolution than native: the upscaler is not used
        // meanwhile
        switch (resolvedAA)
        {
            case M::SSAA:   return std::clamp(settings.SSAAScale, 1.25f, 4.0f);
            case M::OGSSAA: return std::clamp(std::round(settings.SSAAScale), 2.0f, 4.0f);
            case M::FSAA:   return 2.0f;
            default:        break;
        }
        if (resolvedUpscaler == U::None)
            return 1.0f;
        const UpscaleQualityMode quality = IsLegacyUpscaler(settings.AntiAliasing) ? UpscaleQualityMode::Custom : settings.UpscaleQuality;
        const float scale = GetQualityModeScale(quality, settings.UpscaleRenderScale);
        // NIS upscales at most 2x (NVScalerUpdateConfig accepts a ratio of 0.5 .. 1)
        return resolvedUpscaler == U::NIS ? std::max(scale, 0.5f) : scale;
    }
}
