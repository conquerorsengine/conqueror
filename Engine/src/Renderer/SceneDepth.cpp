#include "SceneDepth.h"
#include "Renderer/GraphicsAPIs/OpenGL/GLProfile.h"
#include "Renderer/RHI/RendererAPI.h"
#include "Renderer/TextureSlots.h"

#include <glad/glad.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <regex>
#include <unordered_set>

namespace Conqueror
{
    namespace
    {
        bool s_Installed = false, s_Reversed = false;
        bool s_LayerClipsToOne = false;   // a translation layer: its clip space always goes from 0 to 1
        bool s_Active = false;            // a marked framebuffer is the draw target
        std::unordered_set<GLuint> s_Marked;

        // What the callers asked for
        GLenum s_Func = GL_LESS;
        GLfloat s_Clear = 1.0f, s_OffsetFactor = 0.0f, s_OffsetUnits = 0.0f;

        PFNGLBINDFRAMEBUFFERPROC r_BindFramebuffer = nullptr;
        PFNGLDELETEFRAMEBUFFERSPROC r_DeleteFramebuffers = nullptr;
        PFNGLDEPTHFUNCPROC r_DepthFunc = nullptr;
        PFNGLGETINTEGERVPROC r_GetIntegerv = nullptr;
        PFNGLCLEARDEPTHFPROC r_ClearDepthf = nullptr;
        PFNGLCLEARDEPTHPROC r_ClearDepth = nullptr;
        PFNGLPOLYGONOFFSETPROC r_PolygonOffset = nullptr;
        PFNGLCLEARBUFFERFVPROC r_ClearBufferfv = nullptr;
        PFNGLCLEARBUFFERFIPROC r_ClearBufferfi = nullptr;
        PFNGLCLEARNAMEDFRAMEBUFFERFVPROC r_ClearNamedFramebufferfv = nullptr;
        PFNGLCLEARNAMEDFRAMEBUFFERFIPROC r_ClearNamedFramebufferfi = nullptr;

        // cq_ClipZ and cq_ClipFixed: depth = x z + y w + z
        struct ClipBlock
        {
            glm::vec4 Camera, Fixed;
        };
        // A ring: the block of a draw still waiting is never written over (the drivers would have to copy it or wait)
        constexpr int kBlocks = 64;
        GLuint s_Buffers[kBlocks] = {};
        int s_Next = 0;
        ClipBlock s_Bound{};
        bool s_BoundValid = false;
        glm::vec4 s_CameraClip(-0.5f, 0.5f, 0.0f, 0.0f);

        constexpr glm::vec4 kTurned(-0.5f, 0.5f, 0.0f, 0.0f);   // (w - z) / 2

        GLenum Turned(GLenum func)
        {
            switch (func)
            {
                case GL_LESS: return GL_GREATER;
                case GL_LEQUAL: return GL_GEQUAL;
                case GL_GREATER: return GL_LESS;
                case GL_GEQUAL: return GL_LEQUAL;
                default: return func;
            }
        }

        void SetClearDepth(GLfloat value)
        {
            // (OpenGL ES has only the one, a desktop profile before 4.1 only the other: the missing one is a function that warns, GLMissingStubs.cpp)
            if (GLProfile::Current().ES)
                r_ClearDepthf(value);
            else
                r_ClearDepth((GLdouble)value);
        }

        void BindBlock()
        {
            const glm::vec4 plain = s_LayerClipsToOne ? glm::vec4(0.5f, 0.5f, 0.0f, 0.0f) : glm::vec4(1.0f, 0.0f, 0.0f, 0.0f);
            const ClipBlock wanted = s_Active ? ClipBlock{ s_CameraClip, kTurned } : ClipBlock{ plain, plain };
            if (s_BoundValid && wanted.Camera == s_Bound.Camera && wanted.Fixed == s_Bound.Fixed)
                return;
            if (!s_Buffers[0])
            {
                glCreateBuffers(kBlocks, s_Buffers);
                for (GLuint b : s_Buffers)
                    glNamedBufferData(b, sizeof(ClipBlock), nullptr, GL_DYNAMIC_DRAW);
            }
            s_Next = (s_Next + 1) % kBlocks;
            glNamedBufferSubData(s_Buffers[s_Next], 0, sizeof(ClipBlock), &wanted);
            glBindBufferBase(GL_UNIFORM_BUFFER, UniformBinding::ClipDepth, s_Buffers[s_Next]);
            s_Bound = wanted;
            s_BoundValid = true;
        }

        // One unit of glPolygonOffset is the smallest step of the depth. That was 1.8 mm at 30 m, now it is a few micrometres: less than two programs may differ in
        // for the same surface (a pass that draws the visible surfaces again, the motion vectors, would miss pixels). 64 steps: 0.02 mm at 3 m, 0.2 mm at 30 m
        constexpr GLfloat kOffsetSteps = 64.0f;

        void SetActive(bool active)
        {
            if (active == s_Active)
                return;
            s_Active = active;
            if (!s_LayerClipsToOne)
                glClipControl(GL_LOWER_LEFT, active ? GL_ZERO_TO_ONE : GL_NEGATIVE_ONE_TO_ONE);
            r_DepthFunc(active ? Turned(s_Func) : s_Func);
            SetClearDepth(active ? 1.0f - s_Clear : s_Clear);
            const GLfloat sign = active ? -1.0f : 1.0f;
            r_PolygonOffset(sign * s_OffsetFactor, sign * s_OffsetUnits * (active ? kOffsetSteps : 1.0f));
            BindBlock();
        }

        void APIENTRY BindFramebuffer(GLenum target, GLuint framebuffer)
        {
            r_BindFramebuffer(target, framebuffer);
            if (target != GL_READ_FRAMEBUFFER)
                SetActive(framebuffer != 0 && s_Marked.count(framebuffer) != 0);
        }

        void APIENTRY DeleteFramebuffers(GLsizei n, const GLuint* framebuffers)
        {
            for (GLsizei i = 0; i < n; ++i)
                s_Marked.erase(framebuffers[i]);
            r_DeleteFramebuffers(n, framebuffers);
            // Deleting the bound framebuffer binds the window's
            GLint now = 0;
            r_GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &now);
            SetActive(now != 0 && s_Marked.count((GLuint)now) != 0);
        }

        void APIENTRY DepthFunc(GLenum func)
        {
            s_Func = func;
            r_DepthFunc(s_Active ? Turned(func) : func);
        }

        void APIENTRY GetIntegerv(GLenum name, GLint* data)
        {
            if (name == GL_DEPTH_FUNC)
                *data = (GLint)s_Func;
            else
                r_GetIntegerv(name, data);
        }

        void APIENTRY ClearDepthf(GLfloat value)
        {
            s_Clear = value;
            SetClearDepth(s_Active ? 1.0f - value : value);
        }

        void APIENTRY ClearDepth(GLdouble value) { ClearDepthf((GLfloat)value); }

        void APIENTRY PolygonOffset(GLfloat factor, GLfloat units)
        {
            s_OffsetFactor = factor;
            s_OffsetUnits = units;
            const GLfloat sign = s_Active ? -1.0f : 1.0f;
            r_PolygonOffset(sign * factor, sign * units * (s_Active ? kOffsetSteps : 1.0f));
        }

        void APIENTRY ClearBufferfv(GLenum buffer, GLint index, const GLfloat* value)
        {
            const GLfloat turned = buffer == GL_DEPTH ? 1.0f - value[0] : 0.0f;
            r_ClearBufferfv(buffer, index, buffer == GL_DEPTH && s_Active ? &turned : value);
        }

        void APIENTRY ClearBufferfi(GLenum buffer, GLint index, GLfloat depth, GLint stencil)
        {
            r_ClearBufferfi(buffer, index, s_Active ? 1.0f - depth : depth, stencil);
        }

        void APIENTRY ClearNamedFramebufferfv(GLuint framebuffer, GLenum buffer, GLint index, const GLfloat* value)
        {
            const GLfloat turned = buffer == GL_DEPTH ? 1.0f - value[0] : 0.0f;
            r_ClearNamedFramebufferfv(framebuffer, buffer, index, buffer == GL_DEPTH && s_Marked.count(framebuffer) ? &turned : value);
        }

        void APIENTRY ClearNamedFramebufferfi(GLuint framebuffer, GLenum buffer, GLint index, GLfloat depth, GLint stencil)
        {
            r_ClearNamedFramebufferfi(framebuffer, buffer, index, s_Marked.count(framebuffer) ? 1.0f - depth : depth, stencil);
        }

        template <typename Function>
        void Wrap(Function& pointer, Function& real, Function wrapper)
        {
            real = pointer;
            if (pointer)
                pointer = wrapper;
        }
    }

    void SceneDepth::Install()
    {
        if (s_Installed)
            return;
        s_Installed = true;
        s_LayerClipsToOne = RendererAPI::GetBackend() != RendererAPI::Backend::OpenGL;
        s_Reversed = (s_LayerClipsToOne || GLProfile::Current().ClipControl) && glad_glDepthFunc && glad_glBindFramebuffer;
        if (!s_Reversed)
            return;
        Wrap(glad_glBindFramebuffer, r_BindFramebuffer, (PFNGLBINDFRAMEBUFFERPROC)&BindFramebuffer);
        Wrap(glad_glDeleteFramebuffers, r_DeleteFramebuffers, (PFNGLDELETEFRAMEBUFFERSPROC)&DeleteFramebuffers);
        Wrap(glad_glDepthFunc, r_DepthFunc, (PFNGLDEPTHFUNCPROC)&DepthFunc);
        Wrap(glad_glGetIntegerv, r_GetIntegerv, (PFNGLGETINTEGERVPROC)&GetIntegerv);
        Wrap(glad_glClearDepthf, r_ClearDepthf, (PFNGLCLEARDEPTHFPROC)&ClearDepthf);
        Wrap(glad_glClearDepth, r_ClearDepth, (PFNGLCLEARDEPTHPROC)&ClearDepth);
        Wrap(glad_glPolygonOffset, r_PolygonOffset, (PFNGLPOLYGONOFFSETPROC)&PolygonOffset);
        Wrap(glad_glClearBufferfv, r_ClearBufferfv, (PFNGLCLEARBUFFERFVPROC)&ClearBufferfv);
        Wrap(glad_glClearBufferfi, r_ClearBufferfi, (PFNGLCLEARBUFFERFIPROC)&ClearBufferfi);
        Wrap(glad_glClearNamedFramebufferfv, r_ClearNamedFramebufferfv, (PFNGLCLEARNAMEDFRAMEBUFFERFVPROC)&ClearNamedFramebufferfv);
        Wrap(glad_glClearNamedFramebufferfi, r_ClearNamedFramebufferfi, (PFNGLCLEARNAMEDFRAMEBUFFERFIPROC)&ClearNamedFramebufferfi);
        GLint func = GL_LESS;
        r_GetIntegerv(GL_DEPTH_FUNC, &func);
        s_Func = (GLenum)func;
        BindBlock();
    }

    void SceneDepth::Shutdown()
    {
        if (s_Buffers[0])
            glDeleteBuffers(kBlocks, s_Buffers);
        std::fill(std::begin(s_Buffers), std::end(s_Buffers), 0u);
        s_BoundValid = false;
    }

    bool SceneDepth::Reversed() { return s_Reversed; }

    void SceneDepth::Mark(uint32_t framebuffer)
    {
        if (!s_Reversed || framebuffer == 0)
            return;
        s_Marked.insert(framebuffer);
        GLint now = 0;
        r_GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &now);
        if ((GLuint)now == framebuffer)
            SetActive(true);
    }

    void SceneDepth::Unmark(uint32_t framebuffer)
    {
        if (s_Marked.erase(framebuffer) == 0)
            return;
        GLint now = 0;
        r_GetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &now);
        if ((GLuint)now == framebuffer)
            SetActive(false);
    }

    float SceneDepth::FromBoundTarget(float stored)
    {
        GLint now = 0;
        if (s_Reversed)
            r_GetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &now);
        return now != 0 && s_Marked.count((GLuint)now) ? 1.0f - stored : stored;
    }

    bool SceneDepth::IsMarked(uint32_t framebuffer) { return s_Marked.count(framebuffer) != 0; }

    uint32_t SceneDepth::Format() { return s_Reversed ? GL_DEPTH32F_STENCIL8 : GL_DEPTH24_STENCIL8; }

    void SceneDepth::SetProjection(const glm::mat4& p)
    {
        // A perspective whose near plane faces the view direction: z = p22 z + p32, w = -z. (w - z) / 2 with w alone: 1 + p22 has no rounding in a float, so
        // 1 - this depth is what the matrix gives, only finer. An orthographic one and a tilted near plane (planar reflections) take the other way
        const bool perspective = p[2][3] == -1.0f && p[3][3] == 0.0f && p[0][3] == 0.0f && p[1][3] == 0.0f && p[0][2] == 0.0f && p[1][2] == 0.0f;
        s_CameraClip = perspective ? glm::vec4(0.0f, 0.5f * (1.0f + p[2][2]), -0.5f * p[3][2], 0.0f) : kTurned;
        if (s_Reversed)
            BindBlock();
    }

    SceneDepth::Matrix::Matrix(const glm::mat4& m) : m_Before(s_CameraClip)
    {
        if (!s_Reversed)
            return;
        // projection * view: the third row is -p22 times the fourth one (w), and p32 more in the last column
        const glm::vec3 w(m[0][3], m[1][3], m[2][3]), z(m[0][2], m[1][2], m[2][2]);
        const float length = glm::dot(w, w);
        bool camera = s_CameraClip.x == 0.0f && length > 1e-12f;
        if (camera)
        {
            const float k = glm::dot(z, w) / length;
            const float offset = -0.5f * (m[3][2] - k * m[3][3]);   // the camera's s_CameraClip.z, with this matrix's rounding
            const float slack = 1e-6f * (1.0f + std::abs(m[3][3]));
            camera = glm::length(z - k * w) < 1e-4f * std::sqrt(length) && std::abs(0.5f * (1.0f - k) - s_CameraClip.y) < 1e-3f * std::abs(s_CameraClip.y) + 1e-6f
                     && std::abs(offset - s_CameraClip.z) < 1e-3f * std::abs(s_CameraClip.z) + slack;
        }
        if (!camera)
            s_CameraClip = kTurned;
        BindBlock();
    }

    SceneDepth::Matrix::~Matrix()
    {
        if (!s_Reversed)
            return;
        s_CameraClip = m_Before;
        BindBlock();
    }

    namespace
    {
        const std::string kBlock = "layout(std140, binding = 2) uniform CQ_ClipBlock\n{\n    vec4 cq_ClipZ;       // of the camera's own depth\n"
                                   "    vec4 cq_ClipFixed;   // of any other\n};\n";
        static_assert(UniformBinding::ClipDepth == 2, "the number in kBlock");

        // Does the vertex program write its position as the camera's matrix gives it?
        bool UsesCamera(const std::string& source)
        {
            static const std::regex own(R"(gl_Position\s*=\s*vec4\s*\(|gl_Position\s*\.\s*(z|xyz|zw|xyzw)\s*[-+*/]?=[^=]|gl_Position\s*\[)");
            return source.find("ViewProj") != std::string::npos && !std::regex_search(source, own);
        }

        std::string Line(bool camera)
        {
            const char* v = camera ? "cq_ClipZ" : "cq_ClipFixed";
            return std::string("gl_Position.z = ") + v + ".x * gl_Position.z + " + v + ".y * gl_Position.w + " + v + ".z;";
        }

        // Behind the #version line: a macro has to be known to everything that follows, an include with an #extension line of its own may come late
        std::string DefineAtTop(const std::string& source, const std::string& text)
        {
            const size_t version = source.find("#version");
            const size_t line = version == std::string::npos ? std::string::npos : source.find('\n', version);
            const size_t at = version == std::string::npos ? 0 : line == std::string::npos ? source.size() : line + 1;
            return source.substr(0, at) + text + source.substr(at);
        }

        // Behind #version and the last #extension line (no declaration may come before one), and behind the #if that line stands in
        std::string InsertAtTop(const std::string& source, const std::string& text)
        {
            size_t at = 0, start = 0;
            int open = 0;
            bool pending = false;   // the last #extension line stands in an #if that is not closed yet
            while (start < source.size())
            {
                const size_t newline = source.find('\n', start), end = newline == std::string::npos ? source.size() : newline + 1;
                size_t c = source.find_first_not_of(" \t", start);
                if (c < end && source[c] == '#')
                {
                    c = source.find_first_not_of(" \t", c + 1);
                    const auto is = [&](const char* word) { return c < end && source.compare(c, std::strlen(word), word) == 0; };
                    if (is("if"))   // #if, #ifdef, #ifndef
                        ++open;
                    else if (is("endif") && --open == 0 && pending)
                    {
                        at = end;
                        pending = false;
                    }
                    else if (is("version") || is("extension"))
                    {
                        pending = open > 0;
                        if (!pending)
                            at = end;
                    }
                }
                start = end;
            }
            return source.substr(0, at) + text + source.substr(at);
        }

        const std::regex& MainFunction()
        {
            static const std::regex re(R"(\bvoid\s+main\s*\(\s*(void)?\s*\))");
            return re;
        }
    }

    std::string SceneDepth::Patch(uint32_t stage, const std::string& source)
    {
        if (!s_Reversed || source.find("CQ_ClipBlock") != std::string::npos)
            return source;
        std::string s = source;
        if (s.find("CQ_REVERSED_DEPTH") != std::string::npos)
            s = DefineAtTop(s, "#define CQ_REVERSED_DEPTH 1\n");
        if (stage == GL_VERTEX_SHADER)
        {
            if (!std::regex_search(s, MainFunction()))
                return s;
            const bool camera = UsesCamera(s);
            s = std::regex_replace(s, MainFunction(), "void cq_scene_main()", std::regex_constants::format_first_only);
            return s + "\n" + kBlock + "void main()\n{\n    cq_scene_main();\n    " + Line(camera) + "\n}\n";
        }
        if (stage == GL_FRAGMENT_SHADER)
        {
            static const std::regex readRe(R"(\bgl_FragCoord\s*\.\s*z\b)");
            static const std::regex writeRe(R"(\bgl_FragDepth\s*=[^=])");
            // CQ_TargetDepth(d): a depth read from a copy of the framebuffer that is drawn into (the decals), whichever way round that one is
            static const std::regex targetRe(R"(\bCQ_TargetDepth\s*\()");
            const bool target = std::regex_search(s, targetRe);
            if (target)
                s = std::regex_replace(s, targetRe, "cq_target_depth(");
            const bool reads = std::regex_search(s, readRe), writes = std::regex_search(s, writeRe) && std::regex_search(s, MainFunction());
            if (reads)
                s = std::regex_replace(s, readRe, "(cq_ClipFixed.x < 0.0 ? 1.0 - gl_FragCoord.z : gl_FragCoord.z)");
            if (writes)
                s = std::regex_replace(s, MainFunction(), "void cq_scene_main()", std::regex_constants::format_first_only)
                  + "\nvoid main()\n{\n    cq_scene_main();\n    gl_FragDepth = cq_ClipFixed.x < 0.0 ? 1.0 - gl_FragDepth : gl_FragDepth;\n}\n";
            if (target)
                return InsertAtTop(s, kBlock + "float cq_target_depth(float stored) { return cq_ClipFixed.x < 0.0 ? 1.0 - stored : stored; }\n");
            return reads || writes ? InsertAtTop(s, kBlock) : s;
        }
        return s;
    }

    bool SceneDepth::WrapReads(std::string& source, const std::string& sampler)
    {
        if (!s_Reversed)
            return true;
        const std::regex use("\\b" + sampler + "\\b");
        const std::regex read("\\b(textureSize|textureQueryLevels|texture\\w*|texelFetch\\w*)\\s*\\(\\s*" + sampler + "\\b");
        std::string out;
        size_t at = 0;
        bool direct = true;
        for (std::sregex_iterator it(source.begin(), source.end(), use), end; it != end; ++it)
        {
            const size_t name = (size_t)it->position();
            if (name < at)
                continue;
            std::smatch m;
            // The call around the name: the nearest match that ends with it
            const size_t from = name > 64 ? name - 64 : 0;
            const std::string before = source.substr(from, name + sampler.size() - from);
            size_t call = std::string::npos;
            std::string function;
            for (std::sregex_iterator r(before.begin(), before.end(), read), last; r != last; ++r)
                if ((size_t)r->position() + (size_t)r->length() == before.size())
                {
                    call = from + (size_t)r->position();
                    function = (*r)[1];
                }
            if (call == std::string::npos || call < at)
            {
                direct = false;
                continue;
            }
            if (function == "textureSize" || function == "textureQueryLevels")
                continue;
            size_t close = source.find('(', call);
            for (int depth = 0; close < source.size(); ++close)
                if ((depth += source[close] == '(' ? 1 : source[close] == ')' ? -1 : 0) == 0)
                    break;
            if (close >= source.size())
                return false;
            // 1 - (r, 0, 0, 1) has to keep g, b and a as they are; a gather holds four depths
            const bool gather = function.rfind("textureGather", 0) == 0;
            out += source.substr(at, call - at) + (gather ? "(1.0 - " : "cq_UsualDepth(") + source.substr(call, close + 1 - call) + ")";
            at = close + 1;
        }
        source = "vec4 cq_UsualDepth(vec4 stored) { return vec4(1.0 - stored.r, stored.gba); }\n" + out + source.substr(at);
        return direct;
    }
}
