#include "PostProcess.h"
#include "BoxMerge.h"
#include "Scene/FogVolume.h"
#include "Core/Console/ConsoleVariables.h"
#include "Core/Profiling/FrameProfiler.h"
#include "Renderer/FasterOf.h"
#include "Core/Logging/Log.h"
#include "Renderer/Renderer.h"
#include "Renderer/RayTracing/RayTracedEffects.h"
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>
#include <cstring>

#include <algorithm>
#include <initializer_list>
#include <limits>
#include <cmath>

// The Unreal render package: screen-space reflections, volumetric fog (shadowed sun shafts), volumetric
// clouds, Temporal AA, depth of field (bokeh), camera motion blur and auto exposure. They all run in HDR,
// before tone mapping; those that are off allocate no targets at all and cost nothing.
namespace Conqueror
{
    namespace
    {
        bool Valid(const std::shared_ptr<Shader>& s) { return s && s->IsValid(); }

        void BindTexture(uint32_t unit, uint32_t texture)
        {
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(GL_TEXTURE_2D, texture);
        }

        // The units a pass's samplers point at but the pass does not bind are cleared: they still hold an earlier pass's texture, which can
        // be the target this pass draws into (a feedback loop; PostProcess.cpp ClearTextureUnits)
        void ClearTextureUnits(std::initializer_list<uint32_t> units)
        {
            for (uint32_t unit : units)
                BindTexture(unit, 0);
        }

        // Orders boxes (min, max pairs) into groups of neighbours and gives the groups' bounds: [2i] the min and the group's first box in w, [2i+1]
        // the max and its last box + 1. A pixel that hits none of the boxes tests the groups only: about 2 x sqrt(n) tests instead of n. The groups
        // form by joining the two whose union adds the least volume, down to sqrt(n) groups; inside a group the boxes keep their order
        void GroupBoxes(std::vector<glm::vec4>& boxes, std::vector<glm::vec4>& groups)
        {
            groups.clear();
            const size_t count = boxes.size() / 2;
            if (count == 0)
                return;
            static BoxMerge s_Open;
            static std::vector<std::vector<size_t>> s_Members;
            s_Open.Clear();
            s_Members.assign(count, {});
            for (size_t i = 0; i < count; ++i)
            {
                s_Open.Add(glm::vec3(boxes[2 * i]), glm::vec3(boxes[2 * i + 1]));
                s_Members[i].push_back(i);
            }
            const size_t target = (size_t)std::ceil(std::sqrt((float)count));   // 32 boxes: 6 (TAAFragment.glsl u_ShadowGroups)
            while (s_Open.Count() > target)
            {
                const auto [a, b] = s_Open.Cheapest();
                s_Open.Join(a, b, true);
                s_Members[a].insert(s_Members[a].end(), s_Members[b].begin(), s_Members[b].end());
                s_Members.erase(s_Members.begin() + (std::ptrdiff_t)b);
            }
            std::vector<glm::vec4> ordered;
            ordered.reserve(boxes.size());
            for (size_t g = 0; g < s_Open.Count(); ++g)
            {
                std::sort(s_Members[g].begin(), s_Members[g].end());
                groups.push_back(glm::vec4(s_Open.Lo(g), (float)(ordered.size() / 2)));
                for (size_t i : s_Members[g])
                {
                    ordered.push_back(boxes[2 * i]);
                    ordered.push_back(boxes[2 * i + 1]);
                }
                groups.push_back(glm::vec4(s_Open.Hi(g), (float)(ordered.size() / 2)));
            }
            boxes.swap(ordered);
        }

        // Cloud noise: a 64³ tileable volume, a 2D atlas with 8x8 tiles (1 texel of wrapped border per tile). 2D instead of a
        // 3D texture: the same path on the GL translation layers (Vulkan / D3D11 / D3D12), GLES and Metal. Generated on the
        // GPU at first use.
        uint32_t s_CloudNoise = 0;
        uint32_t s_CloudShape = 0;          // its first channel for two neighbouring layers in one texel (the march reads that one most)
        bool s_CloudDomeEnabled = true;     // r.CloudDome

        uint32_t CloudNoiseTexture()
        {
            if (s_CloudNoise)
                return s_CloudNoise;
            auto shader = PostProcess::GetShader("CloudNoise");
            if (!Valid(shader))
                return 0;
            const int size = 64, atlas = 8 * (size + 2);
            for (auto [texture, format] : { std::pair{ &s_CloudNoise, GL_RGBA8 }, std::pair{ &s_CloudShape, GL_RG8 } })
            {
                glGenTextures(1, texture);
                glBindTexture(GL_TEXTURE_2D, *texture);
                glTexStorage2D(GL_TEXTURE_2D, 1, format, atlas, atlas);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            }

            GLint prevFBO = 0, prevViewport[4];
            glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prevFBO);
            glGetIntegerv(GL_VIEWPORT, prevViewport);
            uint32_t fbo = 0;
            glGenFramebuffers(1, &fbo);
            glBindFramebuffer(GL_FRAMEBUFFER, fbo);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_CloudNoise, 0);
            glViewport(0, 0, atlas, atlas);
            shader->Bind();
            shader->SetInt("u_Noise", 0);
            shader->SetInt("u_Pairs", 0);
            BindTexture(0, 0);
            PostProcess::DrawFullscreenQuad();
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, s_CloudShape, 0);
            shader->SetInt("u_Pairs", 1);
            BindTexture(0, s_CloudNoise);
            PostProcess::DrawFullscreenQuad();
            BindTexture(0, 0);
            glDeleteFramebuffers(1, &fbo);
            glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prevFBO);
            glViewport(prevViewport[0], prevViewport[1], prevViewport[2], prevViewport[3]);
            CQ_CORE_INFO("[PostProcess] Cloud noise volume generated ({0}^3)", size);
            return s_CloudNoise;
        }
    }

    void PostProcessStack::SetCloudDome(bool on) { s_CloudDomeEnabled = on; }
    bool PostProcessStack::GetCloudDome() { return s_CloudDomeEnabled; }

    // Before the dome's texture returns to the pool, its edge wrapping back to the default (so another target taking it from
    // the pool does not meet a wrapping texture)
    void PostProcessStack::ReleaseCloudDome(RenderTarget& rt)
    {
        if (rt.Texture)
        {
            glBindTexture(GL_TEXTURE_2D, rt.Texture);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        DestroyTarget(rt);
    }

    void PostProcessStack::EnsureTarget(RenderTarget& rt, uint32_t width, uint32_t height, uint32_t internalFormat)
    {
        width = std::max(width, 1u);
        height = std::max(height, 1u);
        if (rt.Texture && rt.Width == width && rt.Height == height)
            return;
        CreateTarget(rt, width, height, internalFormat);
    }

    void PostProcessStack::ReleaseEffectTargets()
    {
        ReleaseCloudDome(m_CloudDome);
        m_CloudDomeValid = false;
        for (auto* rt : { &m_HDR[0], &m_HDR[1], &m_SSR, &m_Fog, &m_Clouds, &m_DOFHalf, &m_DOFBlur, &m_History[0], &m_History[1], &m_Adapt[0], &m_Adapt[1],
                          &m_GI, &m_GITemp, &m_DepthTiles[0], &m_DepthTiles[1], &m_RegionRects, &m_RegionWhole, &m_GIHistory[0], &m_GIHistory[1], &m_SSRHit, &m_SSRHistory[0], &m_SSRHistory[1], &m_CloudHistory[0], &m_CloudHistory[1], &m_CloudDomeUpdate, &m_TAAState[0], &m_TAAState[1],
                          &m_TAACoverage[0], &m_TAACoverage[1],
                          &m_Velocity, &m_TAADebug, &m_TAADisplay, &m_TAARegions[0], &m_TAARegions[1], &m_TAACells, &m_Reactive, &m_StabHistory[0], &m_StabHistory[1], &m_StabState[0], &m_StabState[1], &m_FSR2Reactive, &m_FSR2Composition, &m_FSR2PrevShadow, &m_EdgeMask[0], &m_EdgeMask[1], &m_EdgePairs, &m_EdgeAny, &m_MotionTiles, &m_MotionTilesRaw, &m_TAAUPlainRegions, &m_FogDelta, &m_BackgroundBefore, &m_BackgroundShare,
                          &m_TranslucencyBefore, &m_TranslucencyAfter, &m_ReactiveBeforeParticles, &m_TAAOpaqueInput, &m_ParticleTransmittance,
                          &m_TranslucencyHistory[0], &m_TranslucencyHistory[1], &m_LDRLayer[0], &m_LDRLayer[1] })
            DestroyTarget(*rt);
        if (m_FilledQuery)
            glDeleteQueries(1, &m_FilledQuery);
        m_FilledQuery = 0;
        m_FilledAsked = m_PictureFilled = false;
        m_StabValid = false;
        if (m_VelocityFramebuffer)
            glDeleteFramebuffers(1, &m_VelocityFramebuffer);
        m_VelocityFramebuffer = 0;
        if (m_ReactiveFramebuffer)
            glDeleteFramebuffers(1, &m_ReactiveFramebuffer);
        m_ReactiveFramebuffer = 0;
        if (m_TransmittanceFramebuffer)
            glDeleteFramebuffers(1, &m_TransmittanceFramebuffer);
        m_TransmittanceFramebuffer = 0;
        m_TranslucencyHistoryValid = false;
        for (int i = 0; i < 2; ++i)
        {
            if (m_TAAFramebuffer[i])
                glDeleteFramebuffers(1, &m_TAAFramebuffer[i]);
            m_TAAFramebuffer[i] = 0;
            if (m_StabFramebuffer[i])
                glDeleteFramebuffers(1, &m_StabFramebuffer[i]);
            m_StabFramebuffer[i] = 0;
        }
        if (m_LumFramebuffer) glDeleteFramebuffers(1, &m_LumFramebuffer);
        if (m_LumTexture) glDeleteTextures(1, &m_LumTexture);
        m_LumFramebuffer = m_LumTexture = 0;
    }

    PostProcessStack::RenderTarget& PostProcessStack::NextHDRTarget()
    {
        RenderTarget& rt = (m_HDR[0].Texture && m_Source == m_HDR[0].Texture) ? m_HDR[1] : m_HDR[0];
        EnsureTarget(rt, m_Width, m_Height, GL_RGBA16F);
        return rt;
    }

    glm::mat4 PostProcessStack::JitteredProjection(const RenderCamera& camera) const
    {
        glm::mat4 p = camera.Projection;
        if (m_JitterActive)
            for (int c = 0; c < 4; ++c)
            {
                p[c][0] += m_JitterNDC.x * p[c][3];
                p[c][1] += m_JitterNDC.y * p[c][3];
            }
        return p;
    }

    // ------------------------------------------------------------------ SSR + clouds + volumetric fog -> HDR

    // The nearest depth of every kDepthTileSize x kDepthTileSize block of the scene depth (DepthTiles.cqsh), once per drawing. 0: not available
    uint32_t PostProcessStack::RunDepthTiles(uint32_t depth)
    {
        auto shader = PostProcess::GetShader("DepthTiles");
        if (!s_RayDepthTiles || !depth || !Valid(shader))
            return 0;
        if (m_DepthTilesOf == depth)
            return m_DepthTiles[1].Texture;
        CQ_PROFILE_GPU("Depth Tiles");
        const uint32_t w = (m_Width + 3) / 4, h = (m_Height + 3) / 4;
        if (m_DepthTiles[0].Width != w || m_DepthTiles[0].Height != h || !m_DepthTiles[0].Texture)
        {
            m_DepthTilesUsable = true;
            for (int step = 0; step < 2; ++step)
            {
                EnsureTarget(m_DepthTiles[step], step ? (w + 3) / 4 : w, step ? (h + 3) / 4 : h, GL_R32F);
                // Without filtering: a phone may not be able to filter 32-bit floats (the texture would read as 0), nor to draw into them
                BindTexture(0, m_DepthTiles[step].Texture);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
                glBindFramebuffer(GL_FRAMEBUFFER, m_DepthTiles[step].Framebuffer);
                m_DepthTilesUsable = m_DepthTilesUsable && glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            }
        }
        if (!m_DepthTilesUsable)
            return 0;
        shader->Bind();
        shader->SetInt("u_Source", 0);
        for (int step = 0; step < 2; ++step)
        {
            glBindFramebuffer(GL_FRAMEBUFFER, m_DepthTiles[step].Framebuffer);
            glViewport(0, 0, (GLsizei)m_DepthTiles[step].Width, (GLsizei)m_DepthTiles[step].Height);
            shader->SetInt("u_Border", step == 0 ? 1 : 0);
            BindTexture(0, step == 0 ? depth : m_DepthTiles[0].Texture);
            PostProcess::DrawFullscreenQuad();
            Renderer::GetStats().PostProcessPasses++;
        }
        // The rectangles of the passes that are drawn only where something is (GeometryRegions.cqsh)
        auto rectangles = PostProcess::GetShader("GeometryRegions");
        if (m_FilledAsked)
        {
            GLuint ready = 0, filled = 0;
            glGetQueryObjectuiv(m_FilledQuery, GL_QUERY_RESULT_AVAILABLE, &ready);
            if (ready)
            {
                glGetQueryObjectuiv(m_FilledQuery, GL_QUERY_RESULT, &filled);
                m_PictureFilled = filled != 0;
                m_FilledAsked = false;
            }
        }
        const bool usable = ConsoleSystem::Overrides().GeometryRegions != 0 && Valid(rectangles);
        m_GeometryRegionsReady = usable && !m_PictureFilled;
        if (usable && (!m_PictureFilled || ++m_FilledFrames % 16 == 0))
        {
            CQ_PROFILE_GPU("Geometry Regions");
            EnsureTarget(m_RegionRects, (m_DepthTiles[1].Width + 7) / 8, 2 * m_DepthTiles[1].Height, GL_RGBA8);
            EnsureTarget(m_RegionWhole, 1, 1, GL_RGBA8);
            rectangles->Bind();
            rectangles->SetInt("u_RegionDepth", 0);
            rectangles->SetInt("u_LoopOne", 1);
            for (int step = 0; step < 2; ++step)
            {
                const RenderTarget& target = step == 0 ? m_RegionRects : m_RegionWhole;
                glBindFramebuffer(GL_FRAMEBUFFER, target.Framebuffer);
                glViewport(0, 0, (GLsizei)target.Width, (GLsizei)target.Height);
                rectangles->SetInt("u_Step", step);
                BindTexture(0, step == 0 ? m_DepthTiles[1].Texture : m_RegionRects.Texture);
                // The one pixel of step 1 is drawn only if the answer is yes: a query can tell
                const bool ask = step == 1 && !m_FilledAsked;
                if (step == 1)
                {
                    const float no[4] = {};
                    glClearBufferfv(GL_COLOR, 0, no);
                }
                if (ask)
                {
                    if (!m_FilledQuery)
                        glGenQueries(1, &m_FilledQuery);
                    glBeginQuery(GL_ANY_SAMPLES_PASSED, m_FilledQuery);
                }
                PostProcess::DrawFullscreenQuad();
                if (ask)
                {
                    glEndQuery(GL_ANY_SAMPLES_PASSED);
                    m_FilledAsked = true;
                }
                Renderer::GetStats().PostProcessPasses++;
            }
        }
        m_DepthTilesOf = depth;
        return m_DepthTiles[1].Texture;
    }

    bool PostProcessStack::HasGeometryRegions() const
    {
        return m_DepthTilesOf != 0 && m_DepthTilesOf == GetSceneDepthTexture() && m_GeometryRegionsReady;
    }

    void PostProcessStack::DrawRegions(Shader& shader, const RenderTarget& target, bool geometry)
    {
        const bool regions = HasGeometryRegions();
        shader.SetInt("u_Regions", regions ? 1 : 0);
        shader.SetInt("u_RegionRects", 14);
        shader.SetInt("u_RegionWhole", 13);
        shader.SetFloat2("u_PixelUV", glm::vec2(1.0f / (float)target.Width, 1.0f / (float)target.Height));
        BindTexture(14, regions ? m_RegionRects.Texture : 0);
        BindTexture(13, regions ? m_RegionWhole.Texture : 0);
        if (regions)
        {
            shader.SetInt("u_RegionValue", geometry ? 1 : 0);
            shader.SetFloat2("u_RegionTexel", glm::vec2(1.0f / (float)m_Width, 1.0f / (float)m_Height));
        }
        PostProcess::DrawWithoutBuffers(regions ? PostProcess::RegionVertices(m_DepthTiles[1].Width, m_DepthTiles[1].Height) : 3);
    }

    void PostProcessStack::DrawWhereGeometry(Shader& shader, const RenderTarget& target, float background, int attachments)
    {
        if (HasGeometryRegions())
        {
            const float value[4] = { background, background, background, background };
            for (int i = 0; i < attachments; ++i)
                glClearBufferfv(GL_COLOR, i, value);
        }
        DrawRegions(shader, target, true);
    }

    void PostProcessStack::RunSceneEffects(const PostProcessSettings& settings, const RenderCamera& camera, float time)
    {
        const bool ssr = settings.ScreenSpaceReflections && !camera.Orthographic && GetSceneNormalTexture() != 0;
        // With Ray Traced GI on, the screen-traced GI is not used (a single GI method in Unreal: so the first
        // bounce is not counted twice)
        const bool gi = settings.ScreenSpaceGI && !settings.RayTracedGI && !camera.Orthographic && GetSceneNormalTexture() != 0 && GetSceneAlbedoTexture() != 0;
        const bool clouds = settings.VolumetricClouds && !camera.Orthographic;
        const bool fog = settings.VolumetricFog && !camera.Orthographic;
        if (!clouds)
            m_CloudHistoryValid = false;
        if (!ssr)
            m_SSRHistoryValid = false;
        // AO is applied here too (before TAA): it returned early only while AO was on, and AO was layered in Composite AFTER TAA.
        // The AO computed every frame from the jittered depth went onto the image without smoothing, and thin detail (leaves, the
        // gaps between cubes) flickered with the jitter cycle (16 frames)
        const bool aoOnly = settings.AmbientOcclusion && m_AOValid;
        if (!ssr && !gi && !clouds && !fog && !aoOnly)
            return;
        auto combine = PostProcess::GetShader("SceneFX");
        if (!Valid(combine))
            return;
        CQ_PROFILE_SAMPLE("Render.PostProcess.SceneFX", Rendering);

        const glm::mat4 projection = JitteredProjection(camera);
        const glm::mat4 invViewProj = glm::inverse(projection * camera.View);
        const uint32_t depth = GetSceneDepthTexture();
        const uint32_t halfW = std::max(m_Width / 2, 1u), halfH = std::max(m_Height / 2, 1u);

        bool ssrDone = false, cloudsDone = false, cloudsDome = false, fogDone = false, giDone = false;
        uint32_t cloudsTexture = 0, ssrTexture = 0;
        // The ray noise (SSGI, SSR) changes every frame (TAA and their own accumulation average it). In a non-TAA mode (FXAA,
        // SMAA, MSAA ...) this change was not averaged: even while the camera was still the gaps between the cubes and the
        // corners (where indirect light matters most) blinked frame by frame. In a mode without jitter the pattern is fixed
        // while the camera is still: the image is the same frame to frame
        const bool cameraStill = IsCameraStill(camera.Projection * camera.View);
        const bool fixedNoise = !m_JitterActive && cameraStill;
        // The first look of both ray marches (drawn into its own target: before the passes set theirs)
        const uint32_t depthTiles = gi || (ssr && !settings.RayTracedReflections) ? RunDepthTiles(depth) : 0;
        if (gi)
        {
            auto shader = PostProcess::GetShader("SSGI");
            if (Valid(shader))
            {
                CQ_PROFILE_SAMPLE("Render.PostProcess.SSGI", Rendering); CQ_PROFILE_GPU("SSGI");
                EnsureTarget(m_GI, halfW, halfH, GL_RGBA16F);
                EnsureTarget(m_GITemp, halfW, halfH, GL_RGBA16F);
                EnsureTarget(m_GIHistory[0], halfW, halfH, GL_RGBA16F);
                EnsureTarget(m_GIHistory[1], halfW, halfH, GL_RGBA16F);
                const glm::vec2 texel(1.0f / (float)halfW, 1.0f / (float)halfH);
                shader->Bind();
                shader->SetInt("u_Scene", 0);
                shader->SetInt("u_DepthTiles", 6);
                shader->SetInt("u_TileSize", depthTiles ? kDepthTileSize : 0);
                BindTexture(6, depthTiles);
                shader->SetInt("u_Depth", 1);
                shader->SetInt("u_GNormal", 2);
                shader->SetInt("u_Source", 3);
                shader->SetInt("u_History", 4);
                shader->SetInt("u_HitDistance", 5);
                shader->SetFloat3("u_CameraPos", camera.Position);
                shader->SetMat4("u_Projection", projection);
                shader->SetMat4("u_InvProjection", glm::inverse(projection));
                shader->SetMat4("u_View", camera.View);
                shader->SetMat4("u_InvViewProj", invViewProj);
                shader->SetMat4("u_PrevViewProj", m_HasPrevViewProj ? m_PrevViewProj : camera.Projection * camera.View);
                shader->SetFloat("u_Radius", std::max(settings.SSGIRadius, 0.1f));
                shader->SetInt("u_Rays", std::clamp(settings.SSGIRays, 1, 16));
                shader->SetFloat("u_Frame", fixedNoise ? 0.0f : (float)(m_FrameIndex % 64u));
                shader->SetFloat("u_Feedback", 0.88f);
                shader->SetFloat2("u_Texel", texel);
                glViewport(0, 0, halfW, halfH);
                BindTexture(0, m_Source);
                BindTexture(1, depth);
                BindTexture(2, GetSceneNormalTexture());
                // 1) Trace
                glBindFramebuffer(GL_FRAMEBUFFER, m_GITemp.Framebuffer);
                shader->SetInt("u_Mode", 0);
                {
                    CQ_PROFILE_GPU("SSGI rays");
                    DrawWhereGeometry(*shader, m_GITemp, 0.0f);
                }
                // 2) Temporal accumulation (with the previous frames)
                const int next = 1 - m_GIHistoryIndex;
                glBindFramebuffer(GL_FRAMEBUFFER, m_GIHistory[next].Framebuffer);
                shader->SetInt("u_Mode", 1);
                shader->SetInt("u_HistoryValid", (m_GIHistoryValid && m_HasPrevViewProj) ? 1 : 0);
                BindTexture(3, m_GITemp.Texture);
                BindTexture(4, m_GIHistory[m_GIHistoryIndex].Texture);
                {
                    CQ_PROFILE_GPU("SSGI accumulation");
                    DrawWhereGeometry(*shader, m_GIHistory[next], 0.0f);
                }
                // In a debug view (wireframe) this frame's accumulation is only shown, the history stays at the last lit frame
                // (275)
                if (!m_HoldTemporalHistory)
                {
                    m_GIHistoryIndex = next;
                    m_GIHistoryValid = true;
                }
                // 3) Spatial filter (Liste 4 item 2: in groups of pixels that share their reads where compute shaders run)
                CQ_PROFILE_GPU("SSGI filter");
                static FasterOf s_FilterWay("SSGI filter", "compute groups", "pixel shader");   // the same picture; which one is faster depends on the graphics card
                auto filter = PostProcess::GetShader("SSGIFilter");
                const int wanted = ConsoleSystem::Overrides().SSGIFilterGroups;
                const bool timed = wanted < 0 && Valid(filter);
                if (timed ? s_FilterWay.Begin((uint64_t)halfW * halfH) : wanted != 0 && Valid(filter))
                {
                    // The accumulation target must not stay bound while it is read (Direct3D would unbind the texture)
                    glBindFramebuffer(GL_FRAMEBUFFER, m_GITemp.Framebuffer);
                    filter->Bind();
                    filter->SetInt("u_Output", 0);
                    filter->SetInt("u_Depth", 1);
                    filter->SetInt("u_GNormal", 2);
                    filter->SetInt("u_Source", 3);
                    filter->SetMat4("u_InvProjection", glm::inverse(projection));
                    filter->SetFloat2("u_Texel", texel);
                    const bool regions = HasGeometryRegions();
                    filter->SetInt("u_Regions", regions ? 1 : 0);
                    filter->SetInt("u_RegionDepth", 4);
                    BindTexture(4, regions ? m_DepthTiles[1].Texture : 0);
                    BindTexture(3, m_GIHistory[next].Texture);
                    glBindImageTexture(0, m_GI.Texture, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
                    glDispatchCompute((halfW + 15) / 16, (halfH + 15) / 16, 1);
                    glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_FRAMEBUFFER_BARRIER_BIT);
                    glBindImageTexture(0, 0, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA16F);
                }
                else
                {
                    glBindFramebuffer(GL_FRAMEBUFFER, m_GI.Framebuffer);
                    shader->SetInt("u_Mode", 2);
                    BindTexture(3, m_GIHistory[next].Texture);
                    DrawWhereGeometry(*shader, m_GI, 0.0f);
                }
                if (timed)
                    s_FilterWay.End();
                Renderer::GetStats().PostProcessPasses += 3;
                giDone = true;
            }
        }
        if (ssr)
        {
            auto shader = PostProcess::GetShader("SSR");
            if (Valid(shader))
            {
                CQ_PROFILE_SAMPLE("Render.PostProcess.SSR", Rendering); CQ_PROFILE_GPU("SSR");
                EnsureTarget(m_SSR, halfW, halfH, GL_RGBA16F);
                EnsureTarget(m_SSRHit, halfW, halfH, GL_R16F);
                EnsureTarget(m_SSRHistory[0], halfW, halfH, GL_RGBA16F);
                EnsureTarget(m_SSRHistory[1], halfW, halfH, GL_RGBA16F);
                glViewport(0, 0, m_SSR.Width, m_SSR.Height);
                shader->Bind();
                shader->SetInt("u_Scene", 0);
                shader->SetInt("u_Depth", 1);
                shader->SetInt("u_GNormal", 2);
                shader->SetInt("u_Source", 3);
                shader->SetInt("u_History", 4);
                shader->SetInt("u_HitDistance", 5);
                shader->SetInt("u_DepthTiles", 6);
                shader->SetInt("u_TileSize", depthTiles ? kDepthTileSize : 0);
                BindTexture(6, depthTiles);
                shader->SetFloat3("u_CameraPos", camera.Position);
                shader->SetMat4("u_Projection", projection);
                shader->SetMat4("u_InvProjection", glm::inverse(projection));
                shader->SetMat4("u_View", camera.View);
                shader->SetMat4("u_InvViewProj", invViewProj);
                shader->SetMat4("u_PrevViewProj", m_HasPrevViewProj ? m_PrevViewProj : camera.Projection * camera.View);
                shader->SetFloat("u_MaxDistance", std::max(settings.SSRMaxDistance, 1.0f));
                shader->SetFloat("u_Thickness", std::max(settings.SSRThickness, 0.01f));
                shader->SetFloat("u_MaxRoughness", std::clamp(settings.SSRMaxRoughness, 0.01f, 1.0f));
                shader->SetFloat("u_Frame", fixedNoise ? 0.0f : (float)(m_FrameIndex % 64u));
                // Since the reflected image is reprojected from its own position, the history can be kept long (0.88: a
                // dot ratio of 1.6 % on the TV screen while walking, 0.95: 1.3 %; 0.4 % with reflections off)
                shader->SetFloat("u_Feedback", 0.95f);
                shader->SetFloat2("u_Texel", glm::vec2(1.0f / (float)halfW, 1.0f / (float)halfH));
                BindTexture(0, m_Source);
                BindTexture(1, depth);
                BindTexture(2, GetSceneNormalTexture());
                // 1) Trace: the ray's start shifts with per-pixel noise (no banding); in a single frame the reflection is
                // dotted.
                // The second attachment is the hit distance (for reprojecting the reflected image in the accumulation).
                // 316: with Ray Traced on, the ray is traced in the scene BVH (the same output format: the accumulation
                // and the composite are the same)
                bool traced = false;
                if (settings.RayTracedReflections)
                {
                    CQ_PROFILE_GPU("Ray Traced Reflections");
                    RayTracedEffects::ReflectionInputs rin;
                    rin.Scene = m_Source;
                    rin.Depth = depth;
                    rin.Normal = GetSceneNormalTexture();
                    rin.ViewProj = projection * camera.View;
                    rin.CameraPos = camera.Position;
                    rin.MaxDistance = settings.SSRMaxDistance;
                    rin.MaxRoughness = settings.SSRMaxRoughness;
                    rin.Frame = fixedNoise ? 0u : m_FrameIndex;
                    traced = RayTracedEffects::TraceReflections(rin, m_SSR.Texture, m_SSRHit.Texture);
                    // The trace compute pass changes the texture units and the program
                    shader->Bind();
                    BindTexture(0, m_Source);
                    BindTexture(1, depth);
                    BindTexture(2, GetSceneNormalTexture());
                }
                if (!traced)
                {
                    glNamedFramebufferTexture(m_SSR.Framebuffer, GL_COLOR_ATTACHMENT1, m_SSRHit.Texture, 0);
                    const GLenum traceBuffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
                    glNamedFramebufferDrawBuffers(m_SSR.Framebuffer, 2, traceBuffers);
                    glBindFramebuffer(GL_FRAMEBUFFER, m_SSR.Framebuffer);
                    shader->SetInt("u_Mode", 0);
                    DrawWhereGeometry(*shader, m_SSR, 0.0f, 2);
                }
                // 2) Temporal accumulation (like Unreal r.SSR.Temporal, the Unity HDRP SSR accumulation). When it was left to
                // TAA alone, the TAA history could not hold the reflection while the camera walked, and the TV screen / shiny
                // surfaces looked dotted
                const int next = 1 - m_SSRHistoryIndex;
                glBindFramebuffer(GL_FRAMEBUFFER, m_SSRHistory[next].Framebuffer);
                shader->SetInt("u_Mode", 1);
                shader->SetInt("u_HistoryValid", (m_SSRHistoryValid && m_HasPrevViewProj) ? 1 : 0);
                BindTexture(3, m_SSR.Texture);
                BindTexture(4, m_SSRHistory[m_SSRHistoryIndex].Texture);
                BindTexture(5, m_SSRHit.Texture);
                DrawWhereGeometry(*shader, m_SSRHistory[next], 0.0f);
                BindTexture(3, 0);
                BindTexture(4, 0);
                BindTexture(5, 0);
                ssrTexture = m_SSRHistory[next].Texture;
                // In a debug view (wireframe) the history stays at the last lit frame (275, like SSGI)
                if (!m_HoldTemporalHistory)
                {
                    m_SSRHistoryIndex = next;
                    m_SSRHistoryValid = true;
                }
                Renderer::GetStats().PostProcessPasses += 2;
                ssrDone = true;
            }
        }
        if (clouds)
        {
            CQ_PROFILE_GPU("Volumetric Clouds");
            auto shader = s_CloudDomeEnabled ? PostProcess::GetShader("CloudDome") : nullptr;
            uint32_t noise = CloudNoiseTexture();
            if (Valid(shader) && noise)
            {
                // 360: the clouds accumulate in a dome in direction space (CloudDome.glsl / CloudDome.cqsh). They used to accumulate in screen
                // space at quarter resolution: when the camera turned a little (aiming, recoil, the mouse) the history was resampled every
                // frame, blurred and clipped to this noisy frame; when returning to the same pose the lower band of the sky was different for
                // 8-32 frames and settled again (pixels differing by more than 3 levels after a 0.6-degree jump: SSAA 8199, EQAA 2877, TAA +
                // NIS 1538; with every method). The dome is not attached to the camera: turning does not break the history, and the clouds are
                // the same with every anti-aliasing and resolution
                // The dome's resolution follows the output height: ~1.5 x height texels over 360 degrees (the detail of the old path at native
                // resolution: quarter resolution, ~60 degrees of vertical view). The tiers are 1024 / 2048 / 4096 x 1/4; when the tier changes
                // the old dome is filtered into the new one (the clouds do not jump, the accumulation goes on). When the panel size goes back
                // and forth at a boundary the tier is kept with an 8 % margin
                static GLint s_MaxTexture = 0;
                if (s_MaxTexture == 0)
                    glGetIntegerv(GL_MAX_TEXTURE_SIZE, &s_MaxTexture);
                const uint32_t outH = m_OutputHeight ? m_OutputHeight : m_Height;
                auto tierFor = [](uint32_t h) { return h < 760 ? 1024u : h < 1520 ? 2048u : 4096u; };
                uint32_t domeW = m_CloudDome.Texture ? m_CloudDome.Width : tierFor(outH);
                {
                    const float lo = domeW == 1024 ? 0.0f : domeW == 2048 ? 760.0f : 1520.0f;
                    const float hi = domeW == 1024 ? 760.0f : domeW == 2048 ? 1520.0f : 1.0e9f;
                    if ((float)outH < lo / 1.08f || (float)outH > hi * 1.08f)
                        domeW = tierFor(outH);
                }
                domeW = std::min(domeW, (uint32_t)std::max(s_MaxTexture, 1024));
                const uint32_t kDomeW = domeW, kDomeH = domeW / 4;
                if (!m_CloudDome.Texture || m_CloudDome.Width != kDomeW)
                {
                    RenderTarget prev = m_CloudDome;
                    m_CloudDome = RenderTarget{};
                    CreateTarget(m_CloudDome, kDomeW, kDomeH, GL_RGBA16F);
                    // A spiral in the horizontal (azimuth)
                    glBindTexture(GL_TEXTURE_2D, m_CloudDome.Texture);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
                    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                    glBindTexture(GL_TEXTURE_2D, 0);
                    if (prev.Texture && m_CloudDomeValid)
                    {
                        glBindFramebuffer(GL_READ_FRAMEBUFFER, prev.Framebuffer);
                        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, m_CloudDome.Framebuffer);
                        glBlitFramebuffer(0, 0, (GLint)prev.Width, (GLint)prev.Height, 0, 0, (GLint)kDomeW, (GLint)kDomeH, GL_COLOR_BUFFER_BIT, GL_LINEAR);
                        glBindFramebuffer(GL_FRAMEBUFFER, 0);
                    }
                    else
                        m_CloudDomeValid = false;
                    ReleaseCloudDome(prev);
                }
                // Wind: the offset accumulates frame by frame (the clouds do not jump when the
                // speed / direction changes)
                const float rad = glm::radians(settings.CloudWindDirection);
                m_CloudWind += glm::vec2(std::cos(rad), std::sin(rad)) * settings.CloudWindSpeed * m_DeltaTime;
                if (glm::length(m_CloudWind) > 1.0e6f)
                    m_CloudWind = glm::mod(m_CloudWind, glm::vec2(9000.0f * 64.0f));
                // The accumulation restarts when the settings change; also when the sun moves more than 3 degrees or the camera
                // rises / descends more than 30 m
                auto mixKey = [](uint64_t h, float v) { uint32_t bits; std::memcpy(&bits, &v, 4); return (h ^ bits) * 1099511628211ull; };
                uint64_t key = 1469598103934665603ull;
                for (float v : { settings.CloudCoverage, settings.CloudDensity, settings.CloudBottom, settings.CloudThickness, settings.CloudScale,
                                 settings.CloudColor.r, settings.CloudColor.g, settings.CloudColor.b })
                    key = mixKey(key, v);
                DirectionalLightComponent sunLight;
                const glm::vec3 sun = Renderer3D::GetSunLight(sunLight) ? sunLight.Direction : glm::vec3(0.0f);
                const bool sunJump = glm::length(sun) > 0.5f && glm::length(m_CloudDomeSun) > 0.5f &&
                                     glm::dot(glm::normalize(sun), glm::normalize(m_CloudDomeSun)) < std::cos(glm::radians(3.0f));
                const bool heightJump = std::abs(camera.Position.y - m_CloudDomeHeight) > 30.0f;
                const bool restart = m_CloudDomeValid && (key != m_CloudDomeKey || sunJump || heightJump);
                if (!m_CloudDomeValid || restart)
                {
                    m_CloudDomeKey = key;
                    m_CloudDomeSun = sun;
                    m_CloudDomeHeight = camera.Position.y;
                }
                if (restart)
                    m_CloudDomeHiddenFresh = 128;
                EnsureTarget(m_CloudDomeUpdate, kDomeW / 4, kDomeH / 4, GL_RGBA16F);
                shader->Bind();
                shader->SetInt("u_Noise", 0);
                shader->SetInt("u_Shape", 3);
                shader->SetInt("u_Dome", 1);
                shader->SetInt("u_Update", 2);
                shader->SetFloat("u_Coverage", std::clamp(settings.CloudCoverage, 0.0f, 1.0f));
                shader->SetFloat("u_Density", std::max(settings.CloudDensity, 0.0f));
                shader->SetFloat("u_Bottom", std::max(settings.CloudBottom, 10.0f));
                shader->SetFloat("u_Thickness", std::max(settings.CloudThickness, 50.0f));
                shader->SetFloat("u_Scale", std::max(settings.CloudScale, 0.05f));
                shader->SetFloat2("u_Wind", m_CloudWind);
                shader->SetFloat3("u_CloudColor", settings.CloudColor);
                shader->SetFloat("u_Time", time);
                shader->SetInt("u_Frame", (int)(m_CloudDomeFrame & 0x7fffffffu));
                shader->SetFloat2("u_DomeSize", glm::vec2((float)kDomeW, (float)kDomeH));
                shader->SetMat4("u_ViewProj", projection * camera.View);
                // A visible texel is updated every 16 frames: with a 0.25 weight the ray marching noise averages out in ~4 updates
                // (64 frames). An invisible texel takes the new value in one round (128 frames) after a restart
                shader->SetFloat("u_WeightVisible", 0.25f);
                shader->SetFloat("u_WeightHidden", m_CloudDomeHiddenFresh > 0 ? 1.0f : 0.25f);
                shader->SetFloat("u_CamHeight", m_CloudDomeHeight);
                BindTexture(3, s_CloudShape);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, noise);
                BindTexture(1, 0);
                BindTexture(2, 0);
                auto pass = [&](int index, RenderTarget& target)
                {
                    glBindFramebuffer(GL_FRAMEBUFFER, target.Framebuffer);
                    glViewport(0, 0, target.Width, target.Height);
                    shader->SetInt("u_Pass", index);
                    PostProcess::DrawFullscreenQuad();
                    Renderer::GetStats().PostProcessPasses++;
                };
                // A new dome: all texels; a restart: all visible ones from scratch (the invisible ones in turn, with weight 1)
                if (!m_CloudDomeValid || restart)
                {
                    shader->SetInt("u_All", m_CloudDomeValid ? 0 : 1);
                    pass(0, m_CloudDome);
                }
                if (m_CloudDomeValid)
                {
                    shader->SetInt("u_Restart", restart ? 1 : 0);
                    BindTexture(1, m_CloudDome.Texture);
                    {
                        CQ_PROFILE_GPU("Clouds March");
                        pass(1, m_CloudDomeUpdate);
                    }
                    BindTexture(1, 0);
                    BindTexture(2, m_CloudDomeUpdate.Texture);
                    {
                        CQ_PROFILE_GPU("Clouds Dome Write");
                        pass(2, m_CloudDome);
                    }
                    BindTexture(2, 0);
                }
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, 0);
                if (m_CloudDomeHiddenFresh > 0)
                    --m_CloudDomeHiddenFresh;
                m_CloudDomeValid = true;
                ++m_CloudDomeFrame;
                cloudsDone = true;
                cloudsDome = true;
                cloudsTexture = m_CloudDome.Texture;
                m_CloudHistoryValid = false;        // the history of the screen-space path (from scratch when switching to r.CloudDome 0)
            }
            else if (auto screen = PostProcess::GetShader("Clouds"); Valid(screen) && noise)
            {
                // r.CloudDome 0: the old screen-space path (quarter resolution + a history reprojected in direction
                // space)
                m_CloudDomeValid = false;
                EnsureTarget(m_Clouds, std::max(m_Width / 4, 1u), std::max(m_Height / 4, 1u), GL_RGBA16F);
                glBindFramebuffer(GL_FRAMEBUFFER, m_Clouds.Framebuffer);
                glViewport(0, 0, m_Clouds.Width, m_Clouds.Height);
                // Wind: the offset accumulates frame by frame (the clouds do not jump when the
                // speed / direction changes)
                const float rad = glm::radians(settings.CloudWindDirection);
                m_CloudWind += glm::vec2(std::cos(rad), std::sin(rad)) * settings.CloudWindSpeed * m_DeltaTime;
                if (glm::length(m_CloudWind) > 1.0e6f)
                    m_CloudWind = glm::mod(m_CloudWind, glm::vec2(9000.0f * 64.0f));
                screen->Bind();
                screen->SetInt("u_Noise", 0);
                screen->SetInt("u_Shape", 3);
                screen->SetInt("u_Depth", 1);
                screen->SetMat4("u_InvViewProj", invViewProj);
                screen->SetFloat3("u_CameraPos", camera.Position);
                screen->SetFloat("u_Coverage", std::clamp(settings.CloudCoverage, 0.0f, 1.0f));
                screen->SetFloat("u_Density", std::max(settings.CloudDensity, 0.0f));
                screen->SetFloat("u_Bottom", std::max(settings.CloudBottom, 10.0f));
                screen->SetFloat("u_Thickness", std::max(settings.CloudThickness, 50.0f));
                screen->SetFloat("u_Scale", std::max(settings.CloudScale, 0.05f));
                screen->SetFloat2("u_Wind", m_CloudWind);
                screen->SetFloat3("u_CloudColor", settings.CloudColor);
                screen->SetFloat("u_Time", time);
                BindTexture(3, s_CloudShape);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, noise);
                BindTexture(1, depth);
                PostProcess::DrawFullscreenQuad();
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, 0);
                Renderer::GetStats().PostProcessPasses++;
                cloudsDone = true;
                cloudsTexture = m_Clouds.Texture;

                // Temporal accumulation: the previous frame's clouds are reprojected in direction space and
                // blended (clouds near the horizon do not move by themselves while the camera turns / walks, the
                // ray marching noise averages out)
                auto resolve = PostProcess::GetShader("CloudsResolve");
                if (Valid(resolve))
                {
                    const int next = 1 - m_CloudHistoryIndex;
                    EnsureTarget(m_CloudHistory[0], m_Clouds.Width, m_Clouds.Height, GL_RGBA16F);
                    EnsureTarget(m_CloudHistory[1], m_Clouds.Width, m_Clouds.Height, GL_RGBA16F);
                    glBindFramebuffer(GL_FRAMEBUFFER, m_CloudHistory[next].Framebuffer);
                    glViewport(0, 0, m_CloudHistory[next].Width, m_CloudHistory[next].Height);
                    resolve->Bind();
                    resolve->SetInt("u_Current", 0);
                    resolve->SetInt("u_History", 1);
                    resolve->SetMat4("u_InvViewProj", invViewProj);
                    resolve->SetMat4("u_PrevViewProj", m_PrevCloudViewProj);
                    resolve->SetFloat3("u_CameraPos", camera.Position);
                    resolve->SetFloat2("u_Texel", glm::vec2(1.0f / (float)m_Clouds.Width, 1.0f / (float)m_Clouds.Height));
                    resolve->SetInt("u_HistoryValid", m_CloudHistoryValid ? 1 : 0);
                    resolve->SetFloat("u_Feedback", 0.9f);
                    BindTexture(0, m_Clouds.Texture);
                    BindTexture(1, m_CloudHistory[m_CloudHistoryIndex].Texture);
                    PostProcess::DrawFullscreenQuad();
                    Renderer::GetStats().PostProcessPasses++;
                    m_CloudHistoryIndex = next;
                    m_CloudHistoryValid = true;
                    m_PrevCloudViewProj = projection * camera.View;
                    cloudsTexture = m_CloudHistory[next].Texture;
                }
            }
        }
        if (!cloudsDone)
            m_CloudHistoryValid = false;
        if (fog)
        {
            auto shader = PostProcess::GetShader("VolumetricFog");
            if (Valid(shader))
            {
                EnsureTarget(m_Fog, halfW, halfH, GL_RGBA16F);
                glBindFramebuffer(GL_FRAMEBUFFER, m_Fog.Framebuffer);
                glViewport(0, 0, m_Fog.Width, m_Fog.Height);
                const ShadowPass& shadows = Renderer3D::GetShadowPass();
                const uint32_t shadowMap = shadows.HasValidData() ? shadows.GetAtlasTextureID() : 0;
                shader->Bind();
                shader->SetInt("u_Depth", 0);
                shader->SetInt("u_ShadowMap", 1);
                shader->SetMat4("u_InvViewProj", invViewProj);
                shader->SetMat4("u_View", camera.View);
                shader->SetFloat3("u_CameraPos", camera.Position);
                shader->SetFloat("u_Density", std::max(settings.VolumetricFogDensity, 0.0f));
                shader->SetFloat("u_HeightFalloff", std::max(settings.VolumetricFogHeightFalloff, 0.0f));
                shader->SetFloat("u_BaseHeight", settings.VolumetricFogBaseHeight);
                shader->SetFloat("u_Anisotropy", settings.VolumetricFogAnisotropy);
                shader->SetFloat("u_Intensity", std::max(settings.VolumetricFogIntensity, 0.0f));
                shader->SetFloat("u_MaxDistance", std::max(settings.VolumetricFogDistance, 1.0f));
                shader->SetFloat3("u_Albedo", settings.VolumetricFogAlbedo);
                shader->SetFloat("u_Ambient", std::max(settings.VolumetricFogAmbient, 0.0f));
                shader->SetInt("u_Steps", 32);
                shader->SetInt("u_UseShadows", shadowMap ? 1 : 0);
                // Fog Volume: local density volumes (the transform to unit space + the parameters)
                {
                    const auto& volumes = FogVolumes::GetFrameVolumes();
                    const int count = std::min((int)volumes.size(), FogVolumes::MaxVolumes);
                    shader->SetInt("u_VolumeCount", count);
                    for (int i = 0; i < count; ++i)
                    {
                        const std::string idx = "[" + std::to_string(i) + "]";
                        shader->SetMat4("u_VolumeToUnit" + idx, volumes[(size_t)i].WorldToUnit);
                        shader->SetFloat4("u_VolumeParams" + idx, volumes[(size_t)i].Params);
                        shader->SetFloat4("u_VolumeAlbedo" + idx, volumes[(size_t)i].Albedo);
                        shader->SetFloat4("u_VolumeEmission" + idx, volumes[(size_t)i].Emission);
                    }
                }
                shader->SetFloat("u_Time", time);
                BindTexture(0, depth);
                BindTexture(1, shadowMap);
                PostProcess::DrawFullscreenQuad();
                Renderer::GetStats().PostProcessPasses++;
                fogDone = true;
            }
        }

        RenderTarget& out = NextHDRTarget();
        glBindFramebuffer(GL_FRAMEBUFFER, out.Framebuffer);
        glViewport(0, 0, out.Width, out.Height);
        const bool ao = settings.AmbientOcclusion && m_AOValid;
        combine->Bind();
        combine->SetInt("u_Scene", 0);
        combine->SetInt("u_Depth", 1);
        combine->SetInt("u_AO", 2);
        combine->SetInt("u_SSR", 3);
        combine->SetInt("u_GNormal", 4);
        combine->SetInt("u_Clouds", 5);
        combine->SetInt("u_Fog", 6);
        combine->SetInt("u_GI", 7);
        combine->SetInt("u_GAlbedo", 8);
        combine->SetInt("u_UseGI", giDone ? 1 : 0);
        combine->SetFloat("u_GIIntensity", std::max(settings.SSGIIntensity, 0.0f));
        combine->SetInt("u_UseAO", ao ? 1 : 0);
        // 290: AO only on the indirect lighting (SceneFX.cqsh)
        const uint32_t indirectTex = GetSceneIndirectTexture();
        combine->SetInt("u_Indirect", 9);
        combine->SetInt("u_AOIndirectOnly", indirectTex ? 1 : 0);
        combine->SetFloat2("u_AONearFar", m_AONearFar);
        combine->SetInt("u_UseSSR", ssrDone ? 1 : 0);
        combine->SetInt("u_DeferSSR", (ssrDone && m_DeferSSR) ? 1 : 0);
        if (ssrDone && m_DeferSSR)
        {
            m_DeferredSSRTexture = ssrTexture;
            m_DeferredSSRIntensity = std::max(settings.SSRIntensity, 0.0f);
            m_DeferredSSRInvViewProj = invViewProj;
            m_DeferredSSRCameraPos = camera.Position;
        }
        combine->SetInt("u_UseClouds", cloudsDone ? 1 : 0);
        combine->SetInt("u_CloudDome", cloudsDome ? 1 : 0);
        combine->SetInt("u_UseFog", fogDone ? 1 : 0);
        combine->SetFloat("u_SSRIntensity", std::max(settings.SSRIntensity, 0.0f));
        combine->SetMat4("u_InvViewProj", invViewProj);
        combine->SetFloat3("u_CameraPos", camera.Position);
        combine->SetFloat2("u_FullSize", glm::vec2((float)m_Width, (float)m_Height));
        combine->SetFloat2("u_FogSize", glm::vec2((float)std::max(m_Fog.Width, 1u), (float)std::max(m_Fog.Height, 1u)));
        BindTexture(0, m_Source);
        BindTexture(1, depth);
        BindTexture(2, m_AOBlur.Texture);
        BindTexture(3, ssrDone ? ssrTexture : 0);
        BindTexture(4, ssrDone ? GetSceneNormalTexture() : 0);
        BindTexture(5, cloudsDone ? cloudsTexture : 0);
        BindTexture(6, fogDone ? m_Fog.Texture : 0);
        BindTexture(7, giDone ? m_GI.Texture : 0);
        BindTexture(8, giDone ? GetSceneAlbedoTexture() : 0);
        BindTexture(9, indirectTex);
        // Without clouds and fog the colour stays what it is where nothing was drawn: a copy there, first (its rectangles may go over a region with something
        // in it, the composite's over an empty one, where it writes the same colour)
        auto copy = PostProcess::GetShader("SceneFXCopy");
        if (!cloudsDone && !fogDone && Valid(copy) && HasGeometryRegions())
        {
            copy->Bind();
            copy->SetInt("u_Scene", 0);
            DrawRegions(*copy, out, false);
            combine->Bind();
            DrawRegions(*combine, out, true);
        }
        else
        {
            combine->SetInt("u_Regions", 0);
            combine->SetInt("u_RegionRects", 14);
            combine->SetFloat2("u_PixelUV", glm::vec2(1.0f / (float)out.Width, 1.0f / (float)out.Height));
            BindTexture(14, 0);
            PostProcess::DrawWithoutBuffers(3);
        }
        Renderer::GetStats().PostProcessPasses++;
        m_Source = out.Texture;
        m_AOApplied = ao;
    }

    // 363: Ambient Occlusion debug view with the project's anti-aliasing (effects off): the AO is multiplied into the scene here, before the
    // anti-aliasing, as the shaded view does in RunSceneEffects. In the final composite (after the anti-aliasing) the SSAO of each jittered
    // frame was shown unfiltered: its grain shimmered with TAA while the camera stood still
    void PostProcessStack::ApplyAOViewBeforeAA()
    {
        auto combine = PostProcess::GetShader("SceneFX");
        if (!Valid(combine) || !m_AOValid || !m_AOBlur.Texture)
            return;
        RenderTarget& out = NextHDRTarget();
        glBindFramebuffer(GL_FRAMEBUFFER, out.Framebuffer);
        glViewport(0, 0, out.Width, out.Height);
        combine->Bind();
        combine->SetInt("u_Scene", 0);
        combine->SetInt("u_Depth", 1);
        combine->SetInt("u_AO", 2);
        combine->SetInt("u_UseGI", 0);
        combine->SetInt("u_UseAO", 1);
        combine->SetInt("u_AOIndirectOnly", 0);
        combine->SetFloat2("u_AONearFar", m_AONearFar);
        combine->SetInt("u_UseSSR", 0);
        combine->SetInt("u_UseClouds", 0);
        combine->SetInt("u_CloudDome", 0);
        combine->SetInt("u_UseFog", 0);
        combine->SetFloat2("u_FullSize", glm::vec2((float)m_Width, (float)m_Height));
        BindTexture(0, m_Source);
        BindTexture(1, GetSceneDepthTexture());
        BindTexture(2, m_AOBlur.Texture);
        combine->SetInt("u_Regions", 0);
        combine->SetInt("u_RegionRects", 14);
        combine->SetFloat2("u_PixelUV", glm::vec2(1.0f / (float)out.Width, 1.0f / (float)out.Height));
        BindTexture(14, 0);
        PostProcess::DrawWithoutBuffers(3);
        Renderer::GetStats().PostProcessPasses++;
        m_Source = out.Texture;
        m_AOApplied = true;
    }

    // ------------------------------------------------------------------ Temporal AA

    // Object motion vectors: the opaque objects moving this frame are drawn against the scene depth with their own previous
    // positions. A camera-attached weapon / hands are reprojected with their own motion, not the camera motion (no wobble
    // while jumping, turning); objects like a falling cube or a target take their history from the right place. A pixel not
    // written: the camera motion (depth). Used by the TAA and SMAA T2x resolves
    bool PostProcessStack::RenderObjectVelocity(const RenderCamera& camera)
    {
        bool hasVelocity = false;
        const glm::mat4 jitteredViewProj = JitteredProjection(camera) * camera.View;
        const glm::mat4 viewProj = camera.Projection * camera.View;
        const uint32_t sceneDepth = GetSceneDepthTexture();
        if (sceneDepth && m_HasPrevViewProj && Renderer3D::HasVelocityDraws(this))
        {
            CQ_PROFILE_GPU("Object Motion");
            EnsureTarget(m_Velocity, m_Width, m_Height, GL_RGBA16F);
            if (!m_VelocityFramebuffer)
                glCreateFramebuffers(1, &m_VelocityFramebuffer);
            glNamedFramebufferTexture(m_VelocityFramebuffer, GL_COLOR_ATTACHMENT0, m_Velocity.Texture, 0);
            glNamedFramebufferTexture(m_VelocityFramebuffer, GL_DEPTH_STENCIL_ATTACHMENT, sceneDepth, 0);
            if (glCheckNamedFramebufferStatus(m_VelocityFramebuffer, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
            {
                glBindFramebuffer(GL_FRAMEBUFFER, m_VelocityFramebuffer);
                glViewport(0, 0, m_Width, m_Height);
                const float none[4] = { 1.0e4f, 1.0e4f, 0.0f, 0.0f };   // no velocity: the camera motion from the depth is used
                glClearBufferfv(GL_COLOR, 0, none);
                hasVelocity = Renderer3D::RenderVelocity(this, jitteredViewProj, viewProj, m_PrevViewProj);
            }
        }
        // A multisampled scene (MSAA / EQAA / CSAA / TXAA): the moving transparent meshes (a flying bullet trail) are drawn
        // into the reactive mask here, against the resolved depth; the mask could not be written while the scene was drawn,
        // and instead a screen rectangle whose history was dropped showed as a box with thin lines when firing over a cube
        if (sceneDepth && Renderer3D::HasLateReactive(this))
        {
            EnsureTarget(m_Reactive, m_Width, m_Height, GL_R8);
            if (!m_ReactiveFramebuffer)
                glCreateFramebuffers(1, &m_ReactiveFramebuffer);
            glNamedFramebufferTexture(m_ReactiveFramebuffer, GL_COLOR_ATTACHMENT0, m_Reactive.Texture, 0);
            glNamedFramebufferTexture(m_ReactiveFramebuffer, GL_DEPTH_STENCIL_ATTACHMENT, sceneDepth, 0);
            if (glCheckNamedFramebufferStatus(m_ReactiveFramebuffer, GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE)
            {
                glBindFramebuffer(GL_FRAMEBUFFER, m_ReactiveFramebuffer);
                glViewport(0, 0, m_Width, m_Height);
                if (!m_ReactiveUsed)
                {
                    const float zero[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
                    glClearBufferfv(GL_COLOR, 0, zero);
                }
                if (Renderer3D::RenderLateReactive(this, jitteredViewProj))
                    m_ReactiveUsed = true;
            }
        }
        return hasVelocity;
    }

    // Keeps this frame's scene depth for the next frame (a texture of the same format, a copy on
    // the GPU)
    void PostProcessStack::SavePrevDepth(bool wanted)
    {
        const uint32_t depth = wanted ? GetSceneDepthTexture() : 0;
        if (!depth)
        {
            m_PrevDepthValid = false;
            return;
        }
        // A multisampled depth is not copied (TAA / TAAU read the single-sample resolved depth). The GL_TEXTURE_TARGET query
        // returns 0 on Mesa: the sample count is checked
        GLint w = 0, h = 0, fmt = 0, samples = 0;
        glGetTextureLevelParameteriv(depth, 0, GL_TEXTURE_WIDTH, &w);
        glGetTextureLevelParameteriv(depth, 0, GL_TEXTURE_HEIGHT, &h);
        glGetTextureLevelParameteriv(depth, 0, GL_TEXTURE_INTERNAL_FORMAT, &fmt);
        glGetTextureLevelParameteriv(depth, 0, GL_TEXTURE_SAMPLES, &samples);
        if (samples > 1 || w <= 0 || h <= 0 || fmt == 0)
        {
            m_PrevDepthValid = false;
            return;
        }
        if (!m_PrevDepth || m_PrevDepthWidth != (uint32_t)w || m_PrevDepthHeight != (uint32_t)h || m_PrevDepthFormat != (uint32_t)fmt)
        {
            if (m_PrevDepth)
                glDeleteTextures(1, &m_PrevDepth);
            glCreateTextures(GL_TEXTURE_2D, 1, &m_PrevDepth);
            glTextureStorage2D(m_PrevDepth, 1, (GLenum)fmt, w, h);
            glTextureParameteri(m_PrevDepth, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(m_PrevDepth, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTextureParameteri(m_PrevDepth, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTextureParameteri(m_PrevDepth, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glTextureParameteri(m_PrevDepth, GL_TEXTURE_COMPARE_MODE, GL_NONE);
            if (fmt == GL_DEPTH24_STENCIL8 || fmt == GL_DEPTH32F_STENCIL8)
                glTextureParameteri(m_PrevDepth, GL_DEPTH_STENCIL_TEXTURE_MODE, GL_DEPTH_COMPONENT);
            m_PrevDepthWidth = (uint32_t)w;
            m_PrevDepthHeight = (uint32_t)h;
            m_PrevDepthFormat = (uint32_t)fmt;
        }
        CQ_PROFILE_GPU("Previous Depth Copy");
        glCopyImageSubData(depth, GL_TEXTURE_2D, 0, 0, 0, 0, m_PrevDepth, GL_TEXTURE_2D, 0, 0, 0, 0, w, h, 1);
        m_PrevDepthValid = true;
    }

    // The previous frame's depth has the same size as this frame's scene depth and the previous
    // frame is valid
    bool PostProcessStack::PrevDepthUsable() const
    {
        const uint32_t depth = GetSceneDepthTexture();
        if (!m_PrevDepthValid || !m_PrevDepth || !depth || !m_HasPrevViewProj)
            return false;
        GLint w = 0, h = 0;
        glGetTextureLevelParameteriv(depth, 0, GL_TEXTURE_WIDTH, &w);
        glGetTextureLevelParameteriv(depth, 0, GL_TEXTURE_HEIGHT, &h);
        return (uint32_t)w == m_PrevDepthWidth && (uint32_t)h == m_PrevDepthHeight;
    }

    void PostProcessStack::RunTAA(const PostProcessSettings& settings, const RenderCamera& camera)
    {
        auto shader = PostProcess::GetShader("TAA");
        if (!Valid(shader))
            return;
        CQ_PROFILE_SAMPLE("Render.PostProcess.TAA", Rendering); CQ_PROFILE_GPU("TAA");
        RenderTarget& prev = m_History[m_HistoryIndex];
        RenderTarget& next = m_History[1 - m_HistoryIndex];
        RenderTarget& prevState = m_TAAState[m_HistoryIndex];
        RenderTarget& nextState = m_TAAState[1 - m_HistoryIndex];
        // 386: in the first frame after a resize the previous history and state are read at their old size (the shader addresses the history
        // by UV and textureSize); the history written this frame is at the new size
        const bool carry = m_TAACarryPending && prev.Texture && prevState.Texture && prev.Width == prevState.Width && prev.Height == prevState.Height &&
                           (prev.Width != m_Width || prev.Height != m_Height);
        m_TAACarryPending = false;
        if (!carry)
        {
            EnsureTarget(prev, m_Width, m_Height, GL_RGBA16F);
            EnsureTarget(prevState, m_Width, m_Height, GL_RGBA16F);
        }
        EnsureTarget(next, m_Width, m_Height, GL_RGBA16F);
        EnsureTarget(nextState, m_Width, m_Height, GL_RGBA16F);
        // 356: the accumulated geometry coverage (TAA.cqsh CoverageOut). In a moved frame the previous coverage stays at the old
        // size (read by UV)
        if (!carry || m_TAACoverage[m_HistoryIndex].Width != prev.Width || m_TAACoverage[m_HistoryIndex].Height != prev.Height)
            EnsureTarget(m_TAACoverage[m_HistoryIndex], m_Width, m_Height, GL_RGBA16F);
        EnsureTarget(m_TAACoverage[1 - m_HistoryIndex], m_Width, m_Height, GL_RGBA16F);
        const bool hasVelocity = RenderObjectVelocity(camera);
        // The jitter holder before NIS (RunStillHold) uses this frame's velocity buffer and light change
        m_FinalHasVelocity = hasVelocity;
        // History + state in a single pass (two colour attachments). The attachments are bound every frame: when the size
        // changes the textures are recreated, and OpenGL may give the deleted texture's number to the new texture; a cache
        // looking at the number made it draw into the old (orphaned) texture and left every second frame black
        const int ni = 1 - m_HistoryIndex;
        if (!m_TAAFramebuffer[ni])
            glCreateFramebuffers(1, &m_TAAFramebuffer[ni]);
        const bool taaDebug = ConsoleSystem::Overrides().TAADebug == 1;
        if (taaDebug)
            EnsureTarget(m_TAADebug, m_Width, m_Height, GL_RGBA16F);
        // The power of a point / spot light changed this frame (a muzzle flash): TAA trusts the history less in pixels whose brightness
        // changes. A short change lasting at most 6 frames is never written into the history (with a constantly flickering light it is
        // written, otherwise the history goes stale)
        const bool lightingChanged = Renderer3D::ConsumeLightingChange(this);
        m_TAALightingChanged = lightingChanged;
        m_LightChangeFrames = lightingChanged ? m_LightChangeFrames + 1 : 0;
        m_FramesSinceLightChange = lightingChanged ? 0 : std::min(m_FramesSinceLightChange + 1, 1000);
        const bool lightingFreeze = lightingChanged && m_LightChangeFrames <= 6;
        // In a frame with particles or a short light change, the shown image is written into a target separate from the history (smoke and
        // flashes do not go into the history). Also with moving objects: an object moving slower than half a pixel a frame keeps a history
        // with a sub-pixel offset (TAA.cqsh), shown sampled at the pixel's own place
        const bool separateDisplay = m_ReactiveUsed || lightingFreeze || m_TranslucencyDone || hasVelocity;
        // The debug view binds the display target too (its slot is below the debug slot, see the draw buffers below)
        if (separateDisplay || taaDebug)
            EnsureTarget(m_TAADisplay, m_Width, m_Height, GL_RGBA16F);
        // 397: separate translucency (Unreal's separate translucency): the particles' contribution this frame (the scene colour after the
        // particles - before them) is taken out of TAA's input and added to the shown image only. The history used to be kept under the
        // smoke and the smoke shown as the history + the low-frequency difference of the jittered frame: in the ~20 frames of a shot's
        // muzzle smoke the gaps between the cubes faded and blinked (the jittered frame misses the sub-pixel gaps in some frames). Now
        // the surfaces under the smoke accumulate as without it, and the smoke is laid over the anti-aliased image
        uint32_t taaInput = m_Source;
        bool separateTranslucency = false;
        if (m_TranslucencyDone && m_TranslucencyAfter.Width == m_Width && m_TranslucencyAfter.Height == m_Height)
        {
            auto split = PostProcess::GetShader("TransientLight");
            if (Valid(split))
            {
                EnsureTarget(m_TAAOpaqueInput, m_Width, m_Height, GL_RGBA16F);
                glBindFramebuffer(GL_FRAMEBUFFER, m_TAAOpaqueInput.Framebuffer);
                glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
                split->Bind();
                split->SetInt("u_Mode", 4);
                split->SetInt("u_Scene", 0);
                split->SetInt("u_Lit", 1);
                split->SetInt("u_Unlit", 2);
                ClearTextureUnits({ 3, 4, 5 });   // u_Transmittance / u_Layer / u_Depth (not read by mode 4)
                BindTexture(0, m_Source);
                BindTexture(1, m_TranslucencyAfter.Texture);
                BindTexture(2, m_TranslucencyBefore.Texture);
                PostProcess::DrawFullscreenQuad();
                Renderer::GetStats().PostProcessPasses++;
                // This frame's particle layer (light = after - before x T, a = T; a faint layer averaged with the previous frame's) in its own pass
                // (TransientLight mode 5, as for the LDR methods), laid over TAA's shown image. It used to be a sixth output of the TAA pass: with
                // the shown image that made 36 bytes per pixel, more than the 32 Apple GPUs before the A11 and the iOS Simulator take in one pass
                // (the pipeline was refused and the game stopped at the first particles; WebGPU's default limit is 32 bytes too)
                if (m_TranslucencyHistory[ni].Width == m_Width && m_TranslucencyHistory[ni].Height == m_Height)
                {
                    const bool layerHistory = m_TranslucencyHistoryValid && m_HistoryValid && m_HasPrevViewProj
                                              && m_TranslucencyHistory[m_HistoryIndex].Width == m_Width && m_TranslucencyHistory[m_HistoryIndex].Height == m_Height;
                    glBindFramebuffer(GL_FRAMEBUFFER, m_TranslucencyHistory[ni].Framebuffer);
                    glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
                    split->SetInt("u_Mode", 5);
                    split->SetInt("u_Lit", 1);
                    split->SetInt("u_Unlit", 2);
                    split->SetInt("u_Transmittance", 3);
                    split->SetInt("u_LayerHistory", 4);
                    split->SetInt("u_Depth", 5);
                    split->SetInt("u_HasLayerHistory", layerHistory ? 1 : 0);
                    split->SetMat4("u_InvViewProj", glm::inverse(JitteredProjection(camera) * camera.View));
                    split->SetMat4("u_PrevViewProj", m_HasPrevViewProj ? m_PrevViewProj : camera.Projection * camera.View);
                    split->SetFloat2("u_JitterUV", m_JitterActive ? m_JitterNDC * 0.5f : glm::vec2(0.0f));
                    split->SetInt("u_CameraStill", IsCameraStill(camera.Projection * camera.View) ? 1 : 0);
                    BindTexture(1, m_TranslucencyAfter.Texture);
                    BindTexture(2, m_TranslucencyBefore.Texture);
                    BindTexture(3, m_ParticleTransmittance.Texture);
                    BindTexture(4, layerHistory ? m_TranslucencyHistory[m_HistoryIndex].Texture : 0);
                    BindTexture(5, GetSceneDepthTexture());
                    PostProcess::DrawFullscreenQuad();
                    Renderer::GetStats().PostProcessPasses++;
                    taaInput = m_TAAOpaqueInput.Texture;
                    separateTranslucency = true;
                }
            }
        }
        {
            // Liste 1 item 8: the draw buffers have no empty (GL_NONE) slot below a bound one. The attachments every frame writes come first
            // (history, state, coverage), then the separate display, then the debug view (TAAFragment.glsl's output locations); the debug
            // view binds the display slot too (written, not shown). The debug slot used to be 2, empty in every frame without the debug view:
            // with radeonsi from Mesa 26.1 (88986dcc9) the outputs after the empty slot were not written, the history and the shown image
            // froze while TAA was on (zz_fbcur: frame-to-frame change 0.00) and six native TAA tests failed
            const bool displayBound = separateDisplay || taaDebug;
            const GLenum buffers[5] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3, GL_COLOR_ATTACHMENT4 };
            glNamedFramebufferDrawBuffers(m_TAAFramebuffer[ni], taaDebug ? 5 : (displayBound ? 4 : 3), buffers);
        }
        glNamedFramebufferTexture(m_TAAFramebuffer[ni], GL_COLOR_ATTACHMENT5, 0, 0);
        glNamedFramebufferTexture(m_TAAFramebuffer[ni], GL_COLOR_ATTACHMENT4, taaDebug ? m_TAADebug.Texture : 0, 0);
        glNamedFramebufferTexture(m_TAAFramebuffer[ni], GL_COLOR_ATTACHMENT3, (separateDisplay || taaDebug) ? m_TAADisplay.Texture : 0, 0);
        glNamedFramebufferTexture(m_TAAFramebuffer[ni], GL_COLOR_ATTACHMENT0, next.Texture, 0);
        glNamedFramebufferTexture(m_TAAFramebuffer[ni], GL_COLOR_ATTACHMENT1, nextState.Texture, 0);
        glNamedFramebufferTexture(m_TAAFramebuffer[ni], GL_COLOR_ATTACHMENT2, m_TAACoverage[ni].Texture, 0);
        // The particle reactive mask: the pixels covered by smoke / dust / sparks this frame. With separate translucency the particles are not in the
        // input: only the coverage drawn before them (water, moving transparent meshes)
        const bool reactiveForTAA = separateTranslucency ? m_ReactiveBeforeUsed : m_ReactiveUsed;
        // OWN-1: a frame without any of the events (an edit warm-up, a resized history, a widening
        // field of view, the debug view) runs a program with them folded out and the camera's stillness folded in (TAAStill / TAAMove,
        // Include/TAAFragment.glsl: a third to a half of the full program's code); the uniforms below are set the same way
        // Liste 4 item 2: the Performance Report shows which TAA program ran (the full one costs far more on the laptop's Intel GPU)
        const char* taaProgramLabel = "TAA program: full (TAA)";
        const std::shared_ptr<Shader> fullShader = shader;
        std::shared_ptr<Shader> plainShader;   // set with TAAStill / TAAMove
        std::shared_ptr<Shader> nearShader;    // set with TAAMove
        std::shared_ptr<Shader> reactiveShader;   // set with both: water or a moving transparent object in reach
        std::shared_ptr<Shader> plainReactiveShader;   // the same in otherwise plain regions, the camera moving
        bool movingRegions = false;
        {
            const glm::mat4 viewProjQuiet = camera.Projection * camera.View;
            const bool stillQuiet = IsCameraStill(viewProjQuiet);
            // Particles are no event where they are split off (separate translucency): every program lays their layer over the shown image. Water and moving
            // transparent objects are one only in their regions (below). One spark anywhere used to give the whole image to the full program
            const bool quiet = ConsoleSystem::Overrides().TAAQuiet != 0 && !taaDebug && !carry
                               && !(m_EditRestartLeft > 0 && stillQuiet) && !(!stillQuiet && IsFieldOfViewWidening(viewProjQuiet));
            if (quiet)
            {
                // Liste 1 item 14: a light's power changed (a muzzle flash, four frames of every shot): programs of their own with the light change in them. These frames ran the
                // full program over the whole image, a hitch at every shot
                const bool light = lightingChanged;
                auto quietShader = PostProcess::GetShader(stillQuiet ? (light ? "TAAStillLight" : "TAAStill") : (light ? "TAAMoveLight" : "TAAMove"));
                if (Valid(quietShader))
                {
                    shader = quietShader;
                    reactiveShader = PostProcess::GetShader(stillQuiet ? (light ? "TAAStillReactiveLight" : "TAAStillReactive") : (light ? "TAAMoveReactiveLight" : "TAAMoveReactive"));
                    taaProgramLabel = stillQuiet ? (light ? "TAA program: still, a light changed (TAAStillLight)" : "TAA program: still (TAAStill)")
                                                 : (light ? "TAA program: moving, a light changed (TAAMoveLight)" : "TAA program: moving (TAAMove)");
                    // The regions no moving object reaches run the plain program (TAARegions.cqsh). A moving camera needs most of the paths at the edges
                    // of the surfaces too: a map of its own (TAAMoveRegions.cqsh) and a short form of the resolve written for the rest
                    // (without a history the whole program starts one)
                    if (stillQuiet)
                        plainShader = light ? PostProcess::GetShader("TAAStillPlainLight") : m_HistoryValid ? PostProcess::GetShader(ConsoleSystem::Overrides().TAARegions == 2 ? "TAAStillCheck" : "TAAStillPlain") : nullptr;
                    else if (m_TAAVariant == 0 && m_HistoryValid && m_HasPrevViewProj && m_TAACoverageValid && ConsoleSystem::Overrides().TAAMoveRegions != 0)
                    {
                        const bool check = ConsoleSystem::Overrides().TAAMoveRegions == 2;
                        plainShader = PostProcess::GetShader(check ? (light ? "TAAMoveCheckLight" : "TAAMoveCheck") : (light ? "TAAMovePlainLight" : "TAAMovePlain"));
                        // (beside a moving object the whole program draws these few frames)
                        nearShader = light ? quietShader : PostProcess::GetShader(check ? "TAAMoveCheck" : "TAAMoveNear");
                        // (not in the few frames of a light change)
                        plainReactiveShader = light ? nullptr : PostProcess::GetShader(check ? "TAAMoveReactiveCheck" : "TAAMovePlainReactive");
                        movingRegions = true;
                    }
                }
            }
        }
        // The camera does not move (the unjittered view-projection is the same as the previous frame's): the motion of static
        // surfaces is exactly zero. The reprojection from depth produced a subpixel "motion" on distant surfaces from
        // floating-point error, the pixel did not count as static, the history did not accumulate, and distant edges (the wall
        // top, the gaps between cubes) blinked with the jitter cycle
        const bool cameraStill = IsCameraStill(camera.Projection * camera.View);
        m_CameraStill = cameraStill;
        // 368: after an edit (deleted / restored object) the view is redrawn once per jitter phase before it is shown (warm-up). Pixels
        // whose neighbourhood changed in that edit restart an equal-weight average over these draws and the next shown frame, so the
        // first shown frame is the full jitter cycle's mean of the new scene (k = 1 .. phases + 1; 0 = normal accumulation)
        int editRestart = 0;
        if (m_EditRestartLeft > 0)
        {
            if (cameraStill && m_HistoryValid && m_HasPrevViewProj)
            {
                editRestart = (int)++m_EditRestartIndex;
                --m_EditRestartLeft;
            }
            else
                m_EditRestartLeft = 0;
        }
        NoteTemporalStart(m_HistoryValid && m_HasPrevViewProj);
        // The motion flag (the normal attachment's w): with TAA on the normal attachment always
        // exists
        const uint32_t normals = GetSceneNormalTexture();
        const bool coverageHistory = m_TAACoverageValid && m_HistoryValid && m_HasPrevViewProj;
        // The screen rectangles of moving objects (the extra ones merge into the last rectangle)
        static std::vector<glm::vec4> s_Rects;
        {
            Renderer3D::GetMovingRects(this, s_Rects);
            constexpr size_t kMax = 32;
            if (s_Rects.size() > kMax)
            {
                for (size_t i = kMax; i < s_Rects.size(); ++i)
                {
                    s_Rects[kMax - 1].x = std::min(s_Rects[kMax - 1].x, s_Rects[i].x);
                    s_Rects[kMax - 1].y = std::min(s_Rects[kMax - 1].y, s_Rects[i].y);
                    s_Rects[kMax - 1].z = std::max(s_Rects[kMax - 1].z, s_Rects[i].z);
                    s_Rects[kMax - 1].w = std::max(s_Rects[kMax - 1].w, s_Rects[i].w);
                }
                s_Rects.resize(kMax);
            }
        }
        // The world boxes of moving objects (the shadow volume test; the extra ones merge into the
        // last box)
        static std::vector<glm::vec4> s_ShadowBoxes, s_Groups;
        glm::vec3 towardSun(0.0f, 1.0f, 0.0f);
        {
            if (!Renderer3D::GetMovingShadowBoxes(this, s_ShadowBoxes, towardSun))
                s_ShadowBoxes.clear();
            constexpr size_t kMaxBoxes = 32;
            if (s_ShadowBoxes.size() > kMaxBoxes * 2)
            {
                // Extra boxes are reduced by merging those closest to each other: at every step the pair whose union adds
                // the least volume (parts of the same object, its place in this and the previous frame). The extras used to
                // always merge into the last box: the whole arena between distant moving targets and the player's weapon
                // became a single box, the ground and the cubes counted as "inside a moving shadow" and the history was not
                // trusted, and the gaps between the cubes blinked while walking in the game (it did not happen in the
                // Viewport since there were no moving objects there)
                static BoxMerge s_Boxes;
                static std::vector<glm::vec2> s_Shifts;   // the shadow's shift (GetMovingShadowBoxes), unknown for a merged pair that slid differently
                s_Boxes.Clear();
                s_Shifts.clear();
                for (size_t i = 0; i + 1 < s_ShadowBoxes.size(); i += 2)
                {
                    s_Boxes.Add(glm::vec3(s_ShadowBoxes[i]), glm::vec3(s_ShadowBoxes[i + 1]));
                    s_Shifts.push_back(glm::vec2(s_ShadowBoxes[i].w, s_ShadowBoxes[i + 1].w));
                }
                while (s_Boxes.Count() > kMaxBoxes)
                {
                    const auto [a, b] = s_Boxes.Cheapest();
                    // One object's boxes of this and the previous frame are the usual pair: its speed changed a little in between
                    const glm::vec2 shiftA = s_Shifts[a], shiftB = s_Shifts[b];
                    const bool sameShift = glm::length(shiftA - shiftB) <= 0.1f * std::max(glm::length(shiftA), glm::length(shiftB)) + 0.0005f;
                    s_Shifts[a] = sameShift ? 0.5f * (shiftA + shiftB) : glm::vec2(Renderer3D::kUnknownShadowShift);
                    s_Boxes.Join(a, b, false);
                    s_Shifts[b] = s_Shifts.back();
                    s_Shifts.pop_back();
                }
                s_ShadowBoxes.clear();
                for (size_t i = 0; i < s_Boxes.Count(); ++i)
                {
                    s_ShadowBoxes.push_back(glm::vec4(s_Boxes.Lo(i), s_Shifts[i].x));
                    s_ShadowBoxes.push_back(glm::vec4(s_Boxes.Hi(i), s_Shifts[i].y));
                }
            }
            GroupBoxes(s_ShadowBoxes, s_Groups);
        }
        const auto setMovingObjects = [&](const std::shared_ptr<Shader>& program)
        {
            program->SetInt("u_MovingCount", (int)s_Rects.size());
            program->SetFloat4Array("u_MovingRects", s_Rects.data(), (uint32_t)s_Rects.size());
            program->SetInt("u_ShadowGroupCount", (int)(s_Groups.size() / 2));
            program->SetFloat4Array("u_ShadowGroups", s_Groups.data(), (uint32_t)s_Groups.size());
            program->SetInt("u_ShadowBoxCount", (int)(s_ShadowBoxes.size() / 2));
            program->SetFloat3("u_TowardSun", towardSun);
            program->SetFloat("u_SlideLimit", 8.0f * 2.0f / (std::max(std::abs(camera.Projection[1][1]), 1e-6f) * (float)m_Height));
            program->SetFloat4Array("u_ShadowBoxes", s_ShadowBoxes.data(), (uint32_t)s_ShadowBoxes.size());
        };
        // Liste 4 item 2: the regions a moving object reaches, one texel per 16x16 pixels. The normals and the depth have the image's size with native
        // TAA; were they not, the whole image would run the whole program
        const auto hasImageSize = [this](uint32_t texture)
        {
            GLint w = 0, h = 0;
            glGetTextureLevelParameteriv(texture, 0, GL_TEXTURE_WIDTH, &w);
            glGetTextureLevelParameteriv(texture, 0, GL_TEXTURE_HEIGHT, &h);
            return (uint32_t)w == m_Width && (uint32_t)h == m_Height;
        };
        auto regionShader = PostProcess::GetShader(movingRegions ? "TAAMoveRegions" : "TAARegions");
        auto cellShader = movingRegions ? PostProcess::GetShader("TAAMoveCells") : nullptr;
        const bool regions = ConsoleSystem::Overrides().TAARegions != 0 && plainShader && Valid(plainShader) && Valid(regionShader) && (!movingRegions || (Valid(cellShader) && nearShader && Valid(nearShader))) && GetSceneDepthTexture() && hasImageSize(GetSceneDepthTexture())
                             && (!normals || hasImageSize(normals));
        if (reactiveForTAA && !regions)
        {
            // Without the map of the regions: the full program over the whole image
            shader = fullShader;
            taaProgramLabel = "TAA program: full (TAA)";
        }
        // The regions with nothing but the AR camera picture take it as it is (TAAPicture.cqsh)
        auto pictureShader = PostProcess::GetShader("TAAPicture");
        const bool picture = regions && coverageHistory && ConsoleSystem::Overrides().TAAMoveRegions != 2 && Renderer3D::GetBackgroundImage() != 0 && Valid(pictureShader);
        const uint32_t pictureShare = m_TranslucencyDone ? m_TranslucencyBefore.Texture : GetSceneColorTexture();   // its alpha: Renderer3D::SetSceneBlend
        const bool splitReactive = regions && movingRegions && reactiveForTAA && Valid(plainReactiveShader) && Valid(reactiveShader);
        const RenderTarget& regionsBefore = m_TAARegions[m_HistoryIndex];
        RenderTarget& regionsNow = m_TAARegions[1 - m_HistoryIndex];
        if (regions && movingRegions)
        {
            CQ_PROFILE_GPU("TAA cells");
            EnsureTarget(m_TAACells, (m_Width + 3) / 4, (m_Height + 3) / 4, GL_RGBA32F);
            glBindFramebuffer(GL_FRAMEBUFFER, m_TAACells.Framebuffer);
            glViewport(0, 0, (GLsizei)m_TAACells.Width, (GLsizei)m_TAACells.Height);
            cellShader->Bind();
            cellShader->SetInt("u_Depth", 0);
            cellShader->SetInt("u_History", 1);
            cellShader->SetInt("u_CoverageHistory", 2);
            cellShader->SetFloat2("u_Texel", glm::vec2(1.0f / (float)m_Width, 1.0f / (float)m_Height));
            cellShader->SetMat4("u_InvViewProj", glm::inverse(JitteredProjection(camera) * camera.View));
            BindTexture(0, GetSceneDepthTexture());
            BindTexture(1, prev.Texture);
            BindTexture(2, m_TAACoverage[m_HistoryIndex].Texture);
            cellShader->SetInt("u_HasPicture", picture ? 1 : 0);
            cellShader->SetInt("u_Scene", 3);
            BindTexture(3, picture ? pictureShare : 0);
            PostProcess::DrawFullscreenQuad();
            Renderer::GetStats().PostProcessPasses++;
        }
        if (regions)
        {
            CQ_PROFILE_GPU("TAA regions");
            EnsureTarget(regionsNow, (m_Width + 15) / 16, (m_Height + 15) / 16, GL_RGBA8);
            glBindFramebuffer(GL_FRAMEBUFFER, regionsNow.Framebuffer);
            glViewport(0, 0, (GLsizei)regionsNow.Width, (GLsizei)regionsNow.Height);
            // Every texture read over the whole image costs as much as the arithmetic of this pass (memory: most on a GPU without its own), so each is
            // read only where it can hold something:
            // - the velocity inside the rectangles of what was drawn into it;
            // - the motion flag only if an object may have it outside the velocity buffer (with a multisampled scene the two can differ at edges);
            // - the stored offsets only beside the regions marked in the frame before: a frame drawn by regions writes them nowhere else
            static std::vector<glm::vec4> s_Drawn;
            const bool drawnKnown = hasVelocity && Renderer3D::GetVelocityRects(this, s_Drawn);
            constexpr size_t kMaxDrawn = 32;
            if (drawnKnown && s_Drawn.size() > kMaxDrawn)
            {
                for (size_t i = kMaxDrawn; i < s_Drawn.size(); ++i)
                    s_Drawn[kMaxDrawn - 1] = glm::vec4(glm::min(glm::vec2(s_Drawn[kMaxDrawn - 1]), glm::vec2(s_Drawn[i])),
                                                       glm::max(glm::vec2(s_Drawn[kMaxDrawn - 1].z, s_Drawn[kMaxDrawn - 1].w), glm::vec2(s_Drawn[i].z, s_Drawn[i].w)));
                s_Drawn.resize(kMaxDrawn);
            }
            const bool flagAlone = normals && (GetCurrentSamples() > 1 || Renderer3D::HasFlagWithoutVelocity(this) || (!hasVelocity && Renderer3D::HasVelocityDraws(this)));
            const bool chained = m_TAARegionsChained && regionsBefore.Texture && regionsBefore.Width == regionsNow.Width && regionsBefore.Height == regionsNow.Height;
            const bool aoChange = m_AOValid && m_AOPrevValid;
            regionShader->Bind();
            regionShader->SetInt("u_LoopOne", 1);
            regionShader->SetFloat2("u_Texel", glm::vec2(1.0f / (float)m_Width, 1.0f / (float)m_Height));
            regionShader->SetMat4("u_InvViewProj", glm::inverse(JitteredProjection(camera) * camera.View));
            regionShader->SetInt("u_CoverageHistory", 0);
            regionShader->SetInt("u_Velocity", 1);
            regionShader->SetInt("u_Depth", 2);
            regionShader->SetInt("u_GNormal", 3);
            regionShader->SetInt("u_RegionsBefore", 4);
            regionShader->SetInt("u_Reactive", 6);
            regionShader->SetInt("u_HasReactive", reactiveForTAA ? 1 : 0);
            regionShader->SetInt("u_SplitReactive", splitReactive ? 1 : 0);
            BindTexture(6, reactiveForTAA ? (separateTranslucency ? m_ReactiveBeforeParticles.Texture : m_Reactive.Texture) : 0);
            regionShader->SetInt("u_Chained", chained ? 1 : 0);
            regionShader->SetInt("u_HasMotionFlag", flagAlone ? 1 : 0);
            regionShader->SetInt("u_HasVelocity", hasVelocity ? 1 : 0);
            regionShader->SetInt("u_DrawnCount", drawnKnown ? (int)s_Drawn.size() : -1);
            if (drawnKnown)
                regionShader->SetFloat4Array("u_Drawn", s_Drawn.data(), (uint32_t)s_Drawn.size());
            regionShader->SetInt("u_HasCoverageHistory", coverageHistory ? 1 : 0);
            regionShader->SetFloat("u_AOReach", aoChange ? 2.0f * std::max(settings.AORadius, 0.01f) : 0.0f);
            if (movingRegions)
            {
                regionShader->SetMat4("u_PrevViewProj", m_PrevViewProj);
                regionShader->SetFloat2("u_ImageSize", glm::vec2((float)m_Width, (float)m_Height));
                regionShader->SetInt("u_Cells", 5);
                BindTexture(5, m_TAACells.Texture);
            }
            else
            {
                regionShader->SetInt("u_Scene", 5);
                BindTexture(5, picture ? pictureShare : 0);
                const bool tiles = picture && m_DepthTilesOf != 0 && m_DepthTilesOf == GetSceneDepthTexture();
                regionShader->SetInt("u_RegionDepth", 7);
                regionShader->SetInt("u_HasRegionDepth", tiles ? 1 : 0);
                BindTexture(7, tiles ? m_DepthTiles[1].Texture : 0);
            }
            regionShader->SetInt("u_HasPicture", picture ? 1 : 0);
            setMovingObjects(regionShader);
            BindTexture(0, m_TAACoverage[m_HistoryIndex].Texture);
            BindTexture(1, hasVelocity ? m_Velocity.Texture : 0);
            BindTexture(2, GetSceneDepthTexture());
            BindTexture(3, normals);
            BindTexture(4, chained ? regionsBefore.Texture : 0);
            PostProcess::DrawFullscreenQuad();
            Renderer::GetStats().PostProcessPasses++;
        }
        m_TAARegionsChained = regions;
        if (m_HistoryValid)
            ExchangeBackgroundInHistory(prev, coverageHistory, camera, settings.Exposure, picture ? regionsNow.Texture : 0);
        glBindFramebuffer(GL_FRAMEBUFFER, m_TAAFramebuffer[ni]);
        glViewport(0, 0, next.Width, next.Height);
        const auto draw = [&](const std::shared_ptr<Shader>& shader, int regionValue, const char* label)
        {
            shader->Bind();
            shader->SetInt("u_Current", 0);
            shader->SetInt("u_History", 1);
            shader->SetInt("u_Depth", 2);
            shader->SetMat4("u_InvViewProj", glm::inverse(JitteredProjection(camera) * camera.View));
            shader->SetMat4("u_PrevViewProj", m_HasPrevViewProj ? m_PrevViewProj : camera.Projection * camera.View);
            shader->SetFloat2("u_Texel", glm::vec2(1.0f / (float)m_Width, 1.0f / (float)m_Height));
            shader->SetFloat2("u_JitterUV", m_JitterActive ? m_JitterNDC * 0.5f : glm::vec2(0.0f));
            {
                // The 3x3 filter weights (TAAFragment.glsl) depend only on the frame's jitter: one evaluation here instead of 18 exp per pixel
                const glm::vec2 jitterPx = (m_JitterActive ? m_JitterNDC * 0.5f : glm::vec2(0.0f)) / glm::vec2(1.0f / (float)m_Width, 1.0f / (float)m_Height);
                glm::vec2 sum(0.0f), weights[9];
                for (int k = 0; k < 9; ++k)
                {
                    const glm::vec2 d = glm::vec2((float)(k % 3 - 1), (float)(k / 3 - 1)) - jitterPx;
                    const glm::vec2 w(std::exp(-2.29f * glm::dot(d, d)), std::exp(-4.5f * glm::dot(d, d)));
                    sum += w;
                    weights[k] = w;
                }
                shader->SetFloat2Array("u_FilterW", weights, 9);
                shader->SetFloat2("u_FilterWSum", sum);
            }
            shader->SetFloat("u_Feedback", std::clamp(settings.TAAFeedback, 0.5f, 0.97f));
            shader->SetInt("u_Debug", taaDebug ? 1 : 0);
            shader->SetInt("u_HistoryValid", (m_HistoryValid && m_HasPrevViewProj) ? 1 : 0);
            shader->SetInt("u_HistoryCarry", carry ? 1 : 0);
            shader->SetInt("u_CameraStill", cameraStill ? 1 : 0);
            shader->SetInt("u_EditRestart", editRestart);
            // The camera position in this and the previous frame: TAA looks at how much the view direction to a surface point turns in a
            // frame (the paths that trust the history close while the camera turns around an object). In a perspective projection the
            // eye point goes to the point (0, 0, k, 0) in clip space: the third column of the inverse view-projection
            {
                const auto eyeOf = [](const glm::mat4& viewProj)
                {
                    const glm::vec4 e = glm::inverse(viewProj)[2];
                    return std::abs(e.w) > 1e-12f ? glm::vec3(e) / e.w : glm::vec3(0.0f);
                };
                const glm::mat4 viewProjNow = camera.Projection * camera.View;
                shader->SetFloat3("u_CameraPos", eyeOf(viewProjNow));
                shader->SetFloat3("u_PrevCameraPos", eyeOf(m_HasPrevViewProj ? m_PrevViewProj : viewProjNow));
                // A field of view change (right-click aim, a scope): the image grows / shrinks by the ratio of the focal lengths.
                // Since the view transform is rigid, the focal length is the ratio of the length of the view-projection's y row to
                // that of its w row
                const auto focalOf = [](const glm::mat4& m)
                {
                    const float w = glm::length(glm::vec3(m[0][3], m[1][3], m[2][3]));
                    return w > 1e-8f ? glm::length(glm::vec3(m[0][1], m[1][1], m[2][1])) / w : 0.0f;
                };
                const float focalPrev = m_HasPrevViewProj ? focalOf(m_PrevViewProj) : 0.0f, focalNow = focalOf(viewProjNow);
                shader->SetFloat("u_ProjScale", (focalPrev > 1e-6f && focalNow > 1e-6f) ? focalNow / focalPrev : 1.0f);
                shader->SetInt("u_MinifyHold", (!IsCameraStill(viewProjNow) && IsFieldOfViewWidening(viewProjNow)) ? 1 : 0);
            }
            shader->SetInt("u_LightingChanged", lightingChanged ? 1 : 0);
            shader->SetInt("u_LightingSince", m_FramesSinceLightChange);
            shader->SetInt("u_LightingFreeze", lightingFreeze ? 1 : 0);
            // The temporal method variant (TSAA / TSSAA); TXAA and TAA use the main path
            shader->SetInt("u_Variant", m_TAAVariant);
            if (regionValue > 0 || ConsoleSystem::Overrides().TAAMoveRegions == 2 || ConsoleSystem::Overrides().TAARegions == 2)
                setMovingObjects(shader);
            shader->SetInt("u_GNormal", 3);
            shader->SetInt("u_HasMotionFlag", normals ? 1 : 0);
            BindTexture(0, taaInput);
            BindTexture(1, prev.Texture);
            BindTexture(2, GetSceneDepthTexture());
            BindTexture(3, normals);
            shader->SetInt("u_State", 4);
            BindTexture(4, prevState.Texture);
            // The sun shadow attachment: a surface whose shadow changes (the shadow of a moving object)
            // does not trust the history
            const uint32_t shadowMask = GetSceneShadowMaskTexture();
            shader->SetInt("u_GShadow", 5);
            shader->SetInt("u_HasShadowMask", shadowMask ? 1 : 0);
            shader->SetFloat2("u_ShadowFade", Renderer3D::GetShadowFade());
            BindTexture(5, shadowMask);
            shader->SetInt("u_Velocity", 6);
            shader->SetInt("u_HasVelocity", hasVelocity ? 1 : 0);
            BindTexture(6, hasVelocity ? m_Velocity.Texture : 0);
            shader->SetInt("u_Reactive", 7);
            shader->SetInt("u_HasReactive", reactiveForTAA ? 1 : 0);
            BindTexture(7, reactiveForTAA ? (separateTranslucency ? m_ReactiveBeforeParticles.Texture : m_Reactive.Texture) : 0);
            shader->SetInt("u_HasTranslucency", separateTranslucency ? 1 : 0);
            // Liste 4 item 4: this and the previous drawing's occlusion; near a moving object TAA drops the history where the occlusion changed
            const bool aoChange = m_AOValid && m_AOPrevValid && m_AOPrev.Width == m_AOBlur.Width && m_AOPrev.Height == m_AOBlur.Height;
            shader->SetInt("u_AONow", 10);
            shader->SetInt("u_AOPrev", 11);
            shader->SetInt("u_HasAOChange", aoChange ? 1 : 0);
            shader->SetFloat("u_AOReach", 2.0f * std::max(settings.AORadius, 0.01f));
            BindTexture(10, aoChange ? m_AOBlur.Texture : 0);
            BindTexture(11, aoChange ? m_AOPrev.Texture : 0);
            shader->SetInt("u_TranslucencyLayer", 12);
            BindTexture(12, separateTranslucency ? m_TranslucencyHistory[ni].Texture : 0);
            // The previous frame's depth (the disocclusion test: was the pixel's own point behind an occluder in the
            // previous frame)
            const bool prevDepth = PrevDepthUsable();
            shader->SetInt("u_PrevDepth", 8);
            shader->SetInt("u_CoverageHistory", 9);
            shader->SetInt("u_HasCoverageHistory", coverageHistory ? 1 : 0);
            shader->SetInt("u_HasPrevDepth", prevDepth ? 1 : 0);
            shader->SetMat4("u_PrevInvViewProj", glm::inverse(m_HasPrevViewProj ? m_PrevViewProj : camera.Projection * camera.View));
            shader->SetMat4("u_ViewProjNow", camera.Projection * camera.View);
            BindTexture(8, prevDepth ? m_PrevDepth : 0);
            BindTexture(9, m_TAACoverage[m_HistoryIndex].Texture);
            shader->SetInt("u_RegionMask", 13);
            BindTexture(13, regions ? regionsNow.Texture : 0);
            CQ_PROFILE_GPU(label);
            // Over the regions the map gives them, or the image. TAAStillPlain covers the image and leaves the marked regions out itself
            shader->SetInt("u_RegionValue", regionValue);
            if (regions)
                shader->SetInt("u_PictureRegions", picture ? 1 : 0);
            const bool overImage = !regions || (regionValue == 0 && !movingRegions && !picture);
            shader->SetInt("u_Regions", overImage ? 0 : 1);
            PostProcess::DrawWithoutBuffers(!overImage ? PostProcess::RegionVertices(regionsNow.Width, regionsNow.Height) : 3);
            Renderer::GetStats().PostProcessPasses++;
        };
        const auto drawPicture = [&](int regionValue)
        {
            pictureShader->Bind();
            pictureShader->SetInt("u_Current", 0);
            pictureShader->SetInt("u_Depth", 1);
            pictureShader->SetInt("u_Scene", 2);
            pictureShader->SetInt("u_CoverageHistory", 3);
            pictureShader->SetInt("u_TranslucencyLayer", 4);
            pictureShader->SetInt("u_RegionMask", 5);
            pictureShader->SetInt("u_Image", 6);
            pictureShader->SetFloat("u_InvExposure", 1.0f / std::max(1e-4f, std::exp2(settings.Exposure)));
            pictureShader->SetInt("u_HasTranslucency", separateTranslucency ? 1 : 0);
            pictureShader->SetInt("u_Test", regionValue == 5 ? 1 : 0);
            pictureShader->SetMat4("u_InvViewProj", glm::inverse(JitteredProjection(camera) * camera.View));
            pictureShader->SetMat4("u_PrevViewProj", m_PrevViewProj);
            pictureShader->SetFloat2("u_JitterUV", m_JitterActive ? m_JitterNDC * 0.5f : glm::vec2(0.0f));
            pictureShader->SetFloat2("u_Texel", glm::vec2(1.0f / (float)m_Width, 1.0f / (float)m_Height));
            pictureShader->SetInt("u_Regions", 1);
            pictureShader->SetInt("u_PictureRegions", 1);
            pictureShader->SetInt("u_RegionValue", regionValue);
            BindTexture(0, taaInput);
            BindTexture(1, GetSceneDepthTexture());
            BindTexture(2, pictureShare);
            BindTexture(3, m_TAACoverage[m_HistoryIndex].Texture);
            BindTexture(4, separateTranslucency ? m_TranslucencyHistory[ni].Texture : 0);
            BindTexture(5, regionsNow.Texture);
            BindTexture(6, Renderer3D::GetBackgroundImage());
            CQ_PROFILE_GPU("TAA program: the AR camera picture (TAAPicture)");
            PostProcess::DrawWithoutBuffers(PostProcess::RegionVertices(regionsNow.Width, regionsNow.Height));
            Renderer::GetStats().PostProcessPasses++;
        };
        if (picture)
            drawPicture(4);
        // The whole program first: its few regions take long (many reads one after another), the plain one's pixels fill the GPU beside them
        if (regions && reactiveForTAA)
        {
            const bool shortForm = reactiveShader && Valid(reactiveShader);
            draw(shortForm ? reactiveShader : fullShader, 3, shortForm ? "TAA program: near water or a transparent object (TAAReactive)" : "TAA program: full (TAA), near water or a transparent object");
            if (splitReactive)
            {
                draw(plainReactiveShader, 6, "TAA program: moving, water or a transparent object over plain regions (TAAMovePlainReactive)");
                // Its pixels without a history of the surface behind (a check runs both programs everywhere)
                if (ConsoleSystem::Overrides().TAAMoveRegions != 2)
                    draw(reactiveShader, 6, "TAA program: moving, what the short program leaves there (TAAMoveReactive)");
            }
        }
        draw(shader, 2, taaProgramLabel);
        if (regions && movingRegions)
            draw(nearShader, 1, "TAA program: moving, near a moving object (TAAMoveNear)");
        if (regions)
            draw(plainShader, 0, movingRegions ? "TAA program: moving, plain regions (TAAMovePlain)" : "TAA program: still, plain regions (TAAStillPlain)");
        if (picture)
            drawPicture(5);
        // Debug view: the history is not affected, only the shown image is a coloured route map
        m_Source = taaDebug ? m_TAADebug.Texture : (separateDisplay ? m_TAADisplay.Texture : next.Texture);
        if (m_DeferredSSRTexture && !taaDebug)
            ApplyDeferredSSR(camera);
        m_HistoryIndex = 1 - m_HistoryIndex;
        m_HistoryValid = true;
        m_TranslucencyHistoryValid = separateTranslucency && m_TranslucencyHistory[ni].Width == m_Width && m_TranslucencyHistory[ni].Height == m_Height;
        m_TAACoverageValid = true;
        m_TAACoverageFrame = m_FrameIndex;
        m_TAARanFrame = m_FrameIndex;
        m_TAAResolved = true;
    }

    void PostProcessStack::ExchangeBackgroundInHistory(RenderTarget& history, bool hasCoverage, const RenderCamera& camera, float exposure, uint32_t regions)
    {
        const uint32_t image = Renderer3D::GetBackgroundImage();
        auto shader = PostProcess::GetShader("BackgroundHistory");
        if (!image || !HasBackgroundBefore() || !Valid(shader))
            return;
        CQ_PROFILE_GPU("AR background in the history");
        glBindFramebuffer(GL_FRAMEBUFFER, history.Framebuffer);
        glViewport(0, 0, (GLsizei)history.Width, (GLsizei)history.Height);
        const GLboolean blend = glIsEnabled(GL_BLEND);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE, GL_ONE);
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
        shader->Bind();
        shader->SetInt("u_Mode", 0);
        shader->SetInt("u_Now", 0);
        shader->SetInt("u_Before", 1);
        shader->SetInt("u_Coverage", 2);
        shader->SetInt("u_HasCoverage", hasCoverage ? 1 : 0);
        shader->SetMat4("u_InvPrevViewProj", glm::inverse(m_PrevViewProj));
        shader->SetMat4("u_ViewProj", camera.Projection * camera.View);
        shader->SetFloat("u_InvExposure", 1.0f / std::max(1e-4f, std::exp2(exposure)));
        BindTexture(0, image);
        BindTexture(1, m_BackgroundBefore.Texture);
        BindTexture(2, hasCoverage ? m_TAACoverage[m_HistoryIndex].Texture : 0);
        shader->SetInt("u_Share", 3);
        shader->SetFloat2("u_ShareJitterUV", m_BackgroundShareJitterUV);
        BindTexture(3, m_BackgroundShare.Texture);
        shader->SetInt("u_HasRegions", regions && hasCoverage ? 1 : 0);
        shader->SetInt("u_Regions", 4);
        BindTexture(4, regions);
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses++;
        glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (!blend)
            glDisable(GL_BLEND);
    }

    void PostProcessStack::KeepBackgroundImage()
    {
        const uint32_t image = Renderer3D::GetBackgroundImage();
        auto shader = PostProcess::GetShader("BackgroundHistory");
        if (!image || !(m_WantTAA || m_WantFogDelta) || !Valid(shader))
            return;
        GLint w = 0, h = 0;
        glGetTextureLevelParameteriv(image, 0, GL_TEXTURE_WIDTH, &w);
        glGetTextureLevelParameteriv(image, 0, GL_TEXTURE_HEIGHT, &h);
        if (w <= 0 || h <= 0)
            return;
        EnsureTarget(m_BackgroundBefore, (uint32_t)w, (uint32_t)h, GL_RGBA8);
        glBindFramebuffer(GL_FRAMEBUFFER, m_BackgroundBefore.Framebuffer);
        glViewport(0, 0, w, h);
        shader->Bind();
        shader->SetInt("u_Mode", 1);
        shader->SetInt("u_Now", 0);
        BindTexture(0, image);
        PostProcess::DrawFullscreenQuad();
        // Where it was seen: nothing behind solid surfaces, through transparent ones what they left (the scene's alpha, Renderer3D::SetSceneBlend)
        EnsureTarget(m_BackgroundShare, m_Width, m_Height, GL_RG8);
        glBindFramebuffer(GL_FRAMEBUFFER, m_BackgroundShare.Framebuffer);
        glViewport(0, 0, (GLsizei)m_Width, (GLsizei)m_Height);
        shader->SetInt("u_Mode", 2);
        shader->SetInt("u_Before", 1);
        BindTexture(0, m_TranslucencyDone ? m_TranslucencyBefore.Texture : GetSceneColorTexture());   // the history has no particles then
        BindTexture(1, GetSceneDepthTexture());
        PostProcess::DrawFullscreenQuad();
        m_BackgroundShareJitterUV = m_JitterNDC * 0.5f;
        m_BackgroundBeforeFrame = m_FrameIndex;
    }

    void PostProcessStack::ApplyDeferredSSR(const RenderCamera& /*camera*/)
    {
        auto shader = PostProcess::GetShader("SSRComposite");
        const uint32_t reflection = m_DeferredSSRTexture;
        m_DeferredSSRTexture = 0;
        if (!Valid(shader) || !reflection || !m_Source)
            return;
        CQ_PROFILE_SAMPLE("Render.PostProcess.SSRComposite", Rendering); CQ_PROFILE_GPU("SSRComposite");
        EnsureTarget(m_SSRComposite, m_Width, m_Height, GL_RGBA16F);
        glBindFramebuffer(GL_FRAMEBUFFER, m_SSRComposite.Framebuffer);
        glViewport(0, 0, m_SSRComposite.Width, m_SSRComposite.Height);
        shader->Bind();
        shader->SetInt("u_Scene", 0);
        shader->SetInt("u_Depth", 1);
        shader->SetInt("u_SSR", 2);
        shader->SetInt("u_GNormal", 3);
        shader->SetMat4("u_InvViewProj", m_DeferredSSRInvViewProj);   // the one the scene combine used (the jittered depth)
        shader->SetFloat3("u_CameraPos", m_DeferredSSRCameraPos);
        shader->SetFloat("u_SSRIntensity", m_DeferredSSRIntensity);
        BindTexture(0, m_Source);
        BindTexture(1, GetSceneDepthTexture());
        BindTexture(2, reflection);
        BindTexture(3, GetSceneNormalTexture());
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses++;
        m_Source = m_SSRComposite.Texture;
    }

    // ------------------------------------------------------------------ Depth of field

    void PostProcessStack::RunDepthOfField(const PostProcessSettings& settings, const RenderCamera& camera)
    {
        auto shader = PostProcess::GetShader("DepthOfField");
        if (!Valid(shader))
            return;
        CQ_PROFILE_SAMPLE("Render.PostProcess.DOF", Rendering); CQ_PROFILE_GPU("Depth of Field");
        const uint32_t halfW = std::max(m_Width / 2, 1u), halfH = std::max(m_Height / 2, 1u);
        EnsureTarget(m_DOFHalf, halfW, halfH, GL_RGBA16F);
        EnsureTarget(m_DOFBlur, halfW, halfH, GL_RGBA16F);
        const uint32_t depth = GetSceneDepthTexture();
        shader->Bind();
        shader->SetInt("u_Source", 0);
        shader->SetInt("u_Blurred", 1);
        shader->SetInt("u_Depth", 2);
        shader->SetFloat("u_Near", camera.NearClip);
        shader->SetFloat("u_Far", camera.FarClip);
        shader->SetFloat("u_FocusDistance", std::max(settings.FocusDistance, 0.01f));
        shader->SetFloat("u_Aperture", std::max(settings.Aperture, 0.5f));
        shader->SetFloat("u_FocalLength", std::max(settings.FocalLength, 1.0f));
        shader->SetFloat("u_MaxBlur", std::max(settings.DOFMaxBlur, 0.0f));
        shader->SetFloat("u_ScreenHeight", (float)m_Height);
        shader->SetInt("u_Orthographic", camera.Orthographic ? 1 : 0);
        BindTexture(2, depth);

        // 1) CoC + downsampling to half resolution
        glBindFramebuffer(GL_FRAMEBUFFER, m_DOFHalf.Framebuffer);
        glViewport(0, 0, halfW, halfH);
        shader->SetInt("u_Mode", 0);
        shader->SetFloat2("u_Texel", glm::vec2(1.0f / (float)m_Width, 1.0f / (float)m_Height));
        BindTexture(0, m_Source);
        PostProcess::DrawFullscreenQuad();
        // 2) Disc gather blur
        glBindFramebuffer(GL_FRAMEBUFFER, m_DOFBlur.Framebuffer);
        shader->SetInt("u_Mode", 1);
        shader->SetFloat2("u_Texel", glm::vec2(1.0f / (float)halfW, 1.0f / (float)halfH));
        BindTexture(0, m_DOFHalf.Texture);
        PostProcess::DrawFullscreenQuad();
        // 3) Composite with the sharp scene by the CoC
        RenderTarget& out = NextHDRTarget();
        glBindFramebuffer(GL_FRAMEBUFFER, out.Framebuffer);
        glViewport(0, 0, out.Width, out.Height);
        shader->SetInt("u_Mode", 2);
        shader->SetFloat2("u_Texel", glm::vec2(1.0f / (float)m_Width, 1.0f / (float)m_Height));
        BindTexture(0, m_Source);
        BindTexture(1, m_DOFBlur.Texture);
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses += 3;
        m_Source = out.Texture;
    }

    // ------------------------------------------------------------------ Motion blur

    void PostProcessStack::RunMotionBlur(const PostProcessSettings& settings, const RenderCamera& camera)
    {
        auto shader = PostProcess::GetShader("MotionBlur");
        if (!Valid(shader) || !m_HasPrevViewProj || settings.MotionBlurIntensity <= 0.0f)
            return;
        CQ_PROFILE_SAMPLE("Render.PostProcess.MotionBlur", Rendering); CQ_PROFILE_GPU("Motion Blur");
        RenderTarget& out = NextHDRTarget();
        glBindFramebuffer(GL_FRAMEBUFFER, out.Framebuffer);
        glViewport(0, 0, out.Width, out.Height);
        shader->Bind();
        shader->SetInt("u_Source", 0);
        shader->SetInt("u_Depth", 1);
        shader->SetMat4("u_InvViewProj", glm::inverse(JitteredProjection(camera) * camera.View));
        shader->SetMat4("u_PrevViewProj", m_PrevViewProj);
        shader->SetFloat("u_Intensity", std::clamp(settings.MotionBlurIntensity, 0.0f, 2.0f));
        shader->SetFloat("u_MaxPixels", std::max(settings.MotionBlurMax, 1.0f) * (float)m_Height / 1080.0f);
        shader->SetFloat2("u_Texel", glm::vec2(1.0f / (float)m_Width, 1.0f / (float)m_Height));
        BindTexture(0, m_Source);
        BindTexture(1, GetSceneDepthTexture());
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses++;
        m_Source = out.Texture;
    }

    // ------------------------------------------------------------------ Auto exposure

    void PostProcessStack::RunAutoExposure(const PostProcessSettings& settings, float deltaTime)
    {
        auto shader = PostProcess::GetShader("AutoExposure");
        if (!Valid(shader))
            return;
        CQ_PROFILE_SAMPLE("Render.PostProcess.AutoExposure", Rendering);
        const int lumSize = 128;
        const int lumMips = 8;   // 128 -> 1
        if (!m_LumTexture)
        {
            glGenTextures(1, &m_LumTexture);
            glBindTexture(GL_TEXTURE_2D, m_LumTexture);
            glTexStorage2D(GL_TEXTURE_2D, lumMips, GL_RG32F, lumSize, lumSize);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            glGenFramebuffers(1, &m_LumFramebuffer);
            glBindFramebuffer(GL_FRAMEBUFFER, m_LumFramebuffer);
            glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_LumTexture, 0);
        }
        EnsureTarget(m_Adapt[0], 1, 1, GL_R32F);
        EnsureTarget(m_Adapt[1], 1, 1, GL_R32F);

        shader->Bind();
        shader->SetInt("u_Source", 0);
        shader->SetInt("u_Previous", 1);
        // 1) Log luminance (128x128) + averaging with the mip chain
        glBindFramebuffer(GL_FRAMEBUFFER, m_LumFramebuffer);
        glViewport(0, 0, lumSize, lumSize);
        shader->SetInt("u_Mode", 0);
        BindTexture(0, m_Source);
        PostProcess::DrawFullscreenQuad();
        glBindTexture(GL_TEXTURE_2D, m_LumTexture);
        glGenerateMipmap(GL_TEXTURE_2D);
        // 2) Adaptation over time (1x1, from the previous value)
        const int next = 1 - m_AdaptIndex;
        glBindFramebuffer(GL_FRAMEBUFFER, m_Adapt[next].Framebuffer);
        glViewport(0, 0, 1, 1);
        shader->SetInt("u_Mode", 1);
        shader->SetFloat("u_MaxLod", (float)(lumMips - 1));
        shader->SetFloat("u_DeltaTime", deltaTime);
        shader->SetFloat("u_SpeedUp", settings.AutoExposureSpeedUp);
        shader->SetFloat("u_SpeedDown", settings.AutoExposureSpeedDown);
        shader->SetInt("u_Reset", m_AdaptValid ? 0 : 1);
        BindTexture(0, m_LumTexture);
        BindTexture(1, m_Adapt[m_AdaptIndex].Texture);
        PostProcess::DrawFullscreenQuad();
        Renderer::GetStats().PostProcessPasses += 2;
        m_AdaptIndex = next;
        m_AdaptValid = true;
        m_UseAutoExposure = true;
    }
}
