#include "EditorGrid.h"
#include "Renderer/RHI/Shader.h"
#include "Renderer/Utilities/Renderer3D/Renderer3D.h"
#include "Renderer/Renderer.h"
#include "Renderer/DrawBufferGuard.h"
#include "Renderer/PostProcess.h"
#include "Renderer/ExactDepth.h"
#include "Core/Profiling/FrameProfiler.h"

#include <glad/glad.h>
#include <cmath>
#include <algorithm>
#include <unordered_map>
#include <memory>

namespace Conqueror
{
    namespace
    {
        std::shared_ptr<Shader> s_GridShader;       // drawn into the scene, depth tested by the GPU
        std::shared_ptr<Shader> s_CompositeShader;  // over the final image (RenderDeferred), the depth compared in the shader
        uint32_t s_EmptyVAO = 0;
        bool s_LoadFailed = false;

        // The 3D grid deferred to be drawn over the final image (DeferToComposite -> RenderDeferred, in the same frame of the same
        // view)
        struct DeferredGrid
        {
            bool Pending = false;
            RenderCamera Camera;            // unjittered
            glm::vec2 JitterNDC{ 0.0f };    // this frame's subpixel jitter (at the scene resolution, NDC)
            bool SampleSpread = false;      // scene MSAA: the resolved depth is not at the pixel centre but at sample 0
        };
        DeferredGrid s_Deferred;
        uint32_t s_BelowTexture = 0;        // a copy of the final image (the grid is blended over it in linear space)
        uint32_t s_BelowWidth = 0, s_BelowHeight = 0;
        uint32_t s_BelowSource = 0;         // the final image it was copied from and the part that was (GetLastBelowTexture copies the rest)
        glm::ivec4 s_BelowRect{ 0 };
        // The exact depth of the last composite and its projection: GetLastExactRange (an automation measure) finds the range from it
        ExactDepth* s_LastExact = nullptr;
        glm::mat4 s_LastExactProjection{ 1.0f };

        // The accumulated coverage per view (keyed by the final image's texture): two textures, swapped every frame
        struct CoverageHistory
        {
            uint32_t Texture[2] = { 0, 0 };
            uint32_t Framebuffer[2] = { 0, 0 };   // attachment 0: the final image, attachment 1: Texture[i]
            uint32_t Width = 0, Height = 0;
            int Write = 0;
            bool Valid = false;
            glm::mat4 PrevViewProj{ 1.0f };
            uint64_t LastFrame = 0;
            // 355: the view's exact depth (ExactDepth: the opaque draws are redrawn without jitter, at 3 times the output
            // resolution)
            std::unique_ptr<ExactDepth> Exact;
            uint32_t ExactFrame = 0;   // the position in the subpixel offset sequence while still
            uint32_t MovingFrame = 0;  // the same while the camera moves (three positions in turn)
        };
        std::unordered_map<uint32_t, CoverageHistory> s_Coverage;
        uint64_t s_CompositeFrame = 0;

        void DestroyHistory(CoverageHistory& h)
        {
            if (s_LastExact == h.Exact.get())
                s_LastExact = nullptr;
            glDeleteFramebuffers(2, h.Framebuffer);
            glDeleteTextures(2, h.Texture);
            h = CoverageHistory{};
        }

        // The distance where the grid has faded out (GridFragment.glsl: fadeEnd)
        float FadeEnd(const RenderCamera& camera)
        {
            const float set = EditorGrid::Settings().FadeDistance;
            return set > 0.0f ? set : std::max(150.0f, std::abs(camera.Position.y) * 80.0f);
        }

        // The part of the image (x, y, width, height) the grid can be in. invW: 1 / distance of the ground plane as a linear function of the place on the
        // screen (u_PlaneInvW). It is negative above the horizon, and smaller than 1 / fadeEnd only beyond the grid's end: along the view direction a point
        // is never farther away than along its own ray
        glm::ivec4 VisiblePart(const glm::vec3& invW, float fadeEnd, uint32_t width, uint32_t height)
        {
            const glm::ivec2 size((int)width, (int)height);
            if (invW == glm::vec3(0.0f))   // the camera lies in the plane
                return glm::ivec4(0, 0, size);
            glm::ivec2 from(0), to = size;
            for (int i = 0; i < 2; ++i)
            {
                // Along this axis, with the other one where the value is largest: slope * ndc + rest > 0
                const double slope = invW[i], rest = (double)invW.z + std::abs((double)invW[1 - i]) - 0.999 / (double)fadeEnd;
                if (std::abs(slope) + rest <= 0.0)
                    return glm::ivec4(0);
                if (std::abs(slope) < 1e-9)
                    continue;
                const double pixel = std::clamp((-rest / slope * 0.5 + 0.5) * size[i], -8.0, size[i] + 8.0);
                if (slope > 0.0)
                    from[i] = std::max((int)std::floor(pixel) - 2, 0);
                else
                    to[i] = std::min((int)std::ceil(pixel) + 2, size[i]);
            }
            return to.x > from.x && to.y > from.y ? glm::ivec4(from, to - from) : glm::ivec4(0);
        }

        bool EnsureShader()
        {
            if (s_LoadFailed)
                return false;
            if (!s_GridShader)
            {
                s_GridShader = Shader::Create("Engine/src/Shaders/Editor/Grid.cqsh");
                s_CompositeShader = Shader::Create("Engine/src/Shaders/Editor/GridComposite.cqsh");
                if (!s_GridShader || !s_GridShader->IsValid() || !s_CompositeShader || !s_CompositeShader->IsValid())
                {
                    s_LoadFailed = true;
                    return false;
                }
                glGenVertexArrays(1, &s_EmptyVAO);
                // The exact depth sampler in its own unit (it is not bound while there is no exact depth)
                s_CompositeShader->Bind();
                s_CompositeShader->SetInt("u_ExactDepth", 4);
            }
            return true;
        }

        // Shared settings (the grid itself, LOD, colours, the depth margin). viewProj: the view-projection the grid
        // is drawn with
        void SetCommonUniforms(Shader& shader, const RenderCamera& camera, const glm::mat4& viewProj, bool plane2D, bool linearOutput, bool background)
        {
            const auto& settings = EditorGrid::Settings();
            shader.SetMat4("u_InvViewProjection", glm::inverse(viewProj));
            shader.SetMat4("u_ViewProjection", viewProj);
            shader.SetFloat3("u_CameraPos", camera.Position);
            shader.SetInt("u_Plane", plane2D ? 1 : 0);
            shader.SetFloat("u_BaseSize", glm::max(settings.BaseSize, 0.001f));
            shader.SetFloat("u_Opacity", settings.Opacity);
            shader.SetFloat("u_FadeDistance", settings.FadeDistance);
            shader.SetInt("u_LinearOutput", linearOutput ? 1 : 0);
            shader.SetInt("u_Orthographic", camera.Orthographic ? 1 : 0);
            shader.SetFloat3("u_MinorColor", settings.MinorColor);
            shader.SetFloat3("u_MajorColor", settings.MajorColor);
            shader.SetInt("u_Background", background ? 1 : 0);
            // The distance error of the depth quantisation: ~d² / (near · 2^22) in perspective, (far - near) / 2^22 in
            // orthographic (24-bit / float depth + an interpolation margin); the pull-forward margin is kept larger than
            // this
            const float steps = 4194304.0f;
            const float nearClip = glm::max(camera.NearClip, 1e-4f);
            shader.SetFloat("u_DepthErrorQuad", camera.Orthographic ? 0.0f : 1.0f / (nearClip * steps));
            shader.SetFloat("u_DepthErrorConst", camera.Orthographic ? glm::max(camera.FarClip - camera.NearClip, 0.0f) / steps : 0.0f);
        }
    }

    EditorGridSettings& EditorGrid::Settings()
    {
        static EditorGridSettings settings;
        return settings;
    }

    void EditorGrid::Render(const RenderCamera& camera, bool plane2D, bool linearOutput, bool background)
    {
        const auto& settings = Settings();
        if (!settings.Visible || !EnsureShader())
            return;

        // TAA: the scene was drawn with a subpixel-jittered projection this frame; the grid is drawn with the same one.
        // Otherwise at low angles a half-pixel difference becomes centimetres of depth difference on the ground, and in
        // some frames the whole grid stays behind the ground (the grid appears and disappears)
        glm::mat4 projection = camera.Projection;
        glm::vec2 jitter;
        if (PostProcessStack::GetCurrentJitter(jitter))
            for (int c = 0; c < 4; ++c)
            {
                projection[c][0] += jitter.x * projection[c][3];
                projection[c][1] += jitter.y * projection[c][3];
            }
        const glm::mat4 viewProj = projection * camera.View;

        GLboolean blend = glIsEnabled(GL_BLEND);
        GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
        GLboolean cull = glIsEnabled(GL_CULL_FACE);
        GLboolean depthMask = GL_TRUE;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);

        GLint depthFunc = GL_LESS;
        glGetIntegerv(GL_DEPTH_FUNC, &depthFunc);

        // The depth test is done per sample (MSAA): object edges stay clean. The shader resolves the equal-depth
        // fight with the ground (the grid is pulled toward the camera by a very small margin)
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glEnable(GL_DEPTH_TEST);
        glDepthFunc(GL_LEQUAL);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);

        s_GridShader->Bind();
        SetCommonUniforms(*s_GridShader, camera, viewProj, plane2D, linearOutput, background);
        // 297: without a per-sample depth test (MSAA) the grid is tested with the pixel's own depth, no slope margin
        // is needed
        s_GridShader->SetInt("u_SampleSpread", PostProcessStack::GetCurrentSamples() > 1 ? 1 : 0);
        // So the shader's output 1 (the composite coverage) does not write into the scene target's
        // attachment 1
        GLboolean mask1[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };
        glGetBooleani_v(GL_COLOR_WRITEMASK, 1, mask1);
        glColorMaski(1, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
        {
            DrawBufferGuard writtenOnly(0x3);   // the grid shader's outputs 0 (colour) and 1 (composite coverage); not the normal / albedo ... attachments
            glBindVertexArray(s_EmptyVAO);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindVertexArray(0);
        }
        Renderer::GetStats().DrawCalls++;
        glColorMaski(1, mask1[0], mask1[1], mask1[2], mask1[3]);

        glDepthMask(depthMask);
        glDepthFunc(depthFunc);
        if (!blend) glDisable(GL_BLEND);
        if (!depthTest) glDisable(GL_DEPTH_TEST);
        if (cull) glEnable(GL_CULL_FACE);
    }

    bool EditorGrid::DeferToComposite(const RenderCamera& camera)
    {
        s_Deferred.Pending = false;
        if (!Settings().Visible || camera.Orthographic || !PostProcessStack::WantsMotionData())
            return false;
        glm::vec2 jitter(0.0f);
        if (!PostProcessStack::GetCurrentJitter(jitter))
            jitter = glm::vec2(0.0f);
        s_Deferred.Pending = true;
        s_Deferred.Camera = camera;
        s_Deferred.JitterNDC = jitter;
        s_Deferred.SampleSpread = PostProcessStack::GetCurrentSamples() > 1;
        return true;
    }

    // 273b: going through TAA, the grid was reprojected with the motion of the photo / object in front of it while the camera orbited in the
    // Viewport (right click): since the line slid relative to that surface it stayed in the wrong place in the history, and the history kept at
    // 96 % did not show the new line; faint lines disappeared along the motion and some looked broken (it cleared up when stopping). Like
    // Unity's Scene grid and Unreal's editor primitives, the grid is now drawn after anti-aliasing and tone mapping; it has its own line
    // anti-aliasing (Golus "pristine grid"), so it does not need TAA. Whether it stays in front of / behind objects is found sample by sample
    // from the scene depth with the scene's jitter this frame (as before); the blend is in linear space (the same as before in the range where
    // tone mapping is off)
    bool EditorGrid::RenderDeferred(uint32_t colorTexture, uint32_t width, uint32_t height, uint32_t sceneDepth, uint32_t objectVelocity,
                                    const void* view)
    {
        if (!s_Deferred.Pending)
            return false;
        s_Deferred.Pending = false;
        if (!colorTexture || !sceneDepth || width == 0 || height == 0 || !EnsureShader())
            return false;

        if (!s_BelowTexture || s_BelowWidth != width || s_BelowHeight != height)
        {
            if (s_BelowTexture)
                glDeleteTextures(1, &s_BelowTexture);
            glCreateTextures(GL_TEXTURE_2D, 1, &s_BelowTexture);
            glTextureStorage2D(s_BelowTexture, 1, GL_RGBA8, (GLsizei)width, (GLsizei)height);
            glTextureParameteri(s_BelowTexture, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
            glTextureParameteri(s_BelowTexture, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            s_BelowWidth = width;
            s_BelowHeight = height;
        }
        const RenderCamera& camera = s_Deferred.Camera;
        const glm::mat4 viewProj = camera.Projection * camera.View;
        // The plane y = 0 seen by the camera: (x, z, 1) / w is a linear function of the place on the screen, its last row is 1 / w (GridFragment.glsl)
        const glm::dmat3 plane(glm::dvec3(viewProj[0][0], viewProj[0][1], viewProj[0][3]), glm::dvec3(viewProj[2][0], viewProj[2][1], viewProj[2][3]),
                               glm::dvec3(viewProj[3][0], viewProj[3][1], viewProj[3][3]));
        const glm::dmat3 onPlane = std::abs(glm::determinant(plane)) > 1e-12 ? glm::inverse(plane) : glm::dmat3(0.0);
        const glm::vec3 planeInvW((float)onPlane[0][2], (float)onPlane[1][2], (float)onPlane[2][2]);
        // Every pass below works in this part of the image only
        const glm::ivec4 part = VisiblePart(planeInvW, FadeEnd(camera), width, height);
        const bool somewhere = part.z > 0;
        if (somewhere)
            glCopyImageSubData(colorTexture, GL_TEXTURE_2D, 0, part.x, part.y, 0, s_BelowTexture, GL_TEXTURE_2D, 0, part.x, part.y, 0, part.z, part.w, 1);
        s_BelowSource = colorTexture;
        s_BelowRect = part;

        // The coverage history (per view). Those of unused views (a closed / resized Viewport) are dropped
        ++s_CompositeFrame;
        for (auto it = s_Coverage.begin(); it != s_Coverage.end();)
        {
            if (it->first != colorTexture && s_CompositeFrame - it->second.LastFrame > 120)
            {
                DestroyHistory(it->second);
                it = s_Coverage.erase(it);
            }
            else
                ++it;
        }
        CoverageHistory& h = s_Coverage[colorTexture];
        h.LastFrame = s_CompositeFrame;
        if (!h.Texture[0] || h.Width != width || h.Height != height)
        {
            DestroyHistory(h);
            h.LastFrame = s_CompositeFrame;
            glCreateTextures(GL_TEXTURE_2D, 2, h.Texture);
            glCreateFramebuffers(2, h.Framebuffer);
            const GLenum buffers[2] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1 };
            for (int i = 0; i < 2; ++i)
            {
                // r: the accumulated coverage, g: the sample count in the pixel's history (the cumulative mean while
                // the camera is still)
                glTextureStorage2D(h.Texture[i], 1, GL_RG16F, (GLsizei)width, (GLsizei)height);
                glTextureParameteri(h.Texture[i], GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                glTextureParameteri(h.Texture[i], GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                glTextureParameteri(h.Texture[i], GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                glTextureParameteri(h.Texture[i], GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                glNamedFramebufferTexture(h.Framebuffer[i], GL_COLOR_ATTACHMENT1, h.Texture[i], 0);
                glNamedFramebufferDrawBuffers(h.Framebuffer[i], 2, buffers);
            }
            h.Width = width;
            h.Height = height;
            h.Valid = false;
        }
        // The final image's texture is rebound every frame: when the Viewport rebuilds its framebuffer the texture may be
        // recreated with the same name, the old binding stayed on the deleted texture, and the grid was drawn into an
        // invisible texture
        glNamedFramebufferTexture(h.Framebuffer[h.Write], GL_COLOR_ATTACHMENT0, colorTexture, 0);
        const int write = h.Write, read = 1 - h.Write;
        const float cleared[2] = { 0.0f, 0.0f };   // no line there (GridFragment.glsl writes only where one is)
        glClearTexImage(h.Texture[write], 0, GL_RG, GL_FLOAT, cleared);

        // A longer accumulation if the camera does not move (16 jitter positions); short while turning / walking (the edge
        // settles into its new place fast)
        bool still = h.Valid;
        for (int c = 0; c < 4 && still; ++c)
            for (int r = 0; r < 4; ++r)
                if (std::abs(viewProj[c][r] - h.PrevViewProj[c][r]) > 1e-6f * std::max(1.0f, std::abs(viewProj[c][r])))
                {
                    still = false;
                    break;
                }

        GLint prevDraw = 0;
        glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevDraw);
        GLboolean blend = glIsEnabled(GL_BLEND);
        GLboolean depthTest = glIsEnabled(GL_DEPTH_TEST);
        GLboolean cull = glIsEnabled(GL_CULL_FACE);
        GLboolean depthMask = GL_TRUE;
        glGetBooleanv(GL_DEPTH_WRITEMASK, &depthMask);

        // 355: the share of the grid behind the objects is found exactly by redrawing this frame's opaque draws of the scene without jitter at 3 times
        // the output resolution (9 samples per pixel). The scene depth was at the internal resolution and jittered: the share was accumulated over
        // frames and the history was clipped by the neighbourhood. Since a gap thinner than a pixel between cubes was not sampled at all in some frames
        // of the jitter, the axis line blinked (337 / 353); the flicker counter added to hold it also skipped the clipping while the camera moved fast
        // and carried the old "open" share onto the cubes: pieces of grid lines and pink dots on top of the cubes (355). While moving the share is this
        // frame's exact depth (no history, no trail). While still the exact depth is drawn shifted within the subsample range every frame (Halton 2, 3)
        // and the share is accumulated: with 9 fixed samples the grid's coverage along an object's edge stayed stepped (the wall's top edge 0.148 ->
        // 0.181). In a pixel with an unrecorded draw (a billboard, an alpha-tested instance, a graph-clipped material) the grid is found from the scene
        // depth as before (the shader compares the two depths)
        bool exact = false;
        glm::vec2 exactJitter(0.0f);   // the exact depth's sample offset (in output pixels)
        int exactRadius = 1;           // the surroundings compared with the scene's depth (output pixels)
        if (view && somewhere)
        {
            if (!h.Exact)
                h.Exact = std::make_unique<ExactDepth>();
            glm::mat4 exactViewProj = viewProj;
            {
                const float cell = 1.0f / (float)h.Exact->Factor();   // the distance between two samples (output pixels)
                if (still)
                {
                    const auto halton = [](uint32_t i, uint32_t b) {
                        float f = 1.0f, r = 0.0f;
                        for (; i > 0; i /= b)
                        {
                            f /= (float)b;
                            r += f * (float)(i % b);
                        }
                        return r;
                    };
                    const uint32_t k = (h.ExactFrame++ % 16u) + 1u;
                    // Inside the subsample cell (-0.5..0.5) / Factor pixels
                    exactJitter = glm::vec2(halton(k, 2) - 0.5f, halton(k, 3) - 0.5f) * cell;
                }
                else
                {
                    // While the camera moves: thirds of the cell in turn, so that three frames together look at nine columns and nine rows of the pixel. A gap between two
                    // cubes wider than a ninth of a pixel is then hit at least once in three frames, and the shader's short history (ExactFollow) is enough to keep
                    // the axis line behind it from coming and going
                    static constexpr float kThird[3][2] = { { -1.0f, 0.0f }, { 0.0f, 1.0f }, { 1.0f, -1.0f } };
                    const float* third = kThird[h.MovingFrame++ % 3u];
                    exactJitter = glm::vec2(third[0], third[1]) * (cell / 3.0f);
                    h.ExactFrame = 0;
                }
                glm::mat4 projection = camera.Projection;
                const glm::vec2 ndc(2.0f * exactJitter.x / (float)width, 2.0f * exactJitter.y / (float)height);
                for (int c = 0; c < 4; ++c)
                {
                    projection[c][0] += ndc.x * projection[c][3];
                    projection[c][1] += ndc.y * projection[c][3];
                }
                exactViewProj = projection * camera.View;
            }
            // GridFragment.glsl ExactMatchesScene: the 1.5-internal-pixel surroundings of the scene's jittered depth (rounded up in output pixels);
            // the nearest / farthest exact distance in that neighbourhood
            const uint32_t sceneW = std::max(static_cast<const PostProcessStack*>(view)->GetWidth(), 1u);
            exactRadius = std::clamp((int)std::ceil(1.5f * (float)width / (float)sceneW), 1, 5);
            // Liste 4 item 2: the range pass (every pixel's 9 samples, then its neighbours') took 4.7 ms on an Intel HD 620. The grid shader finds the
            // range itself now, only where a line is drawn and only as far as the comparison needs it
            // (the pixels around a pixel are compared too)
            const glm::ivec2 from = glm::max(glm::ivec2(part) - exactRadius - 1, glm::ivec2(0));
            const glm::ivec4 around(from, glm::min(glm::ivec2(part.x + part.z, part.y + part.w) + exactRadius + 1, glm::ivec2(width, height)) - from);
            exact = h.Exact->Render(view, exactViewProj, camera.Projection, width, height, false, false, &around);
        }
        s_LastExact = exact ? h.Exact.get() : nullptr;
        s_LastExactProjection = camera.Projection;

        glDisable(GL_BLEND);
        glDisable(GL_DEPTH_TEST);
        glDepthMask(GL_FALSE);
        glDisable(GL_CULL_FACE);
        // Its own framebuffer: attachment 0 the final image, attachment 1 the coverage (the Viewport's object
        // ID attachment is not touched)
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, h.Framebuffer[write]);
        glViewport(0, 0, (GLsizei)width, (GLsizei)height);

        CQ_PROFILE_GPU("Grid Composite");
        s_CompositeShader->Bind();
        SetCommonUniforms(*s_CompositeShader, camera, viewProj, false, true, false);
        s_CompositeShader->SetFloat2("u_JitterNDC", s_Deferred.JitterNDC);
        s_CompositeShader->SetInt("u_SampleSpread", s_Deferred.SampleSpread ? 1 : 0);
        s_CompositeShader->SetFloat2("u_OutputSize", glm::vec2((float)width, (float)height));
        s_CompositeShader->SetMat4("u_PrevViewProjection", h.PrevViewProj);
        s_CompositeShader->SetInt("u_CoverageHistoryValid", h.Valid ? 1 : 0);
        // While still the history is clipped only from above, a reset pixel settles with the mean of its own samples (GridFragment.glsl; the
        // sample count in the texture's g channel)
        s_CompositeShader->SetInt("u_CoverageStill", still ? 1 : 0);
        s_CompositeShader->SetFloat("u_CoverageFeedback", 0.85f);
        s_CompositeShader->SetInt("u_LoopOne", 1);
        glBindTextureUnit(0, sceneDepth);
        glBindTextureUnit(1, s_BelowTexture);
        glBindTextureUnit(2, h.Texture[read]);
        glBindTextureUnit(3, objectVelocity);
        s_CompositeShader->SetInt("u_SceneDepth", 0);
        s_CompositeShader->SetInt("u_Below", 1);
        s_CompositeShader->SetInt("u_CoverageHistory", 2);
        s_CompositeShader->SetInt("u_ObjectVelocity", 3);
        // Nothing drawn into the velocity buffer in this frame (an editor scene at rest): its nine reads per pixel are left out
        static std::vector<glm::vec4> s_Moved;
        const bool nothingMoved = view && Renderer3D::GetVelocityRects(view, s_Moved) && s_Moved.empty();
        s_CompositeShader->SetInt("u_HasObjectVelocity", objectVelocity && !nothingMoved ? 1 : 0);
        s_CompositeShader->SetFloat3("u_PlaneInvW", planeInvW);
        s_CompositeShader->SetFloat2("u_ProjZ", ExactDepth::ProjZ(camera.Projection));
        s_CompositeShader->SetInt("u_HasExact", exact ? 1 : 0);
        if (exact)
        {
            glBindTextureUnit(4, h.Exact->DepthTexture());
            s_CompositeShader->SetInt("u_ExactDepth", 4);
            s_CompositeShader->SetInt("u_ExactRadius", exactRadius);
            s_CompositeShader->SetInt("u_ExactFactor", h.Exact->Factor());
            s_CompositeShader->SetFloat2("u_ExactJitter", exactJitter);
        }
        if (somewhere)
        {
            DrawBufferGuard writtenOnly(0x3);
            const GLboolean scissor = glIsEnabled(GL_SCISSOR_TEST);
            GLint box[4] = { 0, 0, 0, 0 };
            glGetIntegerv(GL_SCISSOR_BOX, box);
            glEnable(GL_SCISSOR_TEST);
            glScissor(part.x, part.y, part.z, part.w);
            glBindVertexArray(s_EmptyVAO);
            glDrawArrays(GL_TRIANGLES, 0, 3);
            glBindVertexArray(0);
            glScissor(box[0], box[1], box[2], box[3]);
            if (!scissor)
                glDisable(GL_SCISSOR_TEST);
            Renderer::GetStats().DrawCalls++;
        }
        if (exact)
        {
            glBindTextureUnit(4, 0);
        }

        h.PrevViewProj = viewProj;
        h.Valid = true;
        h.Write = read;

        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)prevDraw);
        glDepthMask(depthMask);
        if (blend) glEnable(GL_BLEND);
        if (depthTest) glEnable(GL_DEPTH_TEST);
        if (cull) glEnable(GL_CULL_FACE);
        return true;
    }

    uint32_t EditorGrid::GetLastBelowTexture(uint32_t& width, uint32_t& height)
    {
        width = s_BelowWidth;
        height = s_BelowHeight;
        // Around the part the grid can be in the final image still is what lies below it
        if (s_BelowTexture && s_BelowSource)
        {
            const auto copy = [](int x, int y, int w, int h) {
                if (w > 0 && h > 0)
                    glCopyImageSubData(s_BelowSource, GL_TEXTURE_2D, 0, x, y, 0, s_BelowTexture, GL_TEXTURE_2D, 0, x, y, 0, w, h, 1);
            };
            const glm::ivec4 r = s_BelowRect;
            const int w = (int)s_BelowWidth, h = (int)s_BelowHeight;
            copy(0, 0, w, r.y);
            copy(0, r.y + r.w, w, h - r.y - r.w);
            copy(0, r.y, r.x, r.w);
            copy(r.x + r.z, r.y, w - r.x - r.z, r.w);
            s_BelowSource = 0;
        }
        return s_BelowTexture;
    }

    uint32_t EditorGrid::GetLastExactRange()
    {
        return s_LastExact && s_LastExact->RenderRange(s_LastExactProjection) ? s_LastExact->RangeTexture() : 0;
    }

    void EditorGrid::Shutdown()
    {
        s_Deferred.Pending = false;
        s_LastExact = nullptr;
        for (auto& [key, h] : s_Coverage)
            DestroyHistory(h);
        s_Coverage.clear();
        if (s_BelowTexture)
        {
            glDeleteTextures(1, &s_BelowTexture);
            s_BelowTexture = 0;
            s_BelowWidth = s_BelowHeight = 0;
        }
        s_GridShader.reset();
        s_CompositeShader.reset();
        if (s_EmptyVAO)
        {
            glDeleteVertexArrays(1, &s_EmptyVAO);
            s_EmptyVAO = 0;
        }
    }
}
