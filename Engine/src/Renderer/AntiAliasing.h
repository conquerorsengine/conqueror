#pragma once

#include "Core/Base/Base.h"
#include "Renderer/RenderSettings.h"

#include <string>

// Anti-aliasing and upscaling methods: name, category, description and availability on this system (GPU / driver /
// operating system). Two separate settings as in Unity / Unreal: Anti-Aliasing the methods running at native resolution,
// Upscaling the upscalers from a low internal resolution to the output. The methods themselves are in PostProcessStack.
namespace Conqueror::AntiAliasing
{
    // The categories of the Anti-Aliasing menu (submenus in the menu)
    enum class Group
    {
        PostProcess,     // spatial methods on the tone-mapped image
        Multisample,     // hardware multisampling
        Supersampling,   // drawing at a higher resolution than native
        Temporal,        // temporal
        VendorNative,    // the native-resolution mode of the vendor methods (DLAA, FSR AA, XeSS AA)
        Legacy           // upscalers in the AA list of old versions: not in the menu, converted when loading
    };

    struct ModeInfo
    {
        AntiAliasingMode Mode;
        const char* Name;          // short name (UI / script / console)
        const char* FullName;      // expansion
        Group Category;
        const char* Description;   // what it does (one sentence)
    };

    struct UpscalerInfo
    {
        UpscalerMode Mode;
        const char* Name;
        const char* FullName;
        const char* Description;
        bool Temporal;             // a temporal upscaler (replaces anti-aliasing with its own history)
    };

    struct Availability
    {
        bool Available = true;
        const char* Reason = "";   // why, if it is not available (shown in the UI)
    };

    // GPU capabilities (read from the GL context on the first call)
    struct Caps
    {
        bool Queried = false;
        bool NVCoverage = false;      // GL_NV_framebuffer_multisample_coverage (CSAA)
        bool AMDAdvancedMS = false;   // GL_AMD_framebuffer_multisample_advanced (EQAA)
        bool SampleShading = false;   // GL 4.0 per-sample shading (SGSSAA / RGSS)
        int MaxSamples = 4;
        bool Compute = true;              // compute shaders (GL 4.3 / ES 3.1): NIS, CMAA 2, FSR 2; not on macOS GL 4.1 and WebGL 2
        bool ImageAtomics = true;         // image atomics (imageAtomic*, r32ui): CMAA 2, FSR 2; on Metal only with Metal 3.1 texture atomics
        bool SmallImageFormats = true;    // compute shaders write images of one or two small channels (r16f, rg16f, rg8): FSR 2; not in OpenGL ES
        bool MultisampleTextures = true;  // sampler2DMS (GL 3.2 / ES 3.1): SRAA; not on WebGL 2
        bool NVIDIA = false;
        bool AMD = false;
        bool Intel = false;
        bool Apple = false;
        bool Qualcomm = false;
        bool ARM = false;
        bool NVIDIARTX = false;       // NVIDIA RTX (with tensor cores, Turing and later): DLSS / DLAA hardware
        bool IntelArc = false;        // Intel Arc / Xe2 (XMX cores): XeSS's XMX path
        bool Software = false;        // a software driver (llvmpipe, lavapipe, SwiftShader, softpipe, Microsoft Basic Render)
        bool LongShaders = true;      // the driver compiles TAA's programs in a usable time; Apple's software OpenGL was not done after seven minutes
        bool NGXRuntime = false;      // the NVIDIA NGX runtime installed with the driver (the library DLSS loads from)
        bool XeSSRuntime = false;     // the Intel XeSS library (libxess.dll) was found
        std::string Vendor, Renderer; // GL_VENDOR / GL_RENDERER
        std::string Simulated;        // the simulated GPU preset (empty: the real GPU)
    };

    // The capabilities the menus and selection rules use: the simulated GPU's if GPU simulation is on
    CQ_API const Caps& GetCaps();
    // The capabilities of the real GPU in this computer (drawing is always done with these)
    CQ_API const Caps& GetRealCaps();

    // GPU simulation (a test setting): the engine sets up the menus and selection rules as if on another GPU (RTX 4090,
    // Intel Arc, RX 7900 ...). The method itself is not simulated: a method the real GPU cannot run falls back to its
    // nearest counterpart in drawing. "" or "off" returns to the real GPU; false for an unknown preset. The environment
    // variable CQ_SIMULATE_GPU / --simulate-gpu=<name>
    struct GPUPreset
    {
        const char* Id;
        const char* Vendor;
        const char* Renderer;
        bool NVCoverage, AMDAdvancedMS, SampleShading;
        int MaxSamples;
        bool Compute, MultisampleTextures, NGXRuntime, XeSSRuntime;
    };
    CQ_API bool SetSimulatedGPU(const std::string& preset);
    CQ_API const std::string& GetSimulatedGPU();
    CQ_API int GetGPUPresetCount();
    CQ_API const GPUPreset& GetGPUPreset(int index);

    // ---- Anti-Aliasing
    CQ_API int GetModeCount();
    CQ_API const ModeInfo& GetInfo(AntiAliasingMode mode);
    CQ_API const char* GetGroupName(Group group);
    CQ_API Availability GetAvailability(AntiAliasingMode mode);
    CQ_API bool IsSupersampling(AntiAliasingMode mode);
    // A method looking at a single frame (not using temporal accumulation): FXAA, SMAA, MSAA, supersampling ... (except None
    // and the temporal methods). With these the "Temporal Stability" layer can stabilise flickering fine details
    CQ_API bool IsSingleFrame(AntiAliasingMode mode);
    // The anti-aliasing working on a tone-mapped single frame (FXAA, SMAA, MLAA, CMAA, DEAA). With "Temporal Stability" on
    // these work with TAA's accumulation (sub-pixel jitter + history); the method is applied only to the pixels without a TAA
    // history
    CQ_API bool IsPostProcess(AntiAliasingMode mode);
    // "Temporal Stability" runs TAA's programs: false on a driver that cannot compile them in a usable time (Caps::LongShaders)
    CQ_API bool HasTemporalStability();
    CQ_API bool IsLegacyUpscaler(AntiAliasingMode mode);

    // The nearest real counterpart if the chosen method cannot run on this system (CSAA -> EQAA / 8x MSAA, DLAA ->
    // TAA ...). The fallback reason is logged once per method
    CQ_API AntiAliasingMode ResolveForThisSystem(AntiAliasingMode mode);

    // ---- Upscaling
    CQ_API int GetUpscalerCount();
    CQ_API const UpscalerInfo& GetUpscalerInfo(UpscalerMode mode);
    CQ_API Availability GetUpscalerAvailability(UpscalerMode mode);
    CQ_API UpscalerMode ResolveUpscalerForThisSystem(UpscalerMode mode);
    CQ_API const char* GetQualityModeName(UpscaleQualityMode mode);
    CQ_API float GetQualityModeScale(UpscaleQualityMode mode, float customScale);

    // The plan applied this frame (the AA-list upscalers in old scenes are interpreted without changing the
    // setting)
    struct Plan
    {
        AntiAliasingMode AA = AntiAliasingMode::None;
        UpscalerMode Upscaler = UpscalerMode::None;
        bool CASSharpen = false;   // sharpening with CAS
    };
    CQ_API Plan GetPlan(const PostProcessSettings& settings);

    // If an old scene / script / console value is an upscaler in the AA list (FSR, DLSS, TSR, CAS ...), converts the setting
    // into the new structure: Anti-Aliasing TAA, the upscaler into Upscaling (CAS at native resolution: sharpening). true if it
    // changed something
    CQ_API bool MigrateLegacy(PostProcessSettings& settings);

    // The internal resolution factor: supersampling > 1, upscalers < 1, the others 1
    CQ_API float RenderScale(const PostProcessSettings& settings, AntiAliasingMode resolvedAA, UpscalerMode resolvedUpscaler);
}
