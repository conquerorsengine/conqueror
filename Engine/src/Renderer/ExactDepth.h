#pragma once

#include "Core/Base/Base.h"
#include <glm/glm.hpp>
#include <cstdint>
#include <vector>

namespace Conqueror
{
    // One recorded draw behind the exact depth: its signature (mesh, transform, culling, alpha clip, instances, bones) and the world box it stays in (Extents.x < 0: not known)
    struct ExactDepthDraw
    {
        uint64_t Signature = 0;
        glm::vec3 Center{ 0.0f }, Extents{ -1.0f };
    };
    // The view's recorded draws in order, and the signature of all of them (Renderer3D::GetGeometryDepthSignature). 0: they change without a sign of it (wind, blend shapes) or there are none
    uint64_t GetExactDepthDraws(const void* view, std::vector<ExactDepthDraw>* draws);
    // The uv rectangle a world box covers (minx, miny, maxx, maxy). False: nothing of it is on the screen
    bool ExactDepthScreenRect(const glm::mat4& viewProj, const glm::vec3& center, const glm::vec3& extents, glm::vec4& rect);

    // 355 / 334: exact, unjittered depth of a view at output resolution. The view's recorded opaque draws (Renderer3D::RenderGeometryDepth)
    // are rendered again at Factor() x the output resolution per axis (Factor()^2 samples per output pixel at known positions; the editor grid
    // uses 3 x 3, TAAU 4 x 4: with 3 x 3 the share of a 1-2 pixel sky sliver's edge rows was off by up to a third, 334; sample s
    // of pixel p is texel p * Factor() + (s % Factor(), s / Factor()) of DepthTexture(), centred at (sub + 0.5) / Factor() inside the pixel).
    // RangeTexture() (RG32F) holds, per output pixel, the nearest and farthest view distance (eye depth) of its samples (1e30: sky /
    // nothing), ShareTexture() (R32F) the share of the samples on the nearest surface. WideTexture() (RG32F, only when Render was asked
    // for it) holds the nearest / farthest of RangeTexture() over the (2 r + 1) x (2 r + 1) output pixels around each pixel.
    // The editor grid finds how much of a pixel the scene hides from it; TAAU tells a thin surface its internal samples missed this frame
    // (a sky sliver under a bridge, the gap between two cubes) from a surface that is really gone.
    // A multisample depth was tried first: the sample positions the driver reported (glGetMultisamplefv) did not match the order of the
    // samples in the texture (radeonsi), and are not reliable on other drivers either.
    class CQ_API ExactDepth
    {
    public:
        explicit ExactDepth(int factor = 3) : m_Factor(factor < 2 ? 2 : (factor > 4 ? 4 : factor)) {}
        ~ExactDepth();
        ExactDepth(const ExactDepth&) = delete;
        ExactDepth& operator=(const ExactDepth&) = delete;

        // Renders the view's recorded draws with viewProj (unjittered) and resolves the per-pixel range; projection gives the eye-depth
        // conversion. Returns false (and the textures keep no valid data) if the view recorded nothing, the targets cannot be created
        // (size limit) or the view is in wireframe. Saves and restores the GL state it touches. wide: also fill WideTexture()
        // (the nearest / farthest over the 5x5 pixels around each). withRange false: only DepthTexture() (the editor grid finds the range itself, and only where a line needs it)
        // only: the output pixels asked for (x, y, width, height); the depth of the others stays "nothing there"
        // draws (GetExactDepthDraws, only while the camera stands): if this object already holds the picture of the same camera, only the rectangles of the draws that differ from
        // the ones it was made of are drawn again; everything else in the textures is still right
        bool Render(const void* view, const glm::mat4& viewProj, const glm::mat4& projection, uint32_t width, uint32_t height,
                    bool wide = false, bool withRange = true, const glm::ivec4* only = nullptr, const std::vector<ExactDepthDraw>* draws = nullptr);
        // RangeTexture() / ShareTexture() of the depth Render left (for a caller that asked for the depth alone)
        bool RenderRange(const glm::mat4& projection, bool wide = false);
        void Release();

        uint32_t DepthTexture() const { return m_Depth; }
        uint32_t RangeTexture() const { return m_Range; }
        uint32_t ShareTexture() const { return m_Share; }
        uint32_t WideTexture() const { return m_Wide; }
        uint32_t Width() const { return m_Width; }
        uint32_t Height() const { return m_Height; }
        int Factor() const { return m_Factor; }
        // Shared GL objects (the range resolve program); Renderer::Shutdown calls this while the context is still current
        static void ShutdownShared();
        // (2,2) and (3,2) elements of the projection: eye depth = y / (z_ndc + x)
        static glm::vec2 ProjZ(const glm::mat4& projection) { return glm::vec2(projection[2][2], projection[3][2]); }

    private:
        bool EnsureTargets(uint32_t width, uint32_t height);
        bool EnsureRangeTargets(bool wide);
        // rects: only these output pixels (x, y, width, height); null: all of them
        void DrawRange(const glm::mat4& projection, bool wide, const std::vector<glm::ivec4>* rects = nullptr);
        // Where the picture this object holds differs from one made of these draws. False: not known, or most of the picture
        bool ChangedRects(const std::vector<ExactDepthDraw>& draws, const glm::mat4& viewProj, std::vector<glm::ivec4>& rects) const;

        int m_Factor = 3;
        uint32_t m_Depth = 0, m_DepthFramebuffer = 0;
        uint32_t m_Range = 0, m_RangeFramebuffer = 0, m_Share = 0;
        uint32_t m_Wide = 0, m_WideFramebuffer = 0;
        uint32_t m_Width = 0, m_Height = 0;
        bool m_Failed = false;
        // What the textures were made of; m_DrawsKnown false: not to be continued (another size, only a part was drawn, no list was given)
        std::vector<ExactDepthDraw> m_Draws;
        glm::mat4 m_DrawnViewProj{ 1.0f }, m_DrawnProjection{ 1.0f };
        bool m_DrawsKnown = false;
    };
}
