#pragma once

#include <algorithm>
#include <cmath>
#include "Core/Base/Base.h"
#include "RHI/Framebuffer.h"
#include "RHI/Shader.h"
#include "RHI/VertexArray.h"
#include "Renderer/RenderSettings.h"
#include "Scene/Scene.h"

#include <memory>
#include <vector>

namespace Conqueror { class FSR2Upscaler; class DLSSUpscaler; class XeSSUpscaler; class MetalFXUpscaler; }

namespace Conqueror
{
    class ExactDepth;
    struct RenderCamera;

    // The HDR render targets and the post-process chain of a view (the editor viewport, the game
    // panel, the runtime window). Every view has its own instance; so panels of different sizes do
    // not recreate each other's targets every frame.
    class CQ_API PostProcessStack
    {
    public:
        PostProcessStack();   // defined in PostProcess.cpp (FSR2Upscaler is an incomplete type)
        ~PostProcessStack();
        PostProcessStack(const PostProcessStack&) = delete;
        PostProcessStack& operator=(const PostProcessStack&) = delete;

        // Binds the HDR scene target (RGBA16F + depth, MSAA from the quality setting)
        void BeginScene(uint32_t width, uint32_t height);
        // Pixel Perfect Camera (Upscale Render Texture): nearest-neighbour sampling in the last pass, AA
        // off
        void SetPointUpscale(bool on) { m_PointUpscale = on; }
        void EndScene();

        // Runs the whole chain and writes the result into the framebuffer bound RIGHT NOW. litScene: the scene has lit 3D
        // content (Scene::HasRenderable3D); in pure 2D neutral tone mapping keeps the colours
        void Render(const PostProcessSettings& settings, const RenderCamera& camera, float time, bool litScene = true);
        // 317: the editor's Ambient Occlusion view: SSAO is computed even with the other effects off and multiplied raw with the image
        // (the material AO) (no tone mapping / exposure), like Unreal's AO visualisation and Unity HDRP's SSAO debug view
        void SetAmbientOcclusionView(bool on) { m_AOView = on; }
        // 363: editor debug views (Ambient Occlusion, Lighting Only, Normals, ...) turn the effects off (settings.Enabled false) but keep the
        // project's anti-aliasing and upscaler: anti-aliasing only smooths edges and does not change what a view shows. With FXAA in their place
        // the thin gaps between the cubes flickered in the Ambient Occlusion view while moving the camera
        void SetDebugViewAntiAliasing(bool on) { m_DebugViewAA = on; }

        void ApplyHaloFlare(const glm::vec2& lightScreenPos, const glm::vec3& lightColor,
                            bool lightVisible, bool haloEnabled, std::shared_ptr<class Texture2D> haloTexture,
                            float haloStrength, bool flareEnabled, float flareStrength,
                            const std::vector<struct Scene::FlareElement>& flareElements);

        uint32_t GetSceneColorTexture() const;
        uint32_t GetSceneDepthTexture() const;
        // This frame's object motion vectors (x >= 5000: no velocity; w: 1 a moving object, 2 an object's place in the previous frame, 3 a
        // newly appearing sprite); 0 if this frame was not drawn (no moving / deleted objects, not a temporal method). The Viewport grid's
        // coverage history is not used where an object left (291 / 292)
        uint32_t GetObjectVelocityTexture() const { return m_FinalHasVelocity ? m_Velocity.Texture : 0; }
        // Copies the scene depth into the depth attachment of another framebuffer (nearest sample if the size differs; 274: so the
        // Screen UI drawn over the final image in the Viewport stays behind objects)
        void CopySceneDepthTo(uint32_t framebuffer, uint32_t width, uint32_t height) const;
        uint32_t GetAOTexture() const { return m_AOBlur.Texture; }
        uint32_t GetBloomTexture() const { return m_BloomMips.empty() ? 0 : m_BloomMips[0].Texture; }
        uint32_t GetWidth() const { return m_Width; }
        uint32_t GetHeight() const { return m_Height; }
        // The anti-aliasing method and upscaler applied this frame (the nearest counterpart if the chosen method is not on this
        // system) and the internal resolution multiplier (SSAA > 1, upscaler < 1)
        AntiAliasingMode GetAppliedAntiAliasing() const { return m_AAMode; }
        UpscalerMode GetAppliedUpscaler() const { return m_Upscaler; }
        float GetRenderScale() const { return m_RenderScale; }
        std::shared_ptr<Framebuffer> GetSceneFramebuffer() const { return m_SceneFramebuffer; }

        // Old API compatibility (AA only; no tone mapping)
        void ApplyFXAA();
        void ApplySMAA();
        void ResetHistory() { m_HistoryValid = false; m_HasPrevViewProj = false; }
        // All temporal histories (TAA, TAAU, FSR 2, SMAA T2x, stability, GI, clouds) restart: part of the image changed at once (the
        // grid / gizmos were turned off in the editor) or the view was not drawn for a while
        void ResetTemporalHistory();
        // Tests: the jitter sequences (TAA 16, TAAU / FSR 2 ...) continue from a frame index whose remainder by 16 is the given phase,
        // and the temporal histories restart. The index only counts the frames this view drew, so a test's result depended on how long
        // the view had been hidden before (which tab was in front when the editor opened)
        void AlignJitterPhase(uint32_t phase);
        // Debug view (F1 wireframe / F2 unlit / F4 lighting only in the game, 275): the TAA history, the previous frame's matrix and depth,
        // auto exposure and the screen-space GI history freeze in their state at the last lit frame (TAA and jitter off). On returning to F3
        // the image comes back at once in its settled state: the old mode does not blend into the new one and fade out transparently, and a
        // reset history does not reconverge for seconds. If the camera moved a lot meanwhile, the camera cut check resets the history. The
        // temporal upscalers that cannot be frozen (TAAU, FSR 2, DLSS, XeSS, MetalFX, SGSR 2, SMAA T2x, stability) restart on entry and exit
        void SetHoldTemporalHistory(bool hold);
        // Warming up the temporal history (339 / 328): if the history of a temporal method (TAA, TAAU, FSR 2, DLSS, XeSS, MetalFX, SGSR 2,
        // SMAA T2x, stability) restarted this frame (the view is drawn for the first time or again after a while: Play / Stop, a tab change;
        // the method, resolution or a view option changed; a camera cut), the history starts from a single sample and in the first frames
        // every jitter position changes the image a lot: detail thinner than an internal resolution pixel (the gaps between cubes) blinks for
        // ~10 frames. If the view draws the same scene state (without advancing time, drawing only) as many more times as the returned number,
        // every draw accumulates the next position of the jitter sequence and the image comes in settled on the first frame (a one-off extra
        // draw time). The returned number is the rest of the jitter cycle (native TAA 15, 67 % TAAU / FSR 2 17); 0 if not needed. cameraCut:
        // the reason is a camera cut (a teleport during play: the caller may skip it so the game does not hitch). The flag is cleared when
        // read
        // sizeOnly: the restart is only because the view's size changed (Maximize On Play, the panel size): the view may spread the warm-up
        // over the next frames (386: 8-16 redraws in one frame froze when maximising)
        uint32_t TakeTemporalWarmup(bool* cameraCut = nullptr, bool* sizeOnly = nullptr);
        // The view showed its last image again in this application frame without drawing, because nothing the image depends on changed
        // (the editor Scene view's idle hold). For the stale history test this is a drawn frame: the history is still this camera's image
        // of this scene. Without it the first draw after a hold (the refresh every 45th frame, the first frame of a camera move) took the
        // held frames for a view that was not drawn for a while, restarted the temporal history and drew the whole jitter cycle in one
        // frame (85 ms on the RX 580 with the FPS template, ~1 s with a software renderer)
        void ContinueHeldFrame();
        // r.RebuildSync: in the first draws after the scene targets are rebuilt, wait for the GPU to finish (EndScene; an AMD Polaris
        // measure)
        static void SetRebuildSync(bool on);
        static bool GetRebuildSync();
        static bool FlushBeforeRedraw();
        // r.CloudDome: volumetric clouds accumulate in a dome in direction space (360; 0: the old
        // screen-space path)
        static void SetCloudDome(bool on);
        // r.RayDepthTiles: the SSGI and SSR rays look at the nearest depth of each block of the screen first (DepthTiles.cqsh; the same picture, 0 for comparison)
        static bool GetRayDepthTiles() { return s_RayDepthTiles; }
        static void SetRayDepthTiles(bool enabled) { s_RayDepthTiles = enabled; }
        // r.TAAUPlain: the pixels of TAA + an upscaler that need only a small part of the resolve get a small program (TAAUPlain.cqsh, TAAUStillPlain.cqsh; the same picture, 0 for comparison)
        static bool GetTAAUPlain() { return s_TAAUPlain; }
        static void SetTAAUPlain(bool enabled) { s_TAAUPlain = enabled; }
        // r.TAAURawFrames: while the camera moves TAAU's pixels come from the raw samples of the last frames (RawFrame.cqsh, ExactHist.cqsh)
        static bool GetTAAURawFrames() { return s_TAAURawFrames; }
        // The shadows of moving objects apart from TAAU's history (RunSunShadow)
        static bool GetTAAUSunShadow() { return s_TAAUSunShadow; }
        static void SetTAAUSunShadow(bool enabled) { s_TAAUSunShadow = enabled; }
        static void SetTAAURawFrames(bool enabled) { s_TAAURawFrames = enabled; }
        static bool GetCloudDome();
        // 291: if an object was deleted / hidden in the editor while the camera was still and what is behind it opened (objectsVanished,
        // Renderer3D::HasVanishedObjects), the rest of the jitter cycle to draw in the same frame: the opened area was made of a single jittered
        // low-resolution sample on the first frame and settled in eight frames (behind the deleted cube the wall's top edge and the tile lines
        // were stair-stepped / blurry for a few frames). Only while the camera is still and with a jittered temporal method; not called in the
        // game (continuously appearing / disappearing objects like bullet trails would cause hitches)
        uint32_t TakeDisocclusionWarmup(bool objectsVanished);
        uint32_t WarmupPhases() const;   // the number of phases of the active temporal method's jitter cycle other than this frame
        uint32_t m_DisocclusionCalls = 0, m_LastDisocclusionWarmup = 0xFFFF0000u;
        uint32_t m_EditRestartLeft = 0, m_EditRestartIndex = 0;   // 368: native TAA frames left in an edit warm-up's re-accumulation

        // Renderer3D: the Temporal AA subpixel jitter (NDC) if drawing into this view's scene target right
        // now
        static bool GetCurrentJitter(glm::vec2& outNDC);
        // Applies this frame's TAA subpixel jitter to a view-projection matrix (only while drawing into the scene target; otherwise it does
        // not touch it). 2D world drawing (sprites, text, world canvases) must be drawn with the same jitter as the 3D scene: the edges of a
        // sprite drawn without jitter fell on the same pixels every frame, TAA could not smooth them, and slanted edges stayed stair-stepped
        static void ApplyCurrentJitter(glm::mat4& viewProjection);
        // Does this view want motion data this frame (object motion vectors, the motion flag, the previous position): the
        // temporal methods and the temporal stability layer of the single-frame methods. The jitter is applied only with
        // GetCurrentJitter
        static bool WantsMotionData();
        // True if drawing into this view's scene target right now and the temporal stability layer of the single-frame
        // methods is on (when the reactive mask cannot be written, with MSAA, particles report their screen rectangles)
        static bool IsStabilityActive();
        // Liste 1 item 8: drawing into this view's scene target in the first frame after its targets changed (a new allocation or a set taken
        // back from the pool): Renderer3D puts a memory barrier before every opaque draw (the radeonsi Hyper-Z race, see Renderer3D::FlushOpaque)
        static bool WantsOpaqueDrawSync();
        // The mip bias of the material textures (log2(internal scale), negative) if drawing into this view's scene target right
        // now and the upscaler draws at an internal resolution; 0 at native resolution / with supersampling
        static float GetCurrentTextureLodBias();
        // 401: our TAAU's extra (negative) mip bias for strongly minified textures seen face-on (RenderParams.y), 0 otherwise
        static float GetCurrentTemporalDetailLodBias();
        // Liste 1 item 7: nearer textures take that bias too (RenderParams.z). Only our TAAU: SGSR 2 accumulates in its own way and was not measured with it
        static bool GetCurrentNearDetailLod();
        // Liste 1 item 7: how the camera moved since the previous frame of the view being drawn (viewProj: this frame's, without the jitter): xyz
        // the eye's movement in the world, w the image centre's shift by turning in internal pixels. A field of view change alone is zero (the
        // centre stays). Zero without a previous frame
        static glm::vec4 GetCurrentCameraMotion(const glm::mat4& viewProj);
        // Did the last picture take short light changes (a muzzle flash, a brake light) out of what the temporal upscaler accumulates (RenderLDRSplit): the textures keep their finer level
        // then (LightingLodScale)
        static bool AreLightChangesSplit(const void* view);

        // Liste 1 items 2, 4, 7, 11: did the previous picture use the raw samples of the last frames (r.TAAURawFrames): the textures take the finer level in motion too (RenderParams.w,
        // 0..1). 2: the camera stands. cameraMotion: GetCurrentCameraMotion
        static float GetCurrentRawFrames(const glm::vec4& cameraMotion);
        // The view whose scene target is being drawn right now (the Renderer3D motion mask key)
        static const void* GetCurrentStack();
        // The scene depth if drawing into this view's (non-multisampled) scene target right now, otherwise 0.
        // Transparent draws that do not write depth (particles) may sample it: they fade softly near a surface (soft
        // particles)
        static uint32_t GetCurrentSceneDepth();
        // The sample count of the scene depth of the view being drawn (MSAA; the coverage samples with EQAA / CSAA; 1 if
        // there is no view)
        static uint32_t GetCurrentSamples();
        // Post.HDR off: what is drawn now goes into a target with the display's colours (the scene's programs do the exposure and the tone mapping)
        static bool IsCurrentDirect();
        float GetDisplayExposure() const { return m_DisplayExposure; }
        int GetDisplayTonemapper() const { return m_DisplayTonemapper; }
        // The colour to clear the scene's target with (after BeginScene): the linear colour, with Post.HDR off the one the display shows
        glm::vec3 SceneClearColor(const glm::vec3& linear) const;
        // Post.HDR off: false if nothing is drawn over the finished picture against the scene's depth (the player). The depth then never leaves the GPU's tile memory
        void SetKeepSceneDepth(bool keep) { m_KeepSceneDepth = keep; }
        // The view needs the linear HDR image whatever the settings say (path tracing writes into it)
        void SetNeedHDR(bool need) { m_NeedHDR = need; }
        // The upscaler resolved in the last frame and (310) the spatial upscaler that only sharpens at the output
        // resolution (None if none)
        UpscalerMode GetResolvedUpscaler() const { return m_Upscaler; }
        UpscalerMode GetSpatialSharpener() const { return m_SpatialSharpener; }
        // The TAA reactive mask: transparent draws that do not write depth / the motion flag (particles) write the pixels
        // they cover here; TAA does not trust the history in those pixels. Begin binds the mask's framebuffer (0 if this
        // view's TAA scene target is not being drawn), End binds the scene target back
        static uint32_t BeginReactiveDraw();
        // Can this view use the reactive mask (a jittered single-sample scene target; the framebuffer binding is not
        // checked): a moving transparent mesh is written into the mask pixel by pixel instead of a screen rectangle
        static bool CanDrawReactive();
        // GBAA / SRAA: will this view's opaque geometry be gathered this frame and redrawn with a special shader (Renderer3D
        // asks while the scene target is bound)
        static bool WantsGeometry();
        // 355: the editor grid asks for a record of the opaque draws in this view's scene drawing (the exact depth with
        // Renderer3D::RenderGeometryDepth). The Viewport sets it every frame by whether it draws the grid over the final image
        void SetWantDepthReplay(bool want) { m_WantDepthReplay = want; }
        static void EndReactiveDraw();
        // 397: separate translucency for native TAA (Unreal's separate translucency): the scene calls Begin / End around its particle draws,
        // a particle system calls NoteTranslucentDraw right before its colour draw. The scene colour is copied before the first particle
        // draw and after the last; TAA accumulates the image without the particles and the particles' contribution is added to the
        // shown image only
        static void BeginParticleTranslucency();
        static void NoteTranslucentDraw();
        static void EndParticleTranslucency();
        // 397: the particles' transmittance (what share of the scene behind is still seen: the product of 1 - alpha of the alpha-blended
        // and premultiplied particles) is written by a third draw of the particle between Begin / EndTransmittanceDraw (0: not wanted)
        static uint32_t BeginTransmittanceDraw();
        static void EndTransmittanceDraw();
        // The SSR normal / roughness buffer (0 if none)
        uint32_t GetSceneNormalTexture() const;
        // Sun shadow (0 shadow .. 1 lit), with TAA on: a surface whose shadow changes does not trust
        // the history
        uint32_t GetSceneShadowMaskTexture() const;
        // 290: the scene's indirect lighting (attachment 4, with AO on; PBRForwardFragment.glsl): AO is applied
        // only to this
        uint32_t GetSceneIndirectTexture() const;
        // Renderer3D::BeginScene (with the scene target bound, after the view's clear): clears the indirect lighting attachment to 0 (AO
        // is not applied to the pixels of shaders that do not write it; the general clear wrote the background colour)
        static void PrepareCurrentScene();
        // SSGI albedo buffer (0 if there is none)
        uint32_t GetSceneAlbedoTexture() const;

    private:
        struct RenderTarget
        {
            uint32_t Framebuffer = 0;
            uint32_t Texture = 0;
            uint32_t Width = 0;
            uint32_t Height = 0;
        };

        void CreateTarget(RenderTarget& rt, uint32_t width, uint32_t height, uint32_t internalFormat);
        void DestroyTarget(RenderTarget& rt);
        void ReleaseCloudDome(RenderTarget& rt);
        void EnsureTargets(uint32_t width, uint32_t height);
        bool WantsDirect(const PostProcessSettings& settings) const { return !settings.HDR && !m_NeedHDR && !m_AOView; }
        void SetDirectWishes(const PostProcessSettings& settings, bool litScene);
        void BindSceneTarget();
        bool CreateTileFramebuffer(uint32_t samples);
        void DestroyTileFramebuffer();
        void EndDirectScene();
        void RenderDirect(const PostProcessSettings& settings, bool litScene);
        // Anti-aliasing and upscaling: the real application of the chosen methods this frame (an orthographic camera, point
        // magnification, a method not on the system, the upscalers in old scenes' AA lists)
        void ResolveAntiAliasing(const PostProcessSettings& settings, const RenderCamera& camera, bool litScene);
        // EQAA (AMD) / CSAA (NVIDIA): a renderbuffer framebuffer with more coverage samples than colour
        // samples
        bool CreateCoverageFramebuffer(uint32_t width, uint32_t height);
        void DestroyCoverageFramebuffer();
        // The SMAA area / search textures (Jimenez, External/smaa/Textures)
        void EnsureSMAATextures();
        // The NIS coefficient textures (2x64 RGBA32F) and the constant buffer
        void EnsureNISResources();
        // The object velocity pass (TAA, SMAA T2x): moving opaque objects into m_Velocity; true if
        // drawn
        bool RenderObjectVelocity(const RenderCamera& camera);
        // Draws the GBAA edge distance (RG16F) or the SRAA multisampled normal + depth target (before the last
        // pass)
        void RenderAAGeometry(const RenderCamera& camera);
        void DestroySRAATargets();
        void EnsureCMAA2Resources(uint32_t width, uint32_t height);
        void DestroyCMAA2Resources();
        // Applies CMAA2 in place on the texture (RGBA8, internal resolution)
        void RunCMAA2(uint32_t texture);
        // The MSAA colour resolve (tone-mapping weighted; a wide tent filter with TXAA)
        void ResolveMultisampleColor();
        void RunSSAO(const PostProcessSettings& settings, const RenderCamera& camera, float time);
        void RunBloom(const PostProcessSettings& settings);
        // target / source: into another target with another HDR input (354: the image with the short light change removed); the
        // defaults are m_LDR and the scene
        void RunComposite(const PostProcessSettings& settings, float time, RenderTarget* target = nullptr, uint32_t source = 0);
        void SetDisplayUniforms(Shader& shader, const PostProcessSettings& settings, float time);
        void BindDisplayTextures(uint32_t scene);
        bool SunShadowReady() const;
        bool RunSunShadow(const PostProcessSettings& settings, uint32_t input, uint32_t exactDepth, uint32_t outW, uint32_t outH, uint32_t regionMap = 0);
        // 354 / 338: the image with the short light change removed into m_LDRUnlit (true if there
        // is a short change)
        // 397: TAAU / FSR 2 (the LDR temporal methods): the LDR image without the particles (separate translucency: the scene - (after -
        // before) through Composite) and, with lightSplit, without a short light change (RenderTransientSplit) into m_LDRUnlit; false if there
        // is neither. m_LDRSplitParticles tells whether the particles were split off (the shown image lays them over with the transmittance)
        bool RenderLDRSplit(const PostProcessSettings& settings, bool historyValid, bool lightSplit);
        // The particles were captured this frame and fit the scene's size (separate translucency)
        bool TranslucencyReady() const;
        // 397: this frame's particle layer of TAAU / FSR 2 (TransientLight mode 5) from lit, m_LDRUnlit and the transmittance, a faint layer
        // averaged with the previous frame's; the layer texture (internal size), 0 if the particles were not split off
        uint32_t ResolveLDRParticleLayer(uint32_t lit);
        bool RenderTransientSplit(const PostProcessSettings& settings, bool historyValid, uint32_t source = 0);
        void RunFinal(const PostProcessSettings& settings, uint32_t outputFramebuffer, const int outputViewport[4]);
        // The jitter holder while the camera is still, for the temporal upscaler's output (FSR2Hold.cqsh); the result texture. owner: 1 FSR 2, 2 SGSR 2, 3
        // TAA (before NIS)
        uint32_t RunStillHold(int owner, uint32_t source, uint32_t w, uint32_t h, uint32_t reactive, uint32_t motion, bool still, bool reset);
        // 310 / 149: the chosen spatial upscaler's sharpening on the temporal upscaler's output (at the output resolution) (NIS -> NVSharpen,
        // FSR 1 -> RCAS, CAS -> CAS); returns source if there is no m_SpatialSharpener
        uint32_t RunSpatialSharpener(uint32_t source, uint32_t w, uint32_t h, float sharpness);
        float FSRMotionSharpness(float scale);

        // The Unreal render package (PostProcessEffects.cpp): SSR + volumetric fog / cloud composite, TAA, depth of
        // field, motion blur, auto exposure. Each runs only while on and sets up its targets at first use.
        void RunSceneEffects(const PostProcessSettings& settings, const RenderCamera& camera, float time);
        void ApplyAOViewBeforeAA();   // 363
        void RunTAA(const PostProcessSettings& settings, const RenderCamera& camera);
        void RunDepthOfField(const PostProcessSettings& settings, const RenderCamera& camera);
        void RunMotionBlur(const PostProcessSettings& settings, const RenderCamera& camera);
        void RunAutoExposure(const PostProcessSettings& settings, float deltaTime);
        void EnsureTarget(RenderTarget& rt, uint32_t width, uint32_t height, uint32_t internalFormat);
        RenderTarget& NextHDRTarget();
        // Full Screen Pass (Image Effect Shader): source texture -> target
        bool RunFullScreenPass(const struct FullScreenPassEntry& pass, uint32_t source, RenderTarget& target, float time);
        RenderTarget m_AfterPass[2];
        glm::mat4 JitteredProjection(const RenderCamera& camera) const;
        // Is the camera still this frame: the view-projection is the same as the previous frame's, or the shift on screen (the corners
        // and the centre, at ~2 m / ~20 m / the far plane) is below 0.05 pixels (327 / 328: exponentially approaching values like the
        // aim / eye height moved the camera sub-pixel for 50+ frames, and the temporal methods drew through the motion path during
        // that time and made the gaps between the cubes flicker)
        bool IsCameraStill(const glm::mat4& viewProj) const;
        // 327 / 328: did only the field of view widen this frame (the camera neither moved nor turned; the image shrinks around its
        // centre, e.g. releasing the aim). Such a motion does not blur the history: it is resampled at a smaller scale
        bool IsFieldOfViewWidening(const glm::mat4& viewProj) const;
        uint32_t RunEdgeMask(uint32_t w, uint32_t h);
        bool m_MotionTilesShadows = false;     // the tiles say where a moving shadow can reach (the camera still)
        uint32_t m_MotionTilesReactive = 0;    // the coverage texture they were made from (0: none)
        uint32_t RunMotionTiles(uint32_t mask = 0, uint32_t reactive = 0, bool maskReactive = false);   // mask: MovingShadowMask.cqsh's (TAAU, the camera moving), 0 none, maskReactive: it holds a coverage; reactive: the holder's coverage
        void ReleaseEffectTargets();

        std::shared_ptr<Framebuffer> m_SceneFramebuffer;     // may be MSAA
        std::shared_ptr<Framebuffer> m_ResolvedFramebuffer;  // MSAA resolved (null if none)
        RenderTarget m_AO;        // half resolution: ray-traced AO
        RenderTarget m_AOFull;    // full resolution: SSAO (326)
        RenderTarget m_AOBlur;    // the blurred occlusion, at the source's resolution
        // Liste 4 item 4: the previous drawing's blurred occlusion (TAA compares it with this one near moving objects); m_AOHasFrame: m_AOBlur
        // holds the last drawing's occlusion (AO ran in it)
        RenderTarget m_AOPrev;
        bool m_AOHasFrame = false;
        bool m_AOPrevValid = false;
        std::vector<RenderTarget> m_BloomMips;   // the downsampling chain
        std::vector<RenderTarget> m_BloomUp;     // the upsampling chain (so there is no feedback loop)
        RenderTarget m_LDR;
        // 354: with FSR AA, the HDR scene with the contribution of the short light change (a muzzle flash) removed and its Composite
        // output (FSR 2's input), and the display with the lit / unlit difference added to the FSR 2 output
        RenderTarget m_TransientHDR, m_LDRUnlit, m_FSR2Display;
        RenderTarget m_TAAUTransientDisplay;   // 338: TAAU's unlit output + the short light change difference
        RenderTarget m_TAAUTransientInput;     // 338: the anti-aliased input - the short light change difference
        float m_CompositeTime = 0.0f;
        uint32_t m_DitherFrame = 0;   // 336: the frame order of Composite's jitter pattern (the unlit second Composite uses the same)
        bool m_DitherAnimate = false;   // with a jittered temporal method the camera is moving: the pattern shifts; constant while still (the frames are bit-identical)
        glm::mat4 m_DitherPrevViewProj{ 1.0f };
        bool m_DitherPrevValid = false;
        RenderTarget m_SMAAEdges;
        RenderTarget m_SMAAWeights;    // SMAA / MLAA blend weights
        RenderTarget m_Temp;
        RenderTarget m_Temp2;          // a second LDR intermediate target at the internal resolution (chained final passes)
        RenderTarget m_Upscale;        // an intermediate target at the output resolution (FSR: EASU -> RCAS)
        uint32_t m_SMAAAreaTex = 0, m_SMAASearchTex = 0;
        uint32_t m_NISCoefScaler = 0, m_NISCoefUSM = 0, m_NISConstants = 0;   // the NVIDIA Image Scaling coefficient textures + constants
        // The Intel CMAA2 working resources (at the internal resolution): the edge and list-head textures (R32UI), the
        // buffers (shape candidates, deferred blend locations, blend items, counters, indirect dispatch arguments)
        uint32_t m_CMAA2Edges = 0, m_CMAA2Heads = 0;
        uint32_t m_CMAA2Buffers[5] = {};
        uint32_t m_CMAA2Width = 0, m_CMAA2Height = 0;
        // SMAA T2x: the SMAA output of two frames (LDR, alpha: the velocity magnitude); this frame's matrices / velocity state for
        // the T2x and TAAU resolves
        RenderTarget m_T2xHistory[2];
        int m_T2xIndex = 0;
        uint32_t m_T2xFormat = 0;
        glm::vec2 m_T2xJitterUV{ 0.0f };   // the jitter m_T2xHistory[m_T2xIndex] was drawn with
        bool m_T2xValid = false;
        bool m_FinalHasVelocity = false;
        glm::mat4 m_FinalInvViewProj{ 1.0f };
        glm::vec3 m_FinalCameraPos{ 0.0f };
        // AMD FSR 2 (Upscaling > FSR 2, Anti-Aliasing > FSR AA): the context, full-screen motion vectors, the output and the
        // camera info
        std::unique_ptr<FSR2Upscaler> m_FSR2;
        // NVIDIA DLSS / DLAA (an optional plug-in, Upscalers/DLSSUpscaler): the same inputs as FSR 2
        std::unique_ptr<DLSSUpscaler> m_DLSS;
        RenderTarget m_DLSSOutput;
        bool m_UseDLSS = false;
        bool m_DLSSValid = false;
        // Intel XeSS / XeSS AA (Windows, libxess.dll; Upscalers/XeSSUpscaler)
        std::unique_ptr<XeSSUpscaler> m_XeSS;
        RenderTarget m_XeSSOutput;
        bool m_UseXeSS = false;
        bool m_XeSSValid = false;
        // Apple MetalFX (the Metal back end; Upscalers/MetalFXUpscaler)
        std::unique_ptr<MetalFXUpscaler> m_MetalFX;
        RenderTarget m_MetalFXOutput;
        bool m_UseMetalFX = false;
        bool m_MetalFXValid = false;
        RenderTarget m_MotionVectors;
        RenderTarget m_FSR2Reactive;    // The FSR 2 reactive mask: m_Reactive + the shadow volumes of moving objects (R8)
        RenderTarget m_FSR2Composition; // FSR 2's transparency and composition mask: the pixels of the AR camera picture (R8)
        RenderTarget m_FSR2PrevShadow;  // the previous frame's sun shadow (the FSR 2 reactive mask: pixels whose shadow changed)
        RenderTarget m_FSR2Output;
        // The FSR AA thin-gap holder while the camera is still (260): the shown colour + the state (mean, variance), two
        // states alternating
        RenderTarget m_FSR2Hold;
        RenderTarget m_SpatialHold;   // 285: FSR AA + a spatial upscaler: the image at the output size before the holder
        RenderTarget m_FSR2HoldState[2];       // the FSR AA edge mean (rgb)
        uint32_t m_FSR2HoldIndex = 0;
        uint32_t m_FSR2HoldFramebuffer[2] = { 0, 0 };
        // 354: with FSR AA a short light change (a muzzle flash) is not written into FSR 2's history (ffx_fsr2_accumulate.h,
        // FSR2FreezeMask.cqsh)
        RenderTarget m_FSR2FreezeMask;  // the pixels that do not freeze: objects moving with their own velocity (internal resolution, R8)
        int m_FSR2LightChangeFrames = 0;
        int m_FSR2LightingState = -1;   // -1: not consumed this frame; 0 / 1: the FSR 2 block consumed it (the holder uses the same value)
        bool m_FSR2HoldValid = false;
        int m_FSR2HoldOwner = 0;
        uint32_t m_FSR2HoldFrame = 0;
        uint32_t m_FSR2HoldStillFrames = 0;
        bool m_TAALightingChanged = false;     // RunTAA saw a light change this frame (RunStillHold owner 3)               // 1 FSR 2, 2 SGSR 2 (so the state does not mix with another upscaler's output)
        // A camera shifting less than 0.02 pixels on screen (the floating-point jitter of the in-game character controller breaks the
        // strict m_CameraStill)
        bool m_CameraNearlyStill = false;
        // FSR AA + a spatial upscaler (NIS, FSR 1, CAS ...): FSR 2 anti-aliases at the internal resolution, and the chosen upscaler
        // does the magnification (like TAA + NIS). FSR 2 used to magnify itself and sharpen with RCAS, and the chosen upscaler never
        // ran (260)
        bool m_FSR2AtRenderRes = false;
        bool m_UseFSR2 = false;
        // The GBAA / SRAA geometry pass
        bool m_WantGeometry = false;      // the request for the next frame
        bool m_WantDepthReplay = false;   // the exact depth of the editor grid (only a draw record; the GBAA / SRAA targets are not set up)
        bool m_WantDepthReplayTAAU = false;   // TAAU's exact depth (TAAU ran last frame)
        bool m_GeometryReady = false;     // this frame's target was drawn
        RenderTarget m_GBAAEdges;
        uint32_t m_GeometryFramebuffer = 0;
        uint32_t m_SRAAFramebuffer = 0, m_SRAANormalMS = 0, m_SRAADepthMS = 0;
        uint32_t m_SRAAWidth = 0, m_SRAAHeight = 0;
        bool m_FSR2Valid = false;
        float m_FinalNear = 0.1f, m_FinalFar = 1000.0f, m_FinalFovY = 1.0f;
        // TAAU: the history at the output resolution (RGBA16F, LDR)
        RenderTarget m_TAAUHistory[2];
        RenderTarget m_TAAURejectAA;
        float m_TAAUMotionPeak = 0.0f;       // 341: the largest screen shift per frame of the last motion (internal pixels)
        bool m_TAAUWasStill = true, m_TAAUSettleReset = false;
        float m_TAAULastMotionPeak = 0.0f;   // the largest shift of the motion before stopping
        int m_TAAUStillFrames = 0;           // for how many frames the camera has been still
        RenderTarget m_TAAUExactFar;         // 334: the colour of a two-surface pixel's far surface (ExactFill.cqsh)
        RenderTarget m_TAAUMask;             // 386: the moving shadow volume, reactive, motion and sun shadow masks (internal resolution, MovingShadowMask.cqsh)
        RenderTarget m_TAAUShadowHist[2];    // the 3x3's sun shadow in moving shadow volumes (ping-pong; TAAU.cqsh ShadowOut)
        int m_TAAUShadowHistIndex = 0;
        RenderTarget m_TAAUSunLit, m_TAAUSunTone;          // moving shadows: the samples as if fully lit, how dark full shadow is (internal resolution, SunLit.cqsh)
        RenderTarget m_TAAUSunRegions;                     // the 16x16 pixel regions in reach of a moving shadow: the two passes are drawn there
        RenderTarget m_TAAUSunNow[2], m_TAAUSunState[2];   // ... this and the last frame's shadow on the picture (output resolution, SunNow.cqsh)
        int m_TAAUSunIndex = 0;
        bool m_TAAUSunValid = false;
        bool m_TAAUShadowHistValid = false;  // m_TAAUShadowHist[m_TAAUShadowHistIndex] was written by the last TAAU frame
        RenderTarget m_TAAUFarHist[2];       // 352: the far-surface colour history of two-surface pixels (ExactFill.cqsh)
        int m_TAAUFarHistIndex = 0;
        bool m_TAAUFarHistValid = false;
        // Liste 1 items 2, 4, 7, 11: TAAU's inputs of the last frames in which the camera moved, and this one's, eight places side by side (2 x 4) in one texture (RawFrame.cqsh). ExactHist.cqsh
        // makes the pixels of their samples
        struct RawFrame
        {
            glm::mat4 ViewProj = glm::mat4(1.0f);   // without the jitter
            glm::vec2 Jitter = glm::vec2(0.0f);     // in the picture's own coordinates (0 - 1)
            uint32_t Frame = 0;                     // m_FrameIndex + 1, 0: empty
            bool Velocity = false;                  // m_RawVelocity has the motion of its objects
        };
        static constexpr int kRawFrames = 8;   // this frame's among them
        RenderTarget m_RawTarget;
        RenderTarget m_RawVelocity;             // the same places: how the objects that move by themselves moved in that frame (made with the first of them)
        RawFrame m_RawFrames[kRawFrames];
        int m_RawNext = 0;
        bool m_RawUsed = false;   // in the last picture
        bool m_RawObjects = false;   // the camera stands: only for what moves by itself
        bool m_RawKept = false;      // the camera moves and the last picture's samples were kept for the next ones
        RenderTarget m_TAAUExactHist;        // 352: the Lanczos-3 sample of TAAU's history while moving (ExactFill.cqsh)
        RenderTarget m_TAAUDisplay;          // 338: the TAAU output shown in a light-frozen frame (the history stays as it was before the light)
        int m_TAAULightAge = 0;              // TAAU: frames since the light of the scene changed (up to 8)
        // How far the camera came forward from one frame to the next and its focal length / the previous one: how much the picture grew. While the camera stands: as in its last
        // moving frame, the history still carries what that motion left (the sharpening that makes up for it fades from the same amount)
        glm::vec2 m_PictureGrowth = glm::vec2(0.0f, 1.0f);
        void TrackPictureGrowth();
        bool m_TAAULightingChanged = false;  // TAAU consumed the light change this frame (RunStillHold owner 4)
        // 367: distance fog changes with the camera position; the composite also renders this frame with the previous camera's fog amount
        // and writes the display-space difference (internal resolution), TAAU adds it to the reprojected history
        RenderTarget m_FogDelta;
        bool m_FogDeltaValid = false;        // written by this frame's composite
        bool m_WantFogDelta = false;         // the TAAU path runs (decided at the end of the previous frame)
        bool m_WantDetailLodBias = false;    // 401: our TAAU (TAA + NIS ...) magnifies: the texture detail bias (decided at the end of the previous frame)
        bool m_FogDeltaRun = false;          // set before the composite: write the fog difference this frame
        glm::mat4 m_FogInvViewProj{ 1.0f };  // this frame's jittered inverse view-projection (scene depth -> world)
        glm::vec3 m_FogCameraPos{ 0.0f }, m_FogPrevCameraPos{ 0.0f };
        // The AR camera picture (Renderer3D::GetBackgroundImage) changes every frame without motion vectors: the temporal histories exchange
        // the previous picture for the current one (BackgroundHistory.cqsh for TAA's linear history, Composite.cqsh for those of display colours)
        RenderTarget m_BackgroundBefore;     // the picture of frame m_BackgroundBeforeFrame
        RenderTarget m_BackgroundShare;      // where it was seen in that frame: r nothing solid in front of it, g what transparent surfaces left of it
        glm::vec2 m_BackgroundShareJitterUV{ 0.0f };
        uint64_t m_BackgroundBeforeFrame = ~0ull;
        bool HasBackgroundBefore() const { return m_BackgroundBefore.Texture && m_BackgroundBeforeFrame + 1 == m_FrameIndex && m_HasPrevViewProj; }
        void ExchangeBackgroundInHistory(RenderTarget& history, bool hasCoverage, const RenderCamera& camera, float exposure, uint32_t regions);
        void ExchangeBackgroundInDisplayHistories(Shader& composite, float exposure);
        void KeepBackgroundImage();
        uint32_t m_BackgroundFramebuffer = 0;
        uint64_t m_BackgroundExchangedFrame = ~0ull;
        // The jitter phase count: native TAA 16, TAAU 8 x (output / internal)² (at least 16, at
        // most 64)
        uint32_t JitterPhaseCount() const
        {
            if (m_RenderScale >= 0.999f)
                return 16u;
            const float r = 1.0f / std::max(m_RenderScale, 0.25f);
            return std::clamp((uint32_t)std::ceil(8.0f * r * r), 16u, 64u);
        }                  // 292: the TAAU output, with FXAA on pixels whose history was just rejected (Unreal TSR rejection AA)
        int m_TAAUIndex = 0;
        bool m_TAAUValid = false;
        // 334: TAAU's exact depth (this and the previous frame; ExactDepth): a thin surface the internal samples missed this frame (the
        // sky strip under the bridge, the gaps between cubes) is told apart from a surface that really disappeared
        std::unique_ptr<ExactDepth> m_TAAUExact[2];
        bool m_TAAUExactValid[2] = { false, false };
        int m_TAAUExactIndex = 0;
        glm::mat4 m_TAAUExactViewProj{ 1.0f };   // the view-projection m_TAAUExact[m_TAAUExactIndex] was drawn with
        uint64_t m_TAAUExactSig = 0;              // and the signature of the recorded draws (Renderer3D::GetGeometryDepthSignature)
        // 399: FSR 2's edges use the exact depth too, in m_TAAUExact[0] (TAAU and FSR 2 never run in the same frame)
        bool m_FSR2ExactValid = false;
        // Snapdragon GSR 2: motion + depth clipping (internal resolution) and the history at the output resolution
        // (RGBA16F, LDR)
        RenderTarget m_SGSR2Motion;
        RenderTarget m_SGSR2History[2];
        int m_SGSR2Index = 0;
        bool m_SGSR2Valid = false;
        int m_SGSR2StillFrames = 0;
        glm::mat4 m_FinalViewProj{ 1.0f };   // this frame's unjittered view-projection (the TAAU disocclusion test)
        glm::mat4 m_FinalProjection{ 1.0f }; // this frame's unjittered projection (TAAU exact depth: the view distance)
        // The previous frame's scene depth (copied at the end of the frame): the TAA / TAAU disocclusion test. If the pixel's own
        // point was behind a nearer surface in the previous frame and that surface moved away, the history belongs to that
        // occluder (a trail / notch at the back edge)
        uint32_t m_PrevDepth = 0;
        uint32_t m_PrevDepthWidth = 0, m_PrevDepthHeight = 0, m_PrevDepthFormat = 0;
        bool m_PrevDepthValid = false;
        void SavePrevDepth(bool wanted);
        bool PrevDepthUsable() const;
        // The anti-aliasing plan (Renderer/AntiAliasing.h): applied this frame and requested for the next
        // frame
        AntiAliasingMode m_AAMode = AntiAliasingMode::None;
        float m_LastCameraStep = 0.0f;   // the camera's displacement in the previous frame (m): camera cut detection
        UpscalerMode m_Upscaler = UpscalerMode::None;
        UpscalerMode m_SpatialSharpener = UpscalerMode::None;   // temporal AA + a spatial upscaler: the AA's temporal upscaler magnifies,
                                                                // this one only sharpens (310 / 149)
        RenderTarget m_SpatialSharpen;                          // the sharpener's output (at the output resolution)
        RenderTarget m_EdgeMask[2];                             // 330: the geometric edge mask where the sharpening is undone (EdgeMask.cqsh)
        RenderTarget m_EdgePairs;                               // Liste 1 item 9: the mask's tests per internal sample (EdgePairs.cqsh)
        RenderTarget m_EdgeAny;                                 // 1 where one of m_EdgePairs' four values is not 0
        RenderTarget m_MotionTiles;                             // MotionTiles.cqsh: motion / a depth edge near each 4x4 internal pixels
        RenderTarget m_MotionTilesRaw;                          // its first step
        RenderTarget m_TAAUPlainRegions;                        // TAAUPlainRegions.cqsh, TAAUStillRegions.cqsh: the regions TAAU's whole resolve draws
        uint32_t m_MotionTilesFrame = 0;                        // m_FrameIndex + 1 of the frame it was made in
        int m_EdgeMaskIndex = 0;
        bool m_EdgeMaskValid = false;
        bool m_CASSharpen = false;                                 // sharpening with AMD CAS
        float m_CASStrength = 0.0f;
        float m_RenderScale = 1.0f, m_WantRenderScale = 1.0f;     // internal resolution / output resolution
        uint32_t m_OutputWidth = 0, m_OutputHeight = 0;           // the panel's real size
        bool m_SampleShading = false, m_WantSampleShading = false; // SGSSAA / RGSS: shading on every MSAA sample
        uint32_t m_CoverageSamples = 0, m_WantCoverageSamples = 0; // the EQAA / CSAA coverage sample (0 = off)
        uint32_t m_CoverageColorSamples = 0;
        bool m_CoverageNV = false;                                 // CSAA (NV) or EQAA (AMD)
        uint32_t m_CoverageFramebuffer = 0;
        std::vector<uint32_t> m_CoverageRenderbuffers;
        std::vector<uint32_t> m_CoverageFormats;
        uint32_t m_CoverageWidth = 0, m_CoverageHeight = 0;
        // The target pool (347 / 350 / 346): rebuilt scene targets, the EQAA / CSAA coverage buffers and effect targets are not
        // deleted at once; when the same size and format are asked for again they are reused without allocating new ones. See
        // EnsureTargets
        struct PooledTarget { RenderTarget Rt; uint32_t Format = 0; uint64_t Bytes = 0; uint32_t Clock = 0; };
        struct PooledScene { std::shared_ptr<Framebuffer> Scene, Resolved; uint32_t Clock = 0; };
        struct PooledCoverage { uint32_t Fbo = 0; std::vector<uint32_t> Rbs; std::vector<uint32_t> Formats; uint32_t W = 0, H = 0, Coverage = 0, Color = 0; bool NV = false; uint32_t Clock = 0; };
        std::vector<PooledTarget> m_TargetPool;
        std::vector<PooledScene> m_ScenePool;
        std::vector<PooledCoverage> m_CoveragePool;
        uint32_t m_PoolClock = 0;      // the EndScene counter (the age of a pooled target)
        bool m_PoolDisabled = false;   // the targets are really deleted in the destructor
        void TrimTargetPools(bool all);
        bool m_TXAA = false, m_WantTXAA = false;                   // MSAA + TAA (jitter together with MSAA)
        bool m_MultisampleTAA = false, m_WantMultisampleTAA = false;   // Temporal Stability: MSAA / CSAA / EQAA / RGSS / SGSSAA + the TAA resolve
        bool IsSceneDrawTarget(uint32_t framebuffer) const;        // the framebuffer the scene is drawn into this frame (EQAA / CSAA: the one with coverage samples)
        int m_TAAVariant = 0, m_WantTAAVariant = 0;                // 0 TAA, 1 TSAA, 2 TSSAA
        uint32_t m_SamplePositionsFor = 0;                         // the sample count of the u_SamplePos cache
        float m_SamplePositions[32] = {};
        uint32_t m_BloomResult = 0;
        bool m_AOValid = false;
        bool m_LitScene = true;
        bool m_PointUpscale = false;   // Pixel Perfect Camera: the low-resolution scene is magnified with nearest neighbour
        uint32_t m_Width = 0;
        uint32_t m_Height = 0;
        uint32_t m_Samples = 1;
        uint32_t m_WantSamples = 1;

        // Effect chain
        uint32_t m_Source = 0;          // the chain's current HDR source (the scene or an effect output)
        bool m_AOApplied = false;       // AO was applied in the scene effects (not applied again in the composite)
        bool m_AOView = false;          // 317: the Ambient Occlusion debug view
        bool m_DebugViewAA = false;     // 363: debug view with effects off keeps the anti-aliasing / upscaler (SetDebugViewAntiAliasing)
        RenderTarget m_HDR[2];          // RGBA16F intermediate targets (in turn)
        RenderTarget m_SSR, m_Fog, m_Clouds, m_DOFHalf, m_DOFBlur;
        RenderTarget m_History[2];      // the TAA history
        int m_HistoryIndex = 0;
        // The TAA inconsistency counter (R16F, in the same order as the history): for how many consecutive frames the
        // history has been outside the neighbourhood box. Jitter flicker holds one frame and not the next (the trust
        // stays); a moving shadow does not hold several frames in a row (the trust goes)
        RenderTarget m_TAAState[2];
        RenderTarget m_TAACoverage[2];      // 356: native TAA's accumulated geometry coverage (the tone mapper base in Composite)
        bool m_TAACoverageValid = false;
        uint64_t m_TAACoverageFrame = ~0ull;
        uint32_t m_TAAFramebuffer[2] = { 0, 0 };     // colour 0: history, colour 1: state
        // Temporal stability (single-frame methods): the previous output + state (flicker score, nearest distance), in
        // turn
        RenderTarget m_StabHistory[2];
        RenderTarget m_StabState[2];
        uint32_t m_StabFramebuffer[2] = { 0, 0 };
        uint32_t m_StabIndex = 0;
        bool m_StabValid = false;
        bool m_WantStability = false;   // the stability layer on the next frame (motion data is gathered)
        bool m_StabilityActive = false; // this frame
        glm::mat4 m_StabInvViewProj{ 1.0f };   // the stability layer: this frame's unjittered inverse view-projection
        RenderTarget m_TAADisplay;                    // the image shown in a frame with smoke / sparks / a flash (they are not written into the history)
        RenderTarget m_TAARegions[2];                 // one texel per 16x16 pixels, 1: a moving object is in reach (TAA runs its whole program there); as m_History
        RenderTarget m_TAACells;                      // one texel per 4x4 pixels: depth range and history marks, from which those are found while the camera moves (TAAMoveCells)
        bool m_TAARegionsChained = false;             // the last TAA frame was drawn by regions: stored offsets only in its marked ones
        int m_LightChangeFrames = 0;                  // for how many consecutive frames a light's power has been changing
        int m_FramesSinceLightChange = 1000;          // 382: frames since a light's power last changed (TAA u_LightingSince)
        RenderTarget m_TAADebug;                      // r.TAADebug: colour 2, the pixel's history path (only shown)
        RenderTarget m_Reactive;                      // the TAA reactive mask (R8): the pixels covered by particles
        uint32_t m_ReactiveFramebuffer = 0;           // colour: m_Reactive, depth: the scene depth (read-only)
        bool m_ReactiveUsed = false;                  // drawn into the mask this frame (cleared on the first draw)
        std::shared_ptr<Framebuffer> m_SceneDepthCopy; // OpenGL ES / WebGL 2: the scene depth for soft particles and water (GetCurrentSceneDepth)
        bool m_SceneDepthCopied = false;              // copied for this view
        // 397: separate translucency (BeginParticleTranslucency): the scene colour before the first and after the last particle draw, the
        // reactive mask before the particles (water / moving transparent meshes) and TAA's input without the particles' contribution
        RenderTarget m_TranslucencyBefore, m_TranslucencyAfter, m_ReactiveBeforeParticles, m_TAAOpaqueInput;
        RenderTarget m_ParticleTransmittance;         // 397: R16F, the particles' transmittance (1: nothing in front of the scene)
        RenderTarget m_TranslucencyHistory[2];        // 397: the particle layer shown (rgb its light, a the transmittance), by m_HistoryIndex
        bool m_TranslucencyHistoryValid = false;      // the previous TAA frame wrote it
        uint32_t m_TransmittanceFramebuffer = 0;      // colour: m_ParticleTransmittance, depth: the scene depth (read-only)
        bool m_WantSeparateTranslucency = false;      // the native TAA resolve, TAAU or FSR 2 runs (decided at the end of the previous frame)
        bool m_WantSeparateTranslucencyLDR = false;   // ... TAAU / FSR 2 (the split is made in LDR, RenderLDRSplit; no layer history)
        bool m_LDRSplitParticles = false;             // RenderLDRSplit took the particles out this frame
        bool m_LDRSplitLight = false;                 // ... and a short light change (the muzzle flash)
        bool m_LDRLayerHadLight = false;              // m_LDRLayer[m_LDRLayerIndex] holds a short light change
        RenderTarget m_LDRLayer[2];                   // 397: the resolved particle layer of TAAU / FSR 2 (RGBA16F, internal size)
        int m_LDRLayerIndex = 0;
        uint32_t m_LDRLayerFrame = 0xFFFFFFF0u;       // the frame m_LDRLayer[m_LDRLayerIndex] was written in
        bool m_TranslucencyArmed = false;             // between BeginParticleTranslucency and EndParticleTranslucency
        bool m_TranslucencyCaptured = false;          // the scene colour before the particles was copied this frame
        bool m_TranslucencyDone = false;              // ... and after them (TAA uses the pair)
        bool m_LightChangesSplit = false;             // AreLightChangesSplit
        bool m_ReactiveBeforeUsed = false;            // the mask had coverage before the particles (water / transparent meshes)
        RenderTarget m_Velocity;                      // object motion vectors (RGBA16F: xy uv velocity, z 1 exact / 0.5 approximate)
        uint32_t m_VelocityFramebuffer = 0;           // colour: m_Velocity, depth: the scene depth (read-only)
        bool m_HistoryValid = false;
        uint32_t m_ContentChanges = 0;   // ContentChanges::Count() at the last drawing
        uint32_t m_LostFrames = 0;   // LostFrames::Count() at the last drawing
        // 386: the view was only resized (e.g. Maximize On Play): native TAA's history is not dropped, on the first frame it is read from
        // the texture at its old size (by UV); no warm-up draw is needed
        bool m_TAACarryPending = false;
        bool m_TAAUCarryPending = false;   // 386: the TAAU (TAA + NIS ...) history is scaled and carried over to the new output size
        // 386: in which frame native TAA / TAAU last ran (the history is carried only for a method that ran in the previous frame: so an
        // old, stale history does not count as valid while the AA mode changes)
        uint32_t m_TAARanFrame = 0xFFFFFFF0u, m_TAAURanFrame = 0xFFFFFFF0u;   // the same type as m_FrameIndex
        uint32_t m_FrameIndex = 0;
        glm::vec2 m_JitterNDC{ 0.0f };
        bool m_JitterActive = false;    // the scene was drawn jittered this frame
        glm::vec2 m_AONearFar{ 0.1f, 1000.0f };   // the near / far plane of the projection AO was computed with (326: depth-aware upsampling)
        float m_FSRNisMotion = 0.0f;    // 0 still .. 1 moving: FSR AA + NIS sharpens more while the camera moves (Liste 3 item 8)
        bool m_CameraStill = false;     // the camera is still this frame (for the TAA + FXAA pass)
        bool m_WantTAA = false;         // apply the jitter on the next frame
        bool m_WantNormals = false;     // the SSR normal attachment on the scene target
        bool m_HasNormals = false;
        bool m_WantAlbedo = false;      // SSGI albedo attachment (together with the normal attachment)
        bool m_HasAlbedo = false;
        bool m_HasShadowMask = false;
        bool m_WantIndirect = false;    // 290: AO on: the indirect lighting attachment (4)
        bool m_HasIndirect = false;
        // Post.HDR off (Unity's HDR switch, Unreal's Mobile HDR): the scene target holds the display's colours, no pass but a copy follows
        bool m_WantDirect = false, m_Direct = false;
        bool m_KeepSceneDepth = true, m_NeedHDR = false;
        float m_DisplayExposure = 1.0f;
        int m_DisplayTonemapper = 0;
        // Phones (GLProfile::Info::TileResolve): the scene is drawn multisampled into the one-sample texture of m_SceneFramebuffer
        uint32_t m_TileFramebuffer = 0, m_TileDepth = 0, m_TileSamples = 1;
        bool m_TileFailed = false;
        bool m_IndirectClearPending = false;
        RenderTarget m_GI, m_GITemp, m_GIHistory[2];
        static inline bool s_RayDepthTiles = true;
        static inline bool s_TAAUPlain = true;
        static inline bool s_TAAURawFrames = true;
        static inline bool s_TAAUSunShadow = true;
        static constexpr int kDepthTileSize = 16;
        RenderTarget m_UsualDepth;      // for a full-screen effect of the user's that hands u_Depth to a function (SceneDepth::WrapReads)
        RenderTarget m_RegionRects, m_RegionWhole;   // the rectangles of the regions with something drawn in them; does that cover half of the picture? (GeometryRegions.cqsh)
        bool m_GeometryRegionsReady = false;
        // The GPU's answer to that question, some frames old, without ever waiting for it. As long as it is yes, the passes are the one triangle they would be
        // anyway, without the work for the rectangles; every 16th frame asks again. An old answer costs time, never a different picture
        uint32_t m_FilledQuery = 0;
        bool m_FilledAsked = false, m_PictureFilled = false;
        uint32_t m_FilledFrames = 0;
        RenderTarget m_DepthTiles[2];   // the nearest depth of every 4 x 4 and 16 x 16 block (DepthTiles.cqsh, the first look of the SSGI and SSR rays)
        bool m_DepthTilesUsable = true;
        uint32_t m_DepthTilesOf = 0;    // the depth they were made from in this drawing (SSAO and the rays share them), 0: none yet
        uint32_t RunDepthTiles(uint32_t depth);
        // A pass that does nothing where nothing was drawn: the target is cleared to what it writes there (background, all colour attachments bound) and it is
        // drawn over the other regions only (GeometryRegionVertex.glsl; the shader is bound, unit 14 holds the map). The whole image without the map
        void DrawWhereGeometry(Shader& shader, const RenderTarget& target, float background, int attachments = 1);
        void DrawRegions(Shader& shader, const RenderTarget& target, bool geometry);   // the regions with something drawn, or the others
        bool HasGeometryRegions() const;
        int m_GIHistoryIndex = 0;
        bool m_GIHistoryValid = false;
        int m_SyncAfterRebuild = 0;     // the scene targets were just set up: in the next 3 frames the GPU is waited for after the scene drawing (EndScene)
        int m_OpaqueSyncFrames = 0;     // Liste 1 item 8: targets changed (new or from the pool): a barrier between the opaque draws in the next frame
        RenderTarget m_SSRHit;          // the SSR hit distance (the second attachment of the m_SSR framebuffer)
        // Pre-HN items 9 / 11: with native TAA the reflection is added AFTER the TAA resolve (SSRComposite.cqsh), not in the scene combine: TAA could not follow a reflection that moves
        // differently from its surface (the ArchViz TV screen: dots while walking)
        bool m_DeferSSR = false;
        uint32_t m_DeferredSSRTexture = 0;
        float m_DeferredSSRIntensity = 1.0f;
        glm::mat4 m_DeferredSSRInvViewProj = glm::mat4(1.0f);
        glm::vec3 m_DeferredSSRCameraPos = glm::vec3(0.0f);
        RenderTarget m_SSRComposite;
        void ApplyDeferredSSR(const RenderCamera& camera);
        RenderTarget m_SSRHistory[2];   // SSR temporal accumulation (m_SSR is this frame's trace)
        int m_SSRHistoryIndex = 0;
        bool m_SSRHistoryValid = false;
        glm::mat4 m_PrevViewProj{ 1.0f };
        bool m_HasPrevViewProj = false;
        float m_LastTime = -1.0f;
        glm::vec2 m_CloudWind{ 0.0f };
        RenderTarget m_CloudHistory[2];         // the temporal accumulation of the clouds (quarter resolution)
        int m_CloudHistoryIndex = 0;
        bool m_CloudHistoryValid = false;
        glm::mat4 m_PrevCloudViewProj{ 1.0f };  // the matrix the clouds were computed with in the previous frame
        // 360: the cloud dome (direction space, 1024 / 2048 / 4096 x 1/4 by the output height): 1/16 of it is updated every frame; it restarts
        // on a setting / large sun / height change
        RenderTarget m_CloudDome;
        RenderTarget m_CloudDomeUpdate;      // this frame's value per block (1/4 x 1/4 of the dome)
        bool m_CloudDomeValid = false;
        uint32_t m_CloudDomeFrame = 0;
        uint32_t m_CloudDomeHiddenFresh = 0; // the invisible texels with weight 1 for this many more frames (one round after a restart)
        uint64_t m_CloudDomeKey = 0;
        glm::vec3 m_CloudDomeSun{ 0.0f };
        float m_CloudDomeHeight = 0.0f;
        float m_DeltaTime = 0.0f;
        double m_LastRunSeconds = -1.0;   // when this stack last ran (s, monotonic clock): the stale history test
        uint64_t m_LastRunFrame = UINT64_MAX;   // the application frame this stack last ran in (TimeManager::GetFrameCount)
        uint32_t m_LumTexture = 0, m_LumFramebuffer = 0;
        RenderTarget m_Adapt[2];
        int m_AdaptIndex = 0;
        bool m_AdaptValid = false;
        bool m_UseAutoExposure = false;
        bool m_HoldTemporalHistory = false;
        // TakeTemporalWarmup: a temporal method started without history this frame / the reason is a
        // camera cut
        bool m_TemporalRestarted = false;
        bool m_SizeOnlyRebuild = false;   // the scene targets were rebuilt this frame only because the size changed (TakeTemporalWarmup reads it)
        bool m_CameraCutFrame = false;
        void NoteTemporalStart(bool historyValid)
        {
            if (!historyValid)
            {
                m_TemporalRestarted = true;
                m_LastTemporalStartFrame = m_FrameIndex;
            }
        }
        uint64_t m_LastTemporalStartFrame = 0;   // the frame the temporal method last started without history (386: the spread warm-up only in a settled history)
        // 345: the scene's draw configuration (internal resolution, jitter, sample counts, attachments) is decided in the previous frame's
        // Render and applied in BeginScene. When the view was not drawn for a while (the Game tab was behind in Play) or a setting
        // changed, the first frame is drawn with the old configuration; if the request changed in Render the frame is stale, and the view
        // (TakeTemporalWarmup) redraws it at once
        struct SceneConfig
        {
            float RenderScale = 1.0f;
            uint32_t Samples = 1, CoverageSamples = 0;
            int TAAVariant = 0;
            bool Jitter = false, SampleShading = false, TXAA = false, MultisampleTAA = false, Stability = false, Normals = false, Albedo = false, Geometry = false,
                 Indirect = false, Direct = false;
            bool operator==(const SceneConfig& o) const
            {
                return RenderScale == o.RenderScale && Samples == o.Samples && CoverageSamples == o.CoverageSamples && TAAVariant == o.TAAVariant &&
                       Jitter == o.Jitter && SampleShading == o.SampleShading && TXAA == o.TXAA && MultisampleTAA == o.MultisampleTAA &&
                       Stability == o.Stability && Normals == o.Normals && Albedo == o.Albedo && Geometry == o.Geometry && Indirect == o.Indirect && Direct == o.Direct;
            }
        };
        SceneConfig WantedSceneConfig() const;
        SceneConfig m_BeganConfig;
        bool m_BeganConfigValid = false;
        bool m_ConfigStale = false;
        bool m_TAAResolved = false;
    };

    class CQ_API PostProcess
    {
    public:
        static void Init();
        static void Shutdown();

        // The default stack (for the runtime game window and old code)
        static PostProcessStack& Default();

        // ---- The old static API (routed to the Default() stack)
        static void BeginScene(uint32_t width, uint32_t height);
        static void EndScene();
        static void ApplyFXAA();
        static void ApplySMAA();
        static void ApplyHaloFlare(const glm::vec2& lightScreenPos, const glm::vec3& lightColor,
                                   bool lightVisible, bool haloEnabled, std::shared_ptr<class Texture2D> haloTexture,
                                   float haloStrength, bool flareEnabled, float flareStrength,
                                   const std::vector<struct Scene::FlareElement>& flareElements);
        static std::shared_ptr<Framebuffer> GetSceneFramebuffer() { return Default().GetSceneFramebuffer(); }
        static uint32_t GetFinalTextureID() { return Default().GetSceneColorTexture(); }

        // Shared resources
        static void DrawFullscreenQuad();
        // The vertices for a program drawn by regions (Include/TAARegionVertex.glsl): two rectangles per eight texels of a row of the map
        static uint32_t RegionVertices(uint32_t mapWidth, uint32_t mapHeight) { return 12 * ((mapWidth + 7) / 8) * mapHeight; }
        static void DrawWithoutBuffers(uint32_t vertices);   // the vertex shader makes the triangles from gl_VertexID
        static std::shared_ptr<Shader> GetShader(const char* name);
        // The last compile error of the Full Screen Pass shader (the Inspector shows it)
        static std::string GetFullScreenPassError(const std::string& path);
    };
}
