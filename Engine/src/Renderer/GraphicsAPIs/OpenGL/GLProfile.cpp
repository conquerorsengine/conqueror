#include "GLProfile.h"
#include "GLMissingStubs.h"
#include "Core/Logging/Log.h"
#include "Renderer/RHI/RendererAPI.h"

#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

#if defined(__EMSCRIPTEN__)
// Emscripten's WebGL 2 functions under their own names (glad's macros take the usual ones)
extern "C"
{
    void emscripten_glGenQueries(GLsizei n, GLuint* ids);
    void emscripten_glDeleteQueries(GLsizei n, const GLuint* ids);
    GLboolean emscripten_glIsQuery(GLuint id);
    void emscripten_glBeginQuery(GLenum target, GLuint id);
    void emscripten_glEndQuery(GLenum target);
    void emscripten_glGetQueryiv(GLenum target, GLenum pname, GLint* params);
    void emscripten_glGetQueryObjectuiv(GLuint id, GLenum pname, GLuint* params);
}
#endif

namespace Conqueror::GLProfile
{
    namespace
    {
        Kind s_Requested = Kind::Auto;
        Info s_Info;

        // ══════════════════════════════════════════ The original function pointers (the wrapped
        // ones)
        PFNGLBINDTEXTUREPROC o_BindTexture = nullptr;
        PFNGLTEXIMAGE2DPROC o_TexImage2D = nullptr;
        PFNGLTEXSUBIMAGE2DPROC o_TexSubImage2D = nullptr;
        PFNGLENABLEPROC o_Enable = nullptr;
        PFNGLDISABLEPROC o_Disable = nullptr;
        PFNGLISENABLEDPROC o_IsEnabled = nullptr;
        PFNGLTEXSTORAGE2DPROC o_TexStorage2D = nullptr;
        PFNGLTEXPARAMETERIPROC o_TexParameteri = nullptr;
        PFNGLDRAWBUFFERSPROC o_DrawBuffers = nullptr;
        bool s_FloatLinear = true;   // ES: OES_texture_float_linear (can 32-bit float textures be filtered linearly)
        PFNGLTEXSTORAGE2DMULTISAMPLEPROC o_TexStorage2DMultisample = nullptr;
        typedef void (APIENTRYP PFNQUERYCOUNTEREXTPROC)(GLuint id, GLenum target);
        typedef void (APIENTRYP PFNGETQUERYOBJECTUI64VEXTPROC)(GLuint id, GLenum pname, GLuint64* params);
        PFNQUERYCOUNTEREXTPROC o_QueryCounterEXT = nullptr;
        PFNGETQUERYOBJECTUI64VEXTPROC o_GetQueryObjectui64vEXT = nullptr;
        typedef void (APIENTRYP PFNFRAMEBUFFERTEXTURE2DMULTISAMPLEEXTPROC)(GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level, GLsizei samples);
        typedef void (APIENTRYP PFNRENDERBUFFERSTORAGEMULTISAMPLEEXTPROC)(GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height);
        PFNFRAMEBUFFERTEXTURE2DMULTISAMPLEEXTPROC o_FramebufferTexture2DMultisampleEXT = nullptr;
        PFNRENDERBUFFERSTORAGEMULTISAMPLEEXTPROC o_RenderbufferStorageMultisampleEXT = nullptr;

        // Texture targets (the DSA calls take no target) and a size record (no glGetTexLevelParameteriv on
        // ES 3.0)
        struct TextureRecord
        {
            GLenum Target = GL_TEXTURE_2D;
            GLsizei Width = 0, Height = 0;
            GLenum InternalFormat = 0;
            // The requested filters (on ES, for formats that cannot be filtered, the NEAREST
            // counterpart goes to the driver)
            GLint MinFilter = GL_NEAREST_MIPMAP_LINEAR, MagFilter = GL_LINEAR;
            bool Compare = false;
        };
        std::unordered_map<GLuint, TextureRecord> s_Textures;
        uint32_t s_StorageChanges = 0;   // how often a texture got (new) storage: a framebuffer known to be complete may not be any more

        GLenum TargetOf(GLuint texture)
        {
            auto it = s_Textures.find(texture);
            return it != s_Textures.end() ? it->second.Target : GL_TEXTURE_2D;
        }

        GLenum BindingQuery(GLenum target)
        {
            switch (target)
            {
                case GL_TEXTURE_CUBE_MAP: return GL_TEXTURE_BINDING_CUBE_MAP;
                case GL_TEXTURE_3D: return GL_TEXTURE_BINDING_3D;
                case GL_TEXTURE_2D_ARRAY: return GL_TEXTURE_BINDING_2D_ARRAY;
                case GL_TEXTURE_2D_MULTISAMPLE: return GL_TEXTURE_BINDING_2D_MULTISAMPLE;
                default: return GL_TEXTURE_BINDING_2D;
            }
        }

        // A temporary binding: restores the target's previous binding
        struct TextureScope
        {
            GLenum Target;
            GLint Previous = 0;
            TextureScope(GLuint texture)
                : Target(TargetOf(texture))
            {
                glGetIntegerv(BindingQuery(Target), &Previous);
                o_BindTexture(Target, texture);
            }
            ~TextureScope() { o_BindTexture(Target, (GLuint)Previous); }
        };

        struct FramebufferScope
        {
            GLint Draw = 0, Read = 0;
            FramebufferScope(GLenum target, GLuint fb)
            {
                glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &Draw);
                glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &Read);
                glad_glBindFramebuffer(target, fb);
            }
            ~FramebufferScope()
            {
                glad_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)Draw);
                glad_glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)Read);
            }
        };

        struct BufferScope
        {
            GLint Previous = 0;
            BufferScope(GLuint buffer)
            {
                glGetIntegerv(GL_COPY_WRITE_BUFFER_BINDING, &Previous);
                glad_glBindBuffer(GL_COPY_WRITE_BUFFER, buffer);
            }
            ~BufferScope() { glad_glBindBuffer(GL_COPY_WRITE_BUFFER, (GLuint)Previous); }
        };

        // Format -> pixel size (read / clear helpers)
        int ComponentCount(GLenum format)
        {
            switch (format)
            {
                case GL_RED: case GL_RED_INTEGER: case GL_DEPTH_COMPONENT: return 1;
                case GL_RG: case GL_RG_INTEGER: return 2;
                case GL_RGB: case GL_BGR: case GL_RGB_INTEGER: return 3;
                default: return 4;
            }
        }
        int ComponentSize(GLenum type)
        {
            switch (type)
            {
                case GL_UNSIGNED_BYTE: case GL_BYTE: return 1;
                case GL_UNSIGNED_SHORT: case GL_SHORT: case GL_HALF_FLOAT: return 2;
                default: return 4;
            }
        }

        // ══════════════════════════════════════════ Wrappers
        void APIENTRY W_BindTexture(GLenum target, GLuint texture)
        {
            if (texture)
                s_Textures[texture].Target = target;
            o_BindTexture(target, texture);
        }

        GLenum BindingTarget(GLenum target)
        {
            return (target >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && target <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z) ? GL_TEXTURE_CUBE_MAP : target;
        }

        GLuint BoundTexture(GLenum target)
        {
            GLint id = 0;
            glGetIntegerv(BindingQuery(BindingTarget(target)), &id);
            return (GLuint)id;
        }

        // Formats that cannot be filtered linearly on OpenGL ES 3.x: depth (while the compare mode is off), 32-bit
        // float (without OES_texture_float_linear) and integer. If a linear filter is asked for, the texture counts
        // as "incomplete" and sampling returns 0 (SSR, fog, motion blur never see the depth) -> the NEAREST
        // counterpart is given to the driver.
        bool NonFilterable(const TextureRecord& r)
        {
            if (!s_Info.ES)
                return false;
            switch (r.InternalFormat)
            {
                case GL_DEPTH_COMPONENT16: case GL_DEPTH_COMPONENT24: case GL_DEPTH_COMPONENT32: case GL_DEPTH_COMPONENT32F:
                case GL_DEPTH24_STENCIL8: case GL_DEPTH32F_STENCIL8:
                    return !r.Compare;
                case GL_R32F: case GL_RG32F: case GL_RGB32F: case GL_RGBA32F:
                    return !s_FloatLinear;
                case GL_R8I: case GL_R8UI: case GL_R16I: case GL_R16UI: case GL_R32I: case GL_R32UI:
                case GL_RG32I: case GL_RG32UI: case GL_RGBA32I: case GL_RGBA32UI: case GL_RGBA8UI: case GL_RGBA16UI:
                    return true;
                default:
                    return false;
            }
        }

        GLint NearestOf(GLint filter)
        {
            switch (filter)
            {
                case GL_LINEAR: return GL_NEAREST;
                case GL_LINEAR_MIPMAP_LINEAR: case GL_LINEAR_MIPMAP_NEAREST: case GL_NEAREST_MIPMAP_LINEAR: return GL_NEAREST_MIPMAP_NEAREST;
                default: return filter;
            }
        }

        // Rewrites the bound texture's effective filters (by the request in the record) to the
        // driver
        void ApplyFilters(GLenum target, const TextureRecord& r)
        {
            if (!o_TexParameteri)
                return;
            const bool nearest = NonFilterable(r);
            o_TexParameteri(target, GL_TEXTURE_MIN_FILTER, nearest ? NearestOf(r.MinFilter) : r.MinFilter);
            o_TexParameteri(target, GL_TEXTURE_MAG_FILTER, nearest ? NearestOf(r.MagFilter) : r.MagFilter);
        }

        void RecordSize(GLenum target, GLint level, GLint internalFormat, GLsizei w, GLsizei h)
        {
            ++s_StorageChanges;
            if (level != 0) return;
            GLuint id = BoundTexture(target);
            if (!id) return;
            auto& r = s_Textures[id];
            r.Target = BindingTarget(target);
            r.Width = w;
            r.Height = h;
            r.InternalFormat = (GLenum)internalFormat;
            if (NonFilterable(r))
                ApplyFilters(r.Target, r);
        }

        void APIENTRY W_TexParameteri(GLenum target, GLenum pname, GLint param)
        {
            if (pname != GL_TEXTURE_MIN_FILTER && pname != GL_TEXTURE_MAG_FILTER && pname != GL_TEXTURE_COMPARE_MODE)
            {
                o_TexParameteri(target, pname, param);
                return;
            }
            const GLuint id = BoundTexture(target);
            if (!id)
            {
                o_TexParameteri(target, pname, param);
                return;
            }
            auto& r = s_Textures[id];
            if (pname == GL_TEXTURE_COMPARE_MODE)
            {
                o_TexParameteri(target, pname, param);
                r.Compare = param == GL_COMPARE_REF_TO_TEXTURE;
                ApplyFilters(BindingTarget(target), r);
                return;
            }
            (pname == GL_TEXTURE_MIN_FILTER ? r.MinFilter : r.MagFilter) = param;
            o_TexParameteri(target, pname, NonFilterable(r) ? NearestOf(param) : param);
        }

        // ES: no BGRA -> convert to RGBA on the CPU
        const void* SwizzleBGRA(GLenum& format, GLenum type, GLsizei w, GLsizei h, const void* data, std::vector<unsigned char>& storage)
        {
            if (!s_Info.ES || format != GL_BGRA || !data || type != GL_UNSIGNED_BYTE)
                return data;
            const size_t n = (size_t)w * (size_t)h;
            storage.assign((const unsigned char*)data, (const unsigned char*)data + n * 4);
            for (size_t i = 0; i < n; ++i)
                std::swap(storage[i * 4], storage[i * 4 + 2]);
            format = GL_RGBA;
            return storage.data();
        }

        // ES internal format rules: desktop-specific internal formats to the nearest ES counterpart
        GLint MapInternalFormat(GLint internalFormat)
        {
            if (!s_Info.ES) return internalFormat;
            switch (internalFormat)
            {
                case GL_RGB16: return GL_RGB16F;
                case GL_RGBA16: return GL_RGBA16F;
                case GL_R16: return GL_R16F;
                case GL_RG16: return GL_RG16F;
                case GL_DEPTH_COMPONENT32: return GL_DEPTH_COMPONENT32F;
                case GL_DEPTH_COMPONENT: return GL_DEPTH_COMPONENT24;
                default: return internalFormat;
            }
        }

        void APIENTRY W_TexImage2D(GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border,
                                   GLenum format, GLenum type, const void* pixels)
        {
            std::vector<unsigned char> storage;
            pixels = SwizzleBGRA(format, type, width, height, pixels, storage);
            if (s_Info.ES && internalformat == GL_RGBA8 && format == GL_BGRA) format = GL_RGBA;
            o_TexImage2D(target, level, MapInternalFormat(internalformat), width, height, border, format, type, pixels);
            RecordSize(target, level, internalformat, width, height);
        }

        void APIENTRY W_TexSubImage2D(GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height,
                                      GLenum format, GLenum type, const void* pixels)
        {
            std::vector<unsigned char> storage;
            pixels = SwizzleBGRA(format, type, width, height, pixels, storage);
            o_TexSubImage2D(target, level, xoffset, yoffset, width, height, format, type, pixels);
        }

        // Without glTexStorage2D (an old desktop driver): glTexImage2D for every mip level
        void APIENTRY S_TexStorage2DFallback(GLenum target, GLsizei levels, GLenum internalformat, GLsizei width, GLsizei height)
        {
            GLenum format = GL_RGBA, type = GL_UNSIGNED_BYTE;
            switch (internalformat)
            {
                case GL_DEPTH_COMPONENT16: case GL_DEPTH_COMPONENT24: case GL_DEPTH_COMPONENT32: format = GL_DEPTH_COMPONENT; type = GL_UNSIGNED_INT; break;
                case GL_DEPTH_COMPONENT32F: format = GL_DEPTH_COMPONENT; type = GL_FLOAT; break;
                case GL_DEPTH24_STENCIL8: format = GL_DEPTH_STENCIL; type = GL_UNSIGNED_INT_24_8; break;
                case GL_DEPTH32F_STENCIL8: format = GL_DEPTH_STENCIL; type = GL_FLOAT_32_UNSIGNED_INT_24_8_REV; break;
                case GL_R8: format = GL_RED; break;
                case GL_RG8: format = GL_RG; break;
                case GL_RGB8: format = GL_RGB; break;
                case GL_R16F: case GL_R32F: format = GL_RED; type = GL_FLOAT; break;
                case GL_RG16F: case GL_RG32F: format = GL_RG; type = GL_FLOAT; break;
                case GL_RGB16F: case GL_RGB32F: case GL_R11F_G11F_B10F: format = GL_RGB; type = GL_FLOAT; break;
                case GL_RGBA16F: case GL_RGBA32F: type = GL_FLOAT; break;
                case GL_R32I: format = GL_RED_INTEGER; type = GL_INT; break;
                case GL_R32UI: format = GL_RED_INTEGER; type = GL_UNSIGNED_INT; break;
                default: break;
            }
            for (GLsizei level = 0; level < levels; ++level)
            {
                const GLsizei w = std::max(1, width >> level), h = std::max(1, height >> level);
                if (target == GL_TEXTURE_CUBE_MAP)
                    for (int face = 0; face < 6; ++face)
                        o_TexImage2D(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, level, (GLint)internalformat, w, h, 0, format, type, nullptr);
                else
                    o_TexImage2D(target, level, (GLint)internalformat, w, h, 0, format, type, nullptr);
            }
            glad_glTexParameteri(target, GL_TEXTURE_MAX_LEVEL, levels - 1);
        }

        void APIENTRY W_TexStorage2D(GLenum target, GLsizei levels, GLenum internalformat, GLsizei width, GLsizei height)
        {
            const GLenum mapped = (GLenum)MapInternalFormat((GLint)internalformat);
            if (o_TexStorage2D) o_TexStorage2D(target, levels, mapped, width, height);
            else S_TexStorage2DFallback(target, levels, mapped, width, height);
            RecordSize(target, 0, (GLint)internalformat, width, height);
        }

        // ES: desktop-specific capabilities are silently ignored
        bool IgnoredCap(GLenum cap)
        {
            if (!s_Info.ES) return false;
            switch (cap)
            {
                case GL_TEXTURE_CUBE_MAP_SEAMLESS: case GL_PROGRAM_POINT_SIZE: case GL_LINE_SMOOTH: case GL_MULTISAMPLE:
                case GL_FRAMEBUFFER_SRGB: case GL_DEPTH_CLAMP: case GL_POLYGON_OFFSET_LINE: case GL_POLYGON_OFFSET_POINT:
                case GL_POLYGON_SMOOTH: case GL_CLIP_DISTANCE0:
                    return true;
                case GL_DEBUG_OUTPUT: case GL_DEBUG_OUTPUT_SYNCHRONOUS:
                    return s_Info.Major == 3 && s_Info.Minor < 2;   // from OpenGL ES 3.2 on
                default:
                    return false;
            }
        }
        void APIENTRY W_Enable(GLenum cap) { if (!IgnoredCap(cap)) o_Enable(cap); }
        void APIENTRY W_Disable(GLenum cap) { if (!IgnoredCap(cap)) o_Disable(cap); }
        GLboolean APIENTRY W_IsEnabled(GLenum cap) { return IgnoredCap(cap) ? GL_FALSE : o_IsEnabled(cap); }

        // ══════════════════════════════════════════ DSA emulations (pre-4.5 / ES)
        void APIENTRY S_CreateTextures(GLenum target, GLsizei n, GLuint* textures)
        {
            glad_glGenTextures(n, textures);
            for (GLsizei i = 0; i < n; ++i)
            {
                s_Textures[textures[i]].Target = target;
                GLint prev = 0;
                glGetIntegerv(BindingQuery(target), &prev);
                o_BindTexture(target, textures[i]);   // the name becomes an object only when bound
                o_BindTexture(target, (GLuint)prev);
            }
        }

        void APIENTRY S_TextureStorage2D(GLuint texture, GLsizei levels, GLenum internalformat, GLsizei width, GLsizei height)
        {
            TextureScope scope(texture);
            W_TexStorage2D(scope.Target, levels, internalformat, width, height);
            auto& r = s_Textures[texture];
            r.Width = width;
            r.Height = height;
            r.InternalFormat = internalformat;
        }

        void APIENTRY S_TextureSubImage2D(GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height,
                                          GLenum format, GLenum type, const void* pixels)
        {
            TextureScope scope(texture);
            W_TexSubImage2D(scope.Target, level, xoffset, yoffset, width, height, format, type, pixels);
        }

        void APIENTRY S_TextureParameteri(GLuint texture, GLenum pname, GLint param)
        {
            if (s_Info.ES && param == GL_CLAMP_TO_BORDER && s_Info.Major == 3 && s_Info.Minor < 2)
                param = GL_CLAMP_TO_EDGE;
            TextureScope scope(texture);
            glad_glTexParameteri(scope.Target, pname, param);
        }

        void APIENTRY S_TextureParameterf(GLuint texture, GLenum pname, GLfloat param)
        {
            TextureScope scope(texture);
            glad_glTexParameterf(scope.Target, pname, param);
        }

        void APIENTRY S_TextureParameterfv(GLuint texture, GLenum pname, const GLfloat* params)
        {
            if (s_Info.ES && pname == GL_TEXTURE_BORDER_COLOR && (s_Info.Major == 3 && s_Info.Minor < 2))
                return;
            TextureScope scope(texture);
            glad_glTexParameterfv(scope.Target, pname, params);
        }

        void APIENTRY S_BindTextureUnit(GLuint unit, GLuint texture)
        {
            GLint active = 0;
            glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
            glad_glActiveTexture(GL_TEXTURE0 + unit);
            if (texture)
                o_BindTexture(TargetOf(texture), texture);
            else
            {
                o_BindTexture(GL_TEXTURE_2D, 0);
                o_BindTexture(GL_TEXTURE_CUBE_MAP, 0);
            }
            glad_glActiveTexture((GLenum)active);
        }

        void APIENTRY S_GenerateTextureMipmap(GLuint texture)
        {
            TextureScope scope(texture);
            glad_glGenerateMipmap(scope.Target);
        }

        // WebGL 2: when a buffer of unknown type is first bound to COPY_READ / COPY_WRITE it permanently becomes "other" and can
        // no longer be bound to ELEMENT_ARRAY_BUFFER (WebGL 2 specification 5.1). There the object is created on its first real
        // binding.
        bool s_WebGL = false;

        void APIENTRY S_CreateBuffers(GLsizei n, GLuint* buffers)
        {
            glad_glGenBuffers(n, buffers);
            if (s_WebGL)
                return;
            for (GLsizei i = 0; i < n; ++i)
                BufferScope scope(buffers[i]);
        }

        void APIENTRY S_NamedBufferData(GLuint buffer, GLsizeiptr size, const void* data, GLenum usage)
        {
            BufferScope scope(buffer);
            glad_glBufferData(GL_COPY_WRITE_BUFFER, size, data, usage);
        }

        // Immutable storage (GL 4.4): an ordinary buffer. Without this the call was ignored and the buffer stayed empty (the water's mesh was not drawn on
        // the web, OpenGL ES and OpenGL 3.3 / 4.1)
        void APIENTRY S_NamedBufferStorage(GLuint buffer, GLsizeiptr size, const void* data, GLbitfield flags)
        {
            S_NamedBufferData(buffer, size, data, flags & GL_DYNAMIC_STORAGE_BIT ? GL_DYNAMIC_DRAW : GL_STATIC_DRAW);
        }

        void APIENTRY S_NamedBufferSubData(GLuint buffer, GLintptr offset, GLsizeiptr size, const void* data)
        {
            BufferScope scope(buffer);
            glad_glBufferSubData(GL_COPY_WRITE_BUFFER, offset, size, data);
        }

        void APIENTRY S_ClearNamedBufferData(GLuint buffer, GLenum internalformat, GLenum format, GLenum type, const void* data)
        {
            BufferScope scope(buffer);
            glad_glClearBufferData(GL_COPY_WRITE_BUFFER, internalformat, format, type, data);
        }

        void APIENTRY S_ClearNamedBufferSubData(GLuint buffer, GLenum internalformat, GLintptr offset, GLsizeiptr size, GLenum format, GLenum type,
                                                const void* data)
        {
            BufferScope scope(buffer);
            glad_glClearBufferSubData(GL_COPY_WRITE_BUFFER, internalformat, offset, size, format, type, data);
        }

        void APIENTRY S_GetNamedBufferSubData(GLuint buffer, GLintptr offset, GLsizeiptr size, void* data)
        {
            BufferScope scope(buffer);
            glad_glGetBufferSubData(GL_COPY_WRITE_BUFFER, offset, size, data);
        }

        void APIENTRY S_CopyNamedBufferSubData(GLuint readBuffer, GLuint writeBuffer, GLintptr readOffset, GLintptr writeOffset, GLsizeiptr size)
        {
            BufferScope scope(writeBuffer);
            GLint previous = 0;
            glGetIntegerv(GL_COPY_READ_BUFFER_BINDING, &previous);
            glad_glBindBuffer(GL_COPY_READ_BUFFER, readBuffer);
            glad_glCopyBufferSubData(GL_COPY_READ_BUFFER, GL_COPY_WRITE_BUFFER, readOffset, writeOffset, size);
            glad_glBindBuffer(GL_COPY_READ_BUFFER, (GLuint)previous);
        }

        void APIENTRY S_CreateSamplers(GLsizei n, GLuint* samplers) { glad_glGenSamplers(n, samplers); }

        void APIENTRY S_CompressedTextureSubImage2D(GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format,
                                                    GLsizei imageSize, const void* data)
        {
            TextureScope scope(texture);
            glad_glCompressedTexSubImage2D(scope.Target, level, xoffset, yoffset, width, height, format, imageSize, data);
        }

        void APIENTRY S_TextureStorage2DMultisample(GLuint texture, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLboolean fixed)
        {
            TextureScope scope(texture);
            if (o_TexStorage2DMultisample)
                o_TexStorage2DMultisample(scope.Target, samples, (GLenum)MapInternalFormat((GLint)internalformat), width, height, fixed);
            else if (glad_glTexImage2DMultisample)
                glad_glTexImage2DMultisample(scope.Target, samples, internalformat, width, height, fixed);
        }

        // Where a texture may not be read while it is a target, the callers read a copy (PostProcessStack::GetCurrentSceneDepth)
        void APIENTRY S_TextureBarrierNoop() {}

        // Vertex array formats (4.3 attrib binding) -> the classic glVertexAttribPointer
        struct VaoState
        {
            struct Binding { GLuint Buffer = 0; GLintptr Offset = 0; GLsizei Stride = 0; GLuint Divisor = 0; };
            struct Attrib { bool HasFormat = false; GLint Size = 4; GLenum Type = GL_FLOAT; GLboolean Normalized = GL_FALSE; GLuint RelativeOffset = 0; bool Integer = false; GLuint Binding = 0; };
            Binding Bindings[16];
            Attrib Attribs[16];
        };
        std::unordered_map<GLuint, VaoState> s_Vaos;

        struct VaoScope
        {
            GLint PrevVao = 0, PrevArray = 0;
            VaoScope(GLuint vao)
            {
                glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &PrevVao);
                glGetIntegerv(GL_ARRAY_BUFFER_BINDING, &PrevArray);
                glad_glBindVertexArray(vao);
            }
            ~VaoScope()
            {
                glad_glBindVertexArray((GLuint)PrevVao);
                glad_glBindBuffer(GL_ARRAY_BUFFER, (GLuint)PrevArray);
            }
        };

        void ApplyAttrib(GLuint vao, GLuint attrib)
        {
            if (attrib >= 16) return;
            VaoState& s = s_Vaos[vao];
            const auto& a = s.Attribs[attrib];
            if (!a.HasFormat || a.Binding >= 16) return;
            const auto& b = s.Bindings[a.Binding];
            if (!b.Buffer) return;
            VaoScope scope(vao);
            glad_glBindBuffer(GL_ARRAY_BUFFER, b.Buffer);
            const void* offset = (const void*)(uintptr_t)(b.Offset + a.RelativeOffset);
            if (a.Integer) glad_glVertexAttribIPointer(attrib, a.Size, a.Type, b.Stride, offset);
            else glad_glVertexAttribPointer(attrib, a.Size, a.Type, a.Normalized, b.Stride, offset);
            glad_glVertexAttribDivisor(attrib, b.Divisor);
        }

        void APIENTRY S_CreateVertexArrays(GLsizei n, GLuint* arrays)
        {
            glad_glGenVertexArrays(n, arrays);
            for (GLsizei i = 0; i < n; ++i)
            {
                VaoScope scope(arrays[i]);
                s_Vaos[arrays[i]] = VaoState{};
            }
        }

        void APIENTRY S_VertexArrayVertexBuffer(GLuint vao, GLuint bindingindex, GLuint buffer, GLintptr offset, GLsizei stride)
        {
            if (bindingindex >= 16) return;
            auto& b = s_Vaos[vao].Bindings[bindingindex];
            b.Buffer = buffer;
            b.Offset = offset;
            b.Stride = stride;
            for (GLuint a = 0; a < 16; ++a)
                if (s_Vaos[vao].Attribs[a].Binding == bindingindex)
                    ApplyAttrib(vao, a);
        }

        void APIENTRY S_VertexArrayAttribFormat(GLuint vao, GLuint attrib, GLint size, GLenum type, GLboolean normalized, GLuint relativeoffset)
        {
            if (attrib >= 16) return;
            auto& a = s_Vaos[vao].Attribs[attrib];
            a.HasFormat = true;
            a.Size = size;
            a.Type = type;
            a.Normalized = normalized;
            a.RelativeOffset = relativeoffset;
            a.Integer = false;
            ApplyAttrib(vao, attrib);
        }

        void APIENTRY S_VertexArrayAttribIFormat(GLuint vao, GLuint attrib, GLint size, GLenum type, GLuint relativeoffset)
        {
            if (attrib >= 16) return;
            auto& a = s_Vaos[vao].Attribs[attrib];
            a.HasFormat = true;
            a.Size = size;
            a.Type = type;
            a.RelativeOffset = relativeoffset;
            a.Integer = true;
            ApplyAttrib(vao, attrib);
        }

        void APIENTRY S_VertexArrayAttribBinding(GLuint vao, GLuint attrib, GLuint bindingindex)
        {
            if (attrib >= 16) return;
            s_Vaos[vao].Attribs[attrib].Binding = bindingindex;
            ApplyAttrib(vao, attrib);
        }

        void APIENTRY S_VertexArrayBindingDivisor(GLuint vao, GLuint bindingindex, GLuint divisor)
        {
            if (bindingindex >= 16) return;
            s_Vaos[vao].Bindings[bindingindex].Divisor = divisor;
            for (GLuint a = 0; a < 16; ++a)
                if (s_Vaos[vao].Attribs[a].Binding == bindingindex)
                    ApplyAttrib(vao, a);
        }

        void APIENTRY S_EnableVertexArrayAttrib(GLuint vao, GLuint index)
        {
            VaoScope scope(vao);
            glad_glEnableVertexAttribArray(index);
        }

        void APIENTRY S_DisableVertexArrayAttrib(GLuint vao, GLuint index)
        {
            VaoScope scope(vao);
            glad_glDisableVertexAttribArray(index);
        }

        void APIENTRY S_VertexArrayElementBuffer(GLuint vao, GLuint buffer)
        {
            GLint prev = 0;
            glGetIntegerv(GL_VERTEX_ARRAY_BINDING, &prev);
            glad_glBindVertexArray(vao);
            glad_glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, buffer);
            glad_glBindVertexArray((GLuint)prev);
        }

        void APIENTRY S_CreateFramebuffers(GLsizei n, GLuint* framebuffers)
        {
            glad_glGenFramebuffers(n, framebuffers);
            for (GLsizei i = 0; i < n; ++i)
                FramebufferScope scope(GL_FRAMEBUFFER, framebuffers[i]);
        }

        void APIENTRY S_NamedFramebufferTexture(GLuint framebuffer, GLenum attachment, GLuint texture, GLint level)
        {
            FramebufferScope scope(GL_FRAMEBUFFER, framebuffer);
            const GLenum target = texture ? TargetOf(texture) : GL_TEXTURE_2D;
            if (target == GL_TEXTURE_CUBE_MAP)
                glad_glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_CUBE_MAP_POSITIVE_X, texture, level);
            else
                glad_glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, target, texture, level);
        }

        void APIENTRY S_NamedFramebufferTextureLayer(GLuint framebuffer, GLenum attachment, GLuint texture, GLint level, GLint layer)
        {
            FramebufferScope scope(GL_FRAMEBUFFER, framebuffer);
            if (TargetOf(texture) == GL_TEXTURE_CUBE_MAP)
                glad_glFramebufferTexture2D(GL_FRAMEBUFFER, attachment, GL_TEXTURE_CUBE_MAP_POSITIVE_X + layer, texture, level);
            else
                glad_glFramebufferTextureLayer(GL_FRAMEBUFFER, attachment, texture, level, layer);
        }

        void APIENTRY S_NamedFramebufferRenderbuffer(GLuint framebuffer, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer)
        {
            FramebufferScope scope(GL_FRAMEBUFFER, framebuffer);
            glad_glFramebufferRenderbuffer(GL_FRAMEBUFFER, attachment, renderbuffertarget, renderbuffer);
        }

        // ES: the i-th item of the glDrawBuffers list must be either GL_COLOR_ATTACHMENTi or GL_NONE (any attachment on
        // desktop). A list like {ATTACHMENT1} counts as invalid on ES and drawing still goes to ATTACHMENT0 (in the MSAA
        // resolve the normal attachment was copied over the scene colour) -> every attachment at its own position, the
        // ones between GL_NONE.
#if defined(__EMSCRIPTEN__)
        // WebGL: the fragment shader must write to every active draw buffer ("Active draw buffers with missing fragment shader
        // outputs" cancels the draw; desktop GL leaves it undefined). The framebuffers' draw lists are kept here and narrowed
        // temporarily before a draw to the outputs the program really writes.
        struct FbDrawState
        {
            GLsizei Count = 1;
            GLenum Bufs[8] = { GL_COLOR_ATTACHMENT0, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE, GL_NONE };
        };
        std::unordered_map<GLuint, FbDrawState> g_FbDraw;
        GLuint g_DrawFbo = 0;
#endif

        void APIENTRY W_DrawBuffersES(GLsizei n, const GLenum* bufs)
        {
            GLint fbo = 0;
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fbo);
            if (fbo == 0 || n <= 0 || !bufs)
            {
                o_DrawBuffers(n, bufs);
                return;
            }
            GLenum mapped[8];
            GLsizei count = 0;
            for (GLsizei i = 0; i < 8; ++i)
                mapped[i] = GL_NONE;
            for (GLsizei i = 0; i < n; ++i)
            {
                if (bufs[i] < GL_COLOR_ATTACHMENT0 || bufs[i] > GL_COLOR_ATTACHMENT7)
                    continue;
                const GLsizei slot = (GLsizei)(bufs[i] - GL_COLOR_ATTACHMENT0);
                mapped[slot] = bufs[i];
                count = std::max(count, slot + 1);
            }
            if (count == 0)
            {
                const GLenum none = GL_NONE;
#if defined(__EMSCRIPTEN__)
                g_FbDraw[(GLuint)fbo] = FbDrawState{ 1, { GL_NONE } };
#endif
                o_DrawBuffers(1, &none);
                return;
            }
#if defined(__EMSCRIPTEN__)
            {
                FbDrawState st;
                st.Count = count;
                std::memcpy(st.Bufs, mapped, sizeof(mapped));
                g_FbDraw[(GLuint)fbo] = st;
            }
#endif
            o_DrawBuffers(count, mapped);
        }

        void APIENTRY S_NamedFramebufferDrawBuffers(GLuint framebuffer, GLsizei n, const GLenum* bufs)
        {
            FramebufferScope scope(GL_DRAW_FRAMEBUFFER, framebuffer);
            glad_glDrawBuffers(n, bufs);
        }

        void APIENTRY S_NamedFramebufferDrawBuffer(GLuint framebuffer, GLenum buf)
        {
            FramebufferScope scope(GL_DRAW_FRAMEBUFFER, framebuffer);
            glad_glDrawBuffers(1, &buf);
        }

        void APIENTRY S_NamedFramebufferReadBuffer(GLuint framebuffer, GLenum src)
        {
            FramebufferScope scope(GL_READ_FRAMEBUFFER, framebuffer);
            glad_glReadBuffer(src);
        }

        void APIENTRY S_BlitNamedFramebuffer(GLuint readFramebuffer, GLuint drawFramebuffer, GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1,
                                             GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter)
        {
            GLint draw = 0, read = 0;
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
            glad_glBindFramebuffer(GL_READ_FRAMEBUFFER, readFramebuffer);
            glad_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, drawFramebuffer);
            glad_glBlitFramebuffer(srcX0, srcY0, srcX1, srcY1, dstX0, dstY0, dstX1, dstY1, mask, filter);
            glad_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw);
            glad_glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read);
        }

        void APIENTRY S_GetNamedFramebufferAttachmentParameteriv(GLuint framebuffer, GLenum attachment, GLenum pname, GLint* params)
        {
            FramebufferScope scope(GL_FRAMEBUFFER, framebuffer);
            glad_glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, attachment, pname, params);
        }

        GLenum APIENTRY S_CheckNamedFramebufferStatus(GLuint framebuffer, GLenum target)
        {
            FramebufferScope scope(GL_FRAMEBUFFER, framebuffer);
            (void)target;
            return glad_glCheckFramebufferStatus(GL_FRAMEBUFFER);
        }

        void APIENTRY S_CreateRenderbuffers(GLsizei n, GLuint* renderbuffers)
        {
            glad_glGenRenderbuffers(n, renderbuffers);
            GLint prev = 0;
            glGetIntegerv(GL_RENDERBUFFER_BINDING, &prev);
            for (GLsizei i = 0; i < n; ++i)
                glad_glBindRenderbuffer(GL_RENDERBUFFER, renderbuffers[i]);
            glad_glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)prev);
        }

        void APIENTRY S_NamedRenderbufferStorage(GLuint renderbuffer, GLenum internalformat, GLsizei width, GLsizei height)
        {
            GLint prev = 0;
            glGetIntegerv(GL_RENDERBUFFER_BINDING, &prev);
            glad_glBindRenderbuffer(GL_RENDERBUFFER, renderbuffer);
            glad_glRenderbufferStorage(GL_RENDERBUFFER, (GLenum)MapInternalFormat((GLint)internalformat), width, height);
            glad_glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)prev);
        }

        void APIENTRY S_GetNamedRenderbufferParameteriv(GLuint renderbuffer, GLenum pname, GLint* params)
        {
            GLint prev = 0;
            glGetIntegerv(GL_RENDERBUFFER_BINDING, &prev);
            glad_glBindRenderbuffer(GL_RENDERBUFFER, renderbuffer);
            glad_glGetRenderbufferParameteriv(GL_RENDERBUFFER, pname, params);
            glad_glBindRenderbuffer(GL_RENDERBUFFER, (GLuint)prev);
        }

        // Read: a temporary framebuffer + glReadPixels (no glGetTexImage on ES; no glGetTextureSubImage on
        // pre-4.5 desktop). For colour textures.
        GLuint s_ReadFbo = 0;

        bool ReadTexture(GLuint texture, GLenum face, GLint level, GLint x, GLint y, GLsizei w, GLsizei h, GLenum format, GLenum type, void* pixels)
        {
            if (!s_ReadFbo) glad_glGenFramebuffers(1, &s_ReadFbo);
            GLint draw = 0, read = 0;
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
            glad_glBindFramebuffer(GL_READ_FRAMEBUFFER, s_ReadFbo);
            glad_glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, face, texture, level);
            const bool ok = glad_glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
            if (ok)
            {
                glad_glReadBuffer(GL_COLOR_ATTACHMENT0);
                GLint alignment = 4;
                glGetIntegerv(GL_PACK_ALIGNMENT, &alignment);
                glad_glPixelStorei(GL_PACK_ALIGNMENT, 1);
                if (s_Info.ES && format != GL_RGBA && format != GL_RGBA_INTEGER)
                {
                    // ES only guarantees reading RGBA: read and reduce to the requested components
                    const int comps = ComponentCount(format), size = ComponentSize(type);
                    std::vector<unsigned char> tmp((size_t)w * h * 4 * size);
                    glad_glReadPixels(x, y, w, h, GL_RGBA, type, tmp.data());
                    for (size_t i = 0; i < (size_t)w * h; ++i)
                        std::memcpy((unsigned char*)pixels + i * comps * size, tmp.data() + i * 4 * size, (size_t)comps * size);
                }
                else
                    glad_glReadPixels(x, y, w, h, format, type, pixels);
                glad_glPixelStorei(GL_PACK_ALIGNMENT, alignment);
            }
            glad_glFramebufferTexture2D(GL_READ_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
            glad_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw);
            glad_glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read);
            return ok;
        }

        void TextureLevelSize(GLuint texture, GLint level, GLsizei& w, GLsizei& h)
        {
            w = h = 0;
            if (!s_Info.ES || s_Info.Minor >= 1)
            {
                TextureScope scope(texture);
                const GLenum q = scope.Target == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_CUBE_MAP_POSITIVE_X : scope.Target;
                GLint iw = 0, ih = 0;
                glad_glGetTexLevelParameteriv(q, level, GL_TEXTURE_WIDTH, &iw);
                glad_glGetTexLevelParameteriv(q, level, GL_TEXTURE_HEIGHT, &ih);
                w = iw;
                h = ih;
            }
            if (w == 0)
            {
                auto it = s_Textures.find(texture);
                if (it != s_Textures.end())
                {
                    w = std::max(1, it->second.Width >> level);
                    h = std::max(1, it->second.Height >> level);
                }
            }
        }

        void APIENTRY S_GetTextureImage(GLuint texture, GLint level, GLenum format, GLenum type, GLsizei bufSize, void* pixels)
        {
            (void)bufSize;
            const GLenum target = TargetOf(texture);
            if (!s_Info.ES)
            {
                TextureScope scope(texture);
                if (target == GL_TEXTURE_CUBE_MAP)
                {
                    GLsizei w, h;
                    TextureLevelSize(texture, level, w, h);
                    const size_t faceBytes = (size_t)w * h * ComponentCount(format) * ComponentSize(type);
                    for (int face = 0; face < 6; ++face)
                        glad_glGetTexImage(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, level, format, type, (unsigned char*)pixels + face * faceBytes);
                }
                else
                    glad_glGetTexImage(target, level, format, type, pixels);
                return;
            }
            GLsizei w, h;
            TextureLevelSize(texture, level, w, h);
            if (target == GL_TEXTURE_CUBE_MAP)
            {
                const size_t faceBytes = (size_t)w * h * ComponentCount(format) * ComponentSize(type);
                for (int face = 0; face < 6; ++face)
                    ReadTexture(texture, GL_TEXTURE_CUBE_MAP_POSITIVE_X + face, level, 0, 0, w, h, format, type, (unsigned char*)pixels + face * faceBytes);
            }
            else
                ReadTexture(texture, GL_TEXTURE_2D, level, 0, 0, w, h, format, type, pixels);
        }

        void APIENTRY S_GetTextureSubImage(GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLint zoffset, GLsizei width, GLsizei height,
                                           GLsizei depth, GLenum format, GLenum type, GLsizei bufSize, void* pixels)
        {
            (void)depth;
            (void)bufSize;
            const GLenum target = TargetOf(texture);
            const GLenum face = target == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_CUBE_MAP_POSITIVE_X + zoffset : GL_TEXTURE_2D;
            ReadTexture(texture, face, level, xoffset, yoffset, width, height, format, type, pixels);
        }

        // ES: glGetTexImage(target, ...) -> with a framebuffer
        // Without glColorMaski (GL 3.0 / ES 3.2) (WebGL 2, ES 3.0 / 3.1): the first target's mask to the general mask, the others are ignored
        void APIENTRY S_ColorMaskiES(GLuint index, GLboolean r, GLboolean g, GLboolean b, GLboolean a)
        {
            if (index == 0)
                glad_glColorMask(r, g, b, a);
        }

        // Without glCopyImageSubData (GL 4.3 / ES 3.2) (WebGL 2, ES 3.0 / 3.1): two temporary framebuffers +
        // glBlitFramebuffer. Colour is tried, otherwise the depth / depth-stencil attachment (a blit wants the same format;
        // the engine's copies are in the same format).
        GLuint s_CopyFbo[2] = { 0, 0 };
        void CopyAttach(GLenum fbTarget, GLenum attachment, GLuint name, GLenum target, GLint level, GLint layer)
        {
            if (target == GL_RENDERBUFFER)
                glad_glFramebufferRenderbuffer(fbTarget, attachment, GL_RENDERBUFFER, name);
            else if (target == GL_TEXTURE_CUBE_MAP)
                glad_glFramebufferTexture2D(fbTarget, attachment, GL_TEXTURE_CUBE_MAP_POSITIVE_X + (GLenum)layer, name, level);
            else if (target == GL_TEXTURE_2D_ARRAY || target == GL_TEXTURE_3D)
                glad_glFramebufferTextureLayer(fbTarget, attachment, name, level, layer);
            else
                glad_glFramebufferTexture2D(fbTarget, attachment, target, name, level);
        }
        void CopyDetach(GLenum fbTarget, GLenum attachment)
        {
            glad_glFramebufferTexture2D(fbTarget, attachment, GL_TEXTURE_2D, 0, 0);
        }
        void APIENTRY S_CopyImageSubDataES(GLuint src, GLenum srcTarget, GLint srcLevel, GLint srcX, GLint srcY, GLint srcZ, GLuint dst,
                                           GLenum dstTarget, GLint dstLevel, GLint dstX, GLint dstY, GLint dstZ, GLsizei w, GLsizei h,
                                           GLsizei depth)
        {
            if (!s_CopyFbo[0])
                glad_glGenFramebuffers(2, s_CopyFbo);
            GLint prevRead = 0, prevDraw = 0;
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &prevRead);
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &prevDraw);
            glad_glBindFramebuffer(GL_READ_FRAMEBUFFER, s_CopyFbo[0]);
            glad_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_CopyFbo[1]);
            static const struct { GLenum Attachment; GLbitfield Mask; } kTries[] = {
                { GL_COLOR_ATTACHMENT0, GL_COLOR_BUFFER_BIT }, { GL_DEPTH_STENCIL_ATTACHMENT, GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT },
                { GL_DEPTH_ATTACHMENT, GL_DEPTH_BUFFER_BIT } };
            // Which attachment a pair of formats takes is asked once: in a browser every question waits for the graphics process
            static std::unordered_map<uint64_t, const void*> s_Fitting;
            const auto known = [](GLuint name, GLenum target) { const auto it = target != GL_RENDERBUFFER ? s_Textures.find(name) : s_Textures.end(); return it != s_Textures.end() ? (uint32_t)it->second.InternalFormat : 0u; };
            const uint32_t srcFormat = known(src, srcTarget), dstFormat = known(dst, dstTarget);
            const void** const fitting = srcFormat && dstFormat ? &s_Fitting[(uint64_t)srcFormat << 32 | dstFormat] : nullptr;
            for (GLsizei z = 0; z < std::max<GLsizei>(depth, 1); ++z)
            {
                for (const auto& t : kTries)
                {
                    if (fitting && *fitting && *fitting != &t)
                        continue;
                    CopyAttach(GL_READ_FRAMEBUFFER, t.Attachment, src, srcTarget, srcLevel, srcZ + z);
                    CopyAttach(GL_DRAW_FRAMEBUFFER, t.Attachment, dst, dstTarget, dstLevel, dstZ + z);
                    const bool ok = (fitting && *fitting) || (glad_glCheckFramebufferStatus(GL_READ_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE &&
                                                              glad_glCheckFramebufferStatus(GL_DRAW_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
                    if (ok)
                    {
                        if (fitting)
                            *fitting = &t;
                        if (t.Attachment == GL_COLOR_ATTACHMENT0)
                            glad_glReadBuffer(GL_COLOR_ATTACHMENT0);
                        glad_glBlitFramebuffer(srcX, srcY, srcX + w, srcY + h, dstX, dstY, dstX + w, dstY + h, t.Mask, GL_NEAREST);
                    }
                    CopyDetach(GL_READ_FRAMEBUFFER, t.Attachment);
                    CopyDetach(GL_DRAW_FRAMEBUFFER, t.Attachment);
                    if (ok)
                        break;
                }
            }
            glad_glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)prevRead);
            glad_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)prevDraw);
        }

        void APIENTRY S_GetTexImageES(GLenum target, GLint level, GLenum format, GLenum type, void* pixels)
        {
            const GLuint texture = BoundTexture(target);
            if (!texture) return;
            GLsizei w, h;
            TextureLevelSize(texture, level, w, h);
            ReadTexture(texture, target == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_CUBE_MAP_POSITIVE_X : target, level, 0, 0, w, h, format, type, pixels);
        }

        void APIENTRY S_GetTextureLevelParameteriv(GLuint texture, GLint level, GLenum pname, GLint* params)
        {
            if (!s_Info.ES || s_Info.Minor >= 1)
            {
                TextureScope scope(texture);
                const GLenum q = scope.Target == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_CUBE_MAP_POSITIVE_X : scope.Target;
                glad_glGetTexLevelParameteriv(q, level, pname, params);
                return;
            }
            GLsizei w, h;
            TextureLevelSize(texture, level, w, h);
            auto it = s_Textures.find(texture);
            switch (pname)
            {
                case GL_TEXTURE_WIDTH: *params = w; break;
                case GL_TEXTURE_HEIGHT: *params = h; break;
                case GL_TEXTURE_INTERNAL_FORMAT: *params = it != s_Textures.end() ? (GLint)it->second.InternalFormat : GL_RGBA8; break;
                default: *params = 0; break;
            }
        }

        // glClearTexImage (4.4): a framebuffer clear
        void APIENTRY S_ClearTexImage(GLuint texture, GLint level, GLenum format, GLenum type, const void* data)
        {
            if (!s_ReadFbo) glad_glGenFramebuffers(1, &s_ReadFbo);
            GLint draw = 0, read = 0;
            glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &draw);
            glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &read);
            glad_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, s_ReadFbo);
            const bool depth = format == GL_DEPTH_COMPONENT || format == GL_DEPTH_STENCIL;
            const GLenum attachment = depth ? GL_DEPTH_ATTACHMENT : GL_COLOR_ATTACHMENT0;
            const GLenum target = TargetOf(texture) == GL_TEXTURE_CUBE_MAP ? GL_TEXTURE_CUBE_MAP_POSITIVE_X : TargetOf(texture);
            glad_glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, attachment, target, texture, level);
            if (depth)
            {
                GLfloat d = 1.0f;
                if (data && type == GL_FLOAT) d = *(const float*)data;
                glad_glClearBufferfv(GL_DEPTH, 0, &d);
            }
            else
            {
                GLenum none = GL_COLOR_ATTACHMENT0;
                glad_glDrawBuffers(1, &none);
                GLfloat color[4] = { 0, 0, 0, 0 };
                if (data)
                {
                    const int comps = ComponentCount(format);
                    for (int c = 0; c < comps && c < 4; ++c)
                    {
                        if (type == GL_FLOAT) color[c] = ((const float*)data)[c];
                        else if (type == GL_UNSIGNED_BYTE) color[c] = ((const unsigned char*)data)[c] / 255.0f;
                        else if (type == GL_INT) color[c] = (float)((const int*)data)[c];
                        else if (type == GL_UNSIGNED_INT) color[c] = (float)((const unsigned int*)data)[c];
                    }
                }
                if (format == GL_RED_INTEGER || format == GL_RG_INTEGER || format == GL_RGBA_INTEGER)
                {
                    GLint ic[4] = { (GLint)color[0], (GLint)color[1], (GLint)color[2], (GLint)color[3] };
                    glad_glClearBufferiv(GL_COLOR, 0, ic);
                }
                else
                    glad_glClearBufferfv(GL_COLOR, 0, color);
            }
            glad_glFramebufferTexture2D(GL_DRAW_FRAMEBUFFER, attachment, GL_TEXTURE_2D, 0, 0);
            glad_glBindFramebuffer(GL_DRAW_FRAMEBUFFER, (GLuint)draw);
            glad_glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint)read);
        }

        void APIENTRY S_MultiDrawElements(GLenum mode, const GLsizei* count, GLenum type, const void* const* indices, GLsizei drawcount)
        {
            for (GLsizei i = 0; i < drawcount; ++i)
                if (count[i] > 0)
                    glad_glDrawElements(mode, count[i], type, indices[i]);
        }

        void APIENTRY S_PolygonModeES(GLenum, GLenum) {}
        void APIENTRY S_DrawBufferES(GLenum buf) { glad_glDrawBuffers(1, &buf); }

        void APIENTRY S_TexImage2DMultisampleES(GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLboolean fixed)
        {
            if (o_TexStorage2DMultisample)
                o_TexStorage2DMultisample(target, samples, (GLenum)MapInternalFormat((GLint)internalformat), width, height, fixed);
        }

        void APIENTRY S_QueryCounterES(GLuint id, GLenum target)
        {
            if (o_QueryCounterEXT) o_QueryCounterEXT(id, target);
        }
        void APIENTRY S_GetQueryObjectui64vES(GLuint id, GLenum pname, GLuint64* params)
        {
            if (o_GetQueryObjectui64vEXT) o_GetQueryObjectui64vEXT(id, pname, params);
            else if (params) *params = 0;
        }
        void APIENTRY S_GetQueryObjectivES(GLuint id, GLenum pname, GLint* params)
        {
            GLuint v = 0;
            glad_glGetQueryObjectuiv(id, pname, &v);
            if (params) *params = (GLint)v;
        }
        void APIENTRY S_DebugMessageCallbackNoop(GLDEBUGPROC, const void*) {}
        void APIENTRY S_DebugMessageControlNoop(GLenum, GLenum, GLenum, GLsizei, const GLuint*, GLboolean) {}

        // ══════════════════════════════════════════ Loading
        template<typename T>
        void Load(T& slot, void* (*getProc)(const char*), const char* name)
        {
            if (void* p = getProc(name))
                slot = (T)p;
        }

        bool HasExtension(const char* name)
        {
            GLint count = 0;
            glGetIntegerv(GL_NUM_EXTENSIONS, &count);
            for (GLint i = 0; i < count; ++i)
                if (const char* e = (const char*)glad_glGetStringi(GL_EXTENSIONS, (GLuint)i); e && std::strcmp(e, name) == 0)
                    return true;
            return false;
        }

        // In an ES context glad takes the version for "3.2" (desktop) and does not load the 3.3+ functions
        // (glBindSampler, glTexStorage2D ...): glad runs a second time with a temporary glGetString that shows
        // GL_VERSION as "4.6", and loads every function by name
        PFNGLGETSTRINGPROC s_RealGetString = nullptr;
        void* (*s_LoaderProc)(const char*) = nullptr;

        const GLubyte* APIENTRY FakeGetString(GLenum name)
        {
            if (name == GL_VERSION)
                return (const GLubyte*)"4.6.0 Conqueror ES loader";
            return s_RealGetString(name);
        }

        void* LoaderWithFakeVersion(const char* name)
        {
            if (std::strcmp(name, "glGetString") == 0)
                return (void*)&FakeGetString;
            return s_LoaderProc(name);
        }

        void LoadAllByName(void* (*getProc)(const char*))
        {
            s_RealGetString = (PFNGLGETSTRINGPROC)getProc("glGetString");
            s_LoaderProc = getProc;
            if (s_RealGetString)
                gladLoadGLLoader((GLADloadproc)&LoaderWithFakeVersion);
            glad_glGetString = s_RealGetString;
        }

        // The functions we use once more by name (a safety net)
        void LoadESFunctions(void* (*getProc)(const char*))
        {
#define CQ_LOAD(fn) Load(glad_##fn, getProc, #fn)
            CQ_LOAD(glActiveTexture); CQ_LOAD(glAttachShader); CQ_LOAD(glBeginQuery); CQ_LOAD(glBindBuffer); CQ_LOAD(glBindBufferBase);
            CQ_LOAD(glBindFramebuffer); CQ_LOAD(glBindRenderbuffer); CQ_LOAD(glBindTexture); CQ_LOAD(glBindVertexArray);
            CQ_LOAD(glBlendFunc); CQ_LOAD(glBlendFuncSeparate); CQ_LOAD(glBlitFramebuffer); CQ_LOAD(glBufferData); CQ_LOAD(glBufferSubData);
            CQ_LOAD(glCheckFramebufferStatus); CQ_LOAD(glClear); CQ_LOAD(glClearBufferfv); CQ_LOAD(glClearBufferiv); CQ_LOAD(glClearColor);
            CQ_LOAD(glColorMask); CQ_LOAD(glColorMaski); CQ_LOAD(glCompileShader); CQ_LOAD(glCreateProgram); CQ_LOAD(glCreateShader);
            CQ_LOAD(glCullFace); CQ_LOAD(glDeleteBuffers); CQ_LOAD(glDeleteFramebuffers); CQ_LOAD(glDeleteProgram); CQ_LOAD(glDeleteQueries);
            CQ_LOAD(glDeleteRenderbuffers); CQ_LOAD(glDeleteShader); CQ_LOAD(glDeleteTextures); CQ_LOAD(glDeleteVertexArrays);
            CQ_LOAD(glDepthFunc); CQ_LOAD(glDepthMask); CQ_LOAD(glDetachShader); CQ_LOAD(glDisable); CQ_LOAD(glDisableVertexAttribArray);
            CQ_LOAD(glDrawArrays); CQ_LOAD(glDrawArraysInstanced); CQ_LOAD(glDrawBuffers); CQ_LOAD(glDrawElements);
            CQ_LOAD(glDrawElementsInstanced); CQ_LOAD(glEnable); CQ_LOAD(glEnableVertexAttribArray); CQ_LOAD(glEndQuery);
            CQ_LOAD(glFramebufferRenderbuffer); CQ_LOAD(glFramebufferTexture2D); CQ_LOAD(glFramebufferTextureLayer); CQ_LOAD(glGenBuffers);
            CQ_LOAD(glGenFramebuffers); CQ_LOAD(glGenQueries); CQ_LOAD(glGenRenderbuffers); CQ_LOAD(glGenTextures); CQ_LOAD(glGenVertexArrays);
            CQ_LOAD(glGenerateMipmap); CQ_LOAD(glGetBooleanv); CQ_LOAD(glGetFloatv); CQ_LOAD(glGetFramebufferAttachmentParameteriv);
            CQ_LOAD(glGetIntegerv); CQ_LOAD(glGetProgramInfoLog); CQ_LOAD(glGetProgramiv); CQ_LOAD(glGetQueryObjectuiv);
            CQ_LOAD(glGetRenderbufferParameteriv); CQ_LOAD(glGetShaderInfoLog); CQ_LOAD(glGetShaderiv); CQ_LOAD(glGetString);
            CQ_LOAD(glGetStringi); CQ_LOAD(glGetUniformBlockIndex); CQ_LOAD(glGetUniformLocation); CQ_LOAD(glIsEnabled);
            CQ_LOAD(glLineWidth); CQ_LOAD(glLinkProgram); CQ_LOAD(glPixelStorei); CQ_LOAD(glPolygonOffset); CQ_LOAD(glReadBuffer);
            CQ_LOAD(glReadPixels); CQ_LOAD(glRenderbufferStorage); CQ_LOAD(glRenderbufferStorageMultisample); CQ_LOAD(glScissor);
            CQ_LOAD(glShaderSource); CQ_LOAD(glStencilFunc); CQ_LOAD(glStencilMask); CQ_LOAD(glStencilOp); CQ_LOAD(glTexImage2D);
            CQ_LOAD(glTexImage3D); CQ_LOAD(glTexParameterf); CQ_LOAD(glTexParameterfv); CQ_LOAD(glTexParameteri); CQ_LOAD(glTexStorage2D);
            CQ_LOAD(glTexStorage3D); CQ_LOAD(glTexSubImage2D); CQ_LOAD(glTexSubImage3D); CQ_LOAD(glUniform1f); CQ_LOAD(glUniform1fv);
            CQ_LOAD(glUniform1i); CQ_LOAD(glUniform1iv); CQ_LOAD(glUniform2f); CQ_LOAD(glUniform2fv); CQ_LOAD(glUniform3f); CQ_LOAD(glUniform3fv);
            CQ_LOAD(glUniform4f); CQ_LOAD(glUniform4fv); CQ_LOAD(glUniformBlockBinding); CQ_LOAD(glUniformMatrix3fv); CQ_LOAD(glUniformMatrix4fv);
            CQ_LOAD(glUseProgram); CQ_LOAD(glVertexAttribDivisor); CQ_LOAD(glVertexAttribIPointer); CQ_LOAD(glVertexAttribPointer);
            CQ_LOAD(glViewport); CQ_LOAD(glGetTexLevelParameteriv); CQ_LOAD(glCopyTexSubImage2D);
#undef CQ_LOAD
        }

        // Android gives an address for functions its context does not have too, and calling them does nothing: the replacements below and the callers that ask
        // whether the function is there never noticed (in OpenGL ES 3.1 the depth of the last frame and SSAO's history were not copied). These came with 3.2;
        // the others are only called after a look at the version
        void RemoveES32Functions()
        {
            glad_glCopyImageSubData = nullptr;
            glad_glColorMaski = nullptr;
            glad_glDebugMessageInsert = nullptr;
            glad_glGetObjectLabel = nullptr;
        }

        // Desktop functions OpenGL ES does not have in any version. Mesa's ES contexts give addresses that work, a phone gives none: water and particles
        // called glTextureBarrier, and every game that drew one ended on Android while the tests here passed
        void RemoveDesktopFunctions()
        {
            glad_glClearNamedBufferData = nullptr;
            glad_glClearNamedBufferSubData = nullptr;
            glad_glCompressedTextureSubImage2D = nullptr;
            glad_glCopyNamedBufferSubData = nullptr;
            glad_glCreateSamplers = nullptr;
            glad_glGetBufferSubData = nullptr;
            glad_glGetNamedBufferSubData = nullptr;
            glad_glMultiDrawElementsIndirectCount = nullptr;
            glad_glTextureBarrier = nullptr;
            glad_glTextureStorage2DMultisample = nullptr;
        }

        // A profile lower than the driver (--gl=4.1 on a computer with 4.6) kept the driver's newer functions: a call without a look at the version worked
        // in every test here and ended the editor on a Mac without Metal (glCopyImageSubData for the occlusion of the last frame; OpenGL 4.1 is the newest there)
        void RemoveNewerFunctions(int effective)
        {
            if (effective < 42)
            {
                glad_glBindImageTexture = nullptr;
                glad_glMemoryBarrier = nullptr;
            }
            if (effective < 43)
            {
                glad_glCopyImageSubData = nullptr;
                glad_glDebugMessageInsert = nullptr;
                glad_glDispatchCompute = nullptr;
                glad_glDispatchComputeIndirect = nullptr;
                glad_glGetProgramInterfaceiv = nullptr;
                glad_glGetProgramResourceIndex = nullptr;
                glad_glGetProgramResourceName = nullptr;
                glad_glGetProgramResourceiv = nullptr;
                glad_glInvalidateFramebuffer = nullptr;
                glad_glObjectLabel = nullptr;
            }
            if (effective < 46)
                glad_glMultiDrawElementsIndirectCount = nullptr;
        }

        // Only tells the driver that the contents are not needed any more
        void APIENTRY S_InvalidateFramebufferNoop(GLenum, GLsizei, const GLenum*) {}
    }

    // ══════════════════════════════════════════ General
    void SetRequested(Kind kind) { s_Requested = kind; }
    Kind GetRequested() { return s_Requested; }

    bool Parse(const std::string& textIn, Kind& out)
    {
        std::string text;
        for (char c : textIn) text += (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
        if (text == "4.6" || text == "46" || text == "gl4.6") { out = Kind::GL46; return true; }
        if (text == "4.5" || text == "45" || text == "gl4.5") { out = Kind::GL45; return true; }
        if (text == "4.1" || text == "41" || text == "gl4.1" || text == "macos") { out = Kind::GL41; return true; }
        if (text == "3.3" || text == "33" || text == "gl3.3") { out = Kind::GL33; return true; }
        if (text == "es" || text == "es3" || text == "es3.2" || text == "gles" || text == "gles3.2") { out = Kind::GLES32; return true; }
        if (text == "es3.1" || text == "gles3.1") { out = Kind::GLES31; return true; }
        if (text == "es3.0" || text == "gles3.0" || text == "webgl2") { out = Kind::GLES30; return true; }
        if (text == "auto") { out = Kind::Auto; return true; }
        return false;
    }

    const char* KindName(Kind kind)
    {
        switch (kind)
        {
            case Kind::GL46: return "OpenGL 4.6";
            case Kind::GL45: return "OpenGL 4.5";
            case Kind::GL41: return "OpenGL 4.1 core";
            case Kind::GL33: return "OpenGL 3.3 core";
            case Kind::GLES32: return "OpenGL ES 3.2";
            case Kind::GLES31: return "OpenGL ES 3.1";
            case Kind::GLES30: return "OpenGL ES 3.0 (WebGL 2 level)";
            default: return "Auto";
        }
    }

    Kind Resolve(int argc, char** argv)
    {
        Kind kind = Kind::Auto;
        for (int i = 1; i < argc && argv; ++i)
        {
            const char* a = argv[i];
            if (!a) continue;
            if (std::strncmp(a, "--gl=", 5) == 0 && Parse(a + 5, kind)) return kind;
            if (std::strcmp(a, "--gl") == 0 && i + 1 < argc && argv[i + 1] && Parse(argv[i + 1], kind)) return kind;
            if (std::strcmp(a, "--gles") == 0) return Kind::GLES32;
        }
        if (const char* env = std::getenv("CQ_GL_PROFILE"); env && Parse(env, kind))
            return kind;
#if defined(CQ_DEFAULT_GL_PROFILE)
        // A build option (e.g. AGL / an embedded Linux image: -DCQ_DEFAULT_GL_PROFILE=es3.2)
        if (Parse(CQ_DEFAULT_GL_PROFILE, kind))
            return kind;
#endif
#if defined(__ANDROID__) || defined(__QNX__) || defined(__OHOS__)
        // Android / QNX / HarmonyOS: always OpenGL ES (the context tried in the order 3.2 -> 3.1 -> 3.0, the version read
        // from the context)
        return Kind::GLES32;
#else
        return Kind::Auto;
#endif
    }

    void ApplyWindowHints()
    {
        auto desktop = [](int major, int minor, bool core) {
            glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_API);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, major);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, minor);
            if (core)
            {
                glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
                glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
            }
        };
        auto es = [](int minor) {
            glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
            glfwWindowHint(GLFW_CONTEXT_CREATION_API, GLFW_EGL_CONTEXT_API);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
            glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, minor);
        };
        switch (s_Requested)
        {
            case Kind::GL46: desktop(4, 6, false); break;
            case Kind::GL45: desktop(4, 5, false); break;
            case Kind::GL41: desktop(4, 1, true); break;
            case Kind::GL33: desktop(3, 3, true); break;
            case Kind::GLES32: es(2); break;
            case Kind::GLES31: es(1); break;
            case Kind::GLES30: es(0); break;
            default:
#if defined(__APPLE__)
                // macOS gives OpenGL 2.1 to a program that names no version; 4.1 is its newest. So OpenGL never started on a Mac without --gl=4.1
                desktop(4, 1, true);
#endif
                break;
        }
    }

#if defined(__EMSCRIPTEN__)
    namespace
    {
        // Emscripten's WebGL layer throws a JavaScript error on an invalid object ID (desktop GL only gives a GL error): so the
        // following calls stay silent when shader types not in WebGL (compute, geometry) return 0
        PFNGLCREATESHADERPROC w_CreateShader = nullptr;
        PFNGLSHADERSOURCEPROC w_ShaderSource = nullptr;
        PFNGLCOMPILESHADERPROC w_CompileShader = nullptr;
        PFNGLGETSHADERIVPROC w_GetShaderiv = nullptr;
        PFNGLGETSHADERINFOLOGPROC w_GetShaderInfoLog = nullptr;
        PFNGLATTACHSHADERPROC w_AttachShader = nullptr;
        PFNGLDETACHSHADERPROC w_DetachShader = nullptr;
        PFNGLDELETESHADERPROC w_DeleteShader = nullptr;
        PFNGLLINKPROGRAMPROC w_LinkProgram = nullptr;
        PFNGLGETPROGRAMIVPROC w_GetProgramiv = nullptr;
        PFNGLGETPROGRAMINFOLOGPROC w_GetProgramInfoLog = nullptr;

        // Emscripten gives a new ID even for a type WebGL does not know (compute, geometry, tessellation), but the object is empty
        // The fragment shader's output variables (name, array size): their real locations are asked with glGetFragDataLocation after linking
        // (those removed by the preprocessor return -1)
        struct FragOutput { std::string Name; int Count = 1; };
        std::unordered_map<GLuint, std::vector<FragOutput>> g_FragOutputs;     // shader -> outputs
        std::unordered_map<GLuint, std::vector<GLuint>> g_ProgramShaders;     // program -> the attached shaders
        std::unordered_map<GLuint, uint32_t> g_ProgramOutputs;                // program -> the written draw buffer bits
        GLuint g_Program = 0, g_ReadFbo = 0;
        std::unordered_set<GLuint> g_Programs;
        using Attachments = std::array<uint64_t, 10>;   // colour 0 to 7, depth, stencil: kind, face / layer, level and name
        std::unordered_map<GLuint, Attachments> g_Attached;   // framebuffer -> what is attached to it
        PFNGLGETFRAGDATALOCATIONPROC w_GetFragDataLocation = nullptr;

        std::vector<FragOutput> ParseFragOutputs(const std::string& source)
        {
            // Drop the comments, split the declarations at ';'; those starting with "layout(...) out T name[N]" or
            // "out T name[N]"
            std::string code;
            code.reserve(source.size());
            for (size_t i = 0; i < source.size(); ++i)
            {
                if (source[i] == '/' && i + 1 < source.size() && source[i + 1] == '/')
                    while (i < source.size() && source[i] != '\n') ++i;
                else if (source[i] == '/' && i + 1 < source.size() && source[i + 1] == '*')
                {
                    i += 2;
                    while (i + 1 < source.size() && !(source[i] == '*' && source[i + 1] == '/')) ++i;
                    ++i;
                }
                else if (source[i] == '#')
                    while (i < source.size() && source[i] != '\n') ++i;
                else
                    code += source[i];
            }
            std::vector<FragOutput> outs;
            size_t start = 0;
            while (start < code.size())
            {
                size_t end = code.find(';', start);
                if (end == std::string::npos) end = code.size();
                std::string st = code.substr(start, end - start);
                start = end + 1;
                size_t b = st.find_first_not_of(" \t\r\n{}");
                if (b == std::string::npos) continue;
                st = st.substr(b);
                if (st.rfind("layout", 0) == 0)
                {
                    const size_t close = st.find(')');
                    if (close == std::string::npos) continue;
                    st = st.substr(close + 1);
                    const size_t c = st.find_first_not_of(" \t\r\n");
                    if (c == std::string::npos) continue;
                    st = st.substr(c);
                }
                if (st.rfind("out", 0) != 0 || st.size() < 4 || !std::isspace((unsigned char)st[3]))
                    continue;
                // the last word is the name (it may have an array size)
                int count = 1;
                const size_t lb = st.find('[');
                if (lb != std::string::npos)
                {
                    count = std::max(1, std::atoi(st.c_str() + lb + 1));
                    st = st.substr(0, lb);
                }
                const size_t e = st.find_last_not_of(" \t\r\n");
                if (e == std::string::npos) continue;
                const size_t s0 = st.find_last_of(" \t\r\n", e);
                outs.push_back({ st.substr(s0 == std::string::npos ? 0 : s0 + 1, e - (s0 == std::string::npos ? 0 : s0 + 1) + 1), count });
            }
            return outs;
        }

        // Emscripten gives a new ID even for a type WebGL does not know (compute, geometry, tessellation), but the object
        // is empty
        GLuint APIENTRY W_CreateShader(GLenum type)
        {
            if (type != GL_VERTEX_SHADER && type != GL_FRAGMENT_SHADER)
                return 0;
            const GLuint id = w_CreateShader(type);
            if (id && type == GL_FRAGMENT_SHADER)
                g_FragOutputs[id];
            return id;
        }
        void APIENTRY W_ShaderSource(GLuint s, GLsizei n, const GLchar* const* src, const GLint* len)
        {
            if (!s)
                return;
            if (auto it = g_FragOutputs.find(s); it != g_FragOutputs.end() && src)
            {
                std::string all;
                for (GLsizei i = 0; i < n; ++i)
                    if (src[i])
                        all.append(src[i], len && len[i] >= 0 ? (size_t)len[i] : std::strlen(src[i]));
                it->second = ParseFragOutputs(all);
            }
            w_ShaderSource(s, n, src, len);
        }
        void APIENTRY W_CompileShader(GLuint s) { if (s) w_CompileShader(s); }
        void APIENTRY W_GetShaderiv(GLuint s, GLenum p, GLint* v)
        {
            if (s) w_GetShaderiv(s, p, v);
            else if (v) *v = 0;
        }
        void APIENTRY W_GetShaderInfoLog(GLuint s, GLsizei max, GLsizei* len, GLchar* log)
        {
            if (s) { w_GetShaderInfoLog(s, max, len, log); return; }
            static const char kMsg[] = "shader type not supported by WebGL 2";
            const GLsizei n = max > 0 ? std::min<GLsizei>(max - 1, (GLsizei)sizeof(kMsg) - 1) : 0;
            if (log && max > 0) { std::memcpy(log, kMsg, (size_t)n); log[n] = 0; }
            if (len) *len = n;
        }
        void APIENTRY W_AttachShader(GLuint p, GLuint s)
        {
            if (!p || !s)
                return;
            g_ProgramShaders[p].push_back(s);
            w_AttachShader(p, s);
        }
        void APIENTRY W_DetachShader(GLuint p, GLuint s)
        {
            if (!p || !s)
                return;
            auto& v = g_ProgramShaders[p];
            v.erase(std::remove(v.begin(), v.end(), s), v.end());
            w_DetachShader(p, s);
        }
        void APIENTRY W_DeleteShader(GLuint s)
        {
            if (!s)
                return;
            w_DeleteShader(s);
        }
        void APIENTRY W_LinkProgram(GLuint p)
        {
            if (!p)
                return;
            w_LinkProgram(p);
            uint32_t mask = 0;
            bool known = false;
            for (GLuint s : g_ProgramShaders[p])
            {
                auto it = g_FragOutputs.find(s);
                if (it == g_FragOutputs.end())
                    continue;
                known = true;
                for (const auto& o : it->second)
                {
                    const GLint loc = w_GetFragDataLocation ? w_GetFragDataLocation(p, o.Name.c_str()) : -1;
                    for (int k = 0; loc >= 0 && k < o.Count && loc + k < 32; ++k)
                        mask |= 1u << (loc + k);
                }
            }
            if (known)
                g_ProgramOutputs[p] = mask;
            else
                g_ProgramOutputs.erase(p);
        }

        PFNGLUSEPROGRAMPROC w_UseProgram = nullptr;
        PFNGLBINDFRAMEBUFFERPROC w_BindFramebuffer = nullptr;
        PFNGLDELETEFRAMEBUFFERSPROC w_DeleteFramebuffers = nullptr;
        PFNGLDELETEPROGRAMPROC w_DeleteProgram = nullptr;
        PFNGLDRAWARRAYSPROC w_DrawArrays = nullptr;
        PFNGLDRAWELEMENTSPROC w_DrawElements = nullptr;
        PFNGLDRAWARRAYSINSTANCEDPROC w_DrawArraysInstanced = nullptr;
        PFNGLDRAWELEMENTSINSTANCEDPROC w_DrawElementsInstanced = nullptr;
        PFNGLDRAWRANGEELEMENTSPROC w_DrawRangeElements = nullptr;

        void APIENTRY W_UseProgram(GLuint p) { g_Program = p; w_UseProgram(p); }
        void APIENTRY W_DeleteProgram(GLuint p)
        {
            g_ProgramOutputs.erase(p);
            g_ProgramShaders.erase(p);
            g_Programs.erase(p);
            if (g_Program == p) g_Program = 0;
            w_DeleteProgram(p);
        }
        void APIENTRY W_BindFramebuffer(GLenum target, GLuint fb)
        {
            if (target == GL_FRAMEBUFFER || target == GL_DRAW_FRAMEBUFFER)
                g_DrawFbo = fb;
            if (target == GL_FRAMEBUFFER || target == GL_READ_FRAMEBUFFER)
                g_ReadFbo = fb;
            w_BindFramebuffer(target, fb);
        }
        void APIENTRY W_DeleteFramebuffers(GLsizei n, const GLuint* fbs)
        {
            for (GLsizei i = 0; fbs && i < n; ++i)
            {
                g_FbDraw.erase(fbs[i]);
                g_Attached.erase(fbs[i]);
                if (g_DrawFbo == fbs[i]) g_DrawFbo = 0;
                if (g_ReadFbo == fbs[i]) g_ReadFbo = 0;
            }
            w_DeleteFramebuffers(n, fbs);
        }

        // Before a draw: turn off the active draw buffers the program does not write; then restore the old list
        struct DrawBufferFix
        {
            const FbDrawState* Restore = nullptr;
            DrawBufferFix()
            {
                if (!g_DrawFbo || !o_DrawBuffers)
                    return;
                const auto pit = g_ProgramOutputs.find(g_Program);
                if (pit == g_ProgramOutputs.end())
                    return;
                static const FbDrawState kDefault;
                const auto fit = g_FbDraw.find(g_DrawFbo);
                const FbDrawState& st = fit != g_FbDraw.end() ? fit->second : kDefault;
                GLenum adj[8];
                bool diff = false;
                for (GLsizei i = 0; i < st.Count; ++i)
                {
                    adj[i] = (st.Bufs[i] != GL_NONE && (pit->second >> i & 1u)) ? st.Bufs[i] : GL_NONE;
                    diff |= adj[i] != st.Bufs[i];
                }
                if (!diff)
                    return;
                o_DrawBuffers(st.Count, adj);
                Restore = &st;
            }
            ~DrawBufferFix()
            {
                if (Restore)
                    o_DrawBuffers(Restore->Count, Restore->Bufs);
            }
        };
        void APIENTRY W_DrawArrays(GLenum m, GLint f, GLsizei c) { DrawBufferFix fix; w_DrawArrays(m, f, c); }
        void APIENTRY W_DrawElements(GLenum m, GLsizei c, GLenum t, const void* i) { DrawBufferFix fix; w_DrawElements(m, c, t, i); }
        void APIENTRY W_DrawArraysInstanced(GLenum m, GLint f, GLsizei c, GLsizei n) { DrawBufferFix fix; w_DrawArraysInstanced(m, f, c, n); }
        void APIENTRY W_DrawElementsInstanced(GLenum m, GLsizei c, GLenum t, const void* i, GLsizei n) { DrawBufferFix fix; w_DrawElementsInstanced(m, c, t, i, n); }
        void APIENTRY W_DrawRangeElements(GLenum m, GLuint s, GLuint e, GLsizei c, GLenum t, const void* i) { DrawBufferFix fix; w_DrawRangeElements(m, s, e, c, t, i); }
        void APIENTRY W_GetProgramiv(GLuint p, GLenum e, GLint* v)
        {
            if (p) w_GetProgramiv(p, e, v);
            else if (v) *v = 0;
        }
        void APIENTRY W_GetProgramInfoLog(GLuint p, GLsizei max, GLsizei* len, GLchar* log)
        {
            if (p) { w_GetProgramInfoLog(p, max, len, log); return; }
            if (log && max > 0) log[0] = 0;
            if (len) *len = 0;
        }

        // The render state, kept here. A browser runs WebGL in another process: glGetIntegerv of a value it does not keep on the page's side (cull face, depth
        // function, scissor box, blend functions ...) waits until that process has worked through everything sent before, once per question. In the FPS template
        // these questions took more than half of every frame
        struct RenderState
        {
            GLint CullFace = GL_BACK, DepthFunc = GL_LESS, DepthMask = GL_TRUE, ActiveTexture = GL_TEXTURE0;
            GLint Scissor[4] = {}, Viewport[4] = {};
            GLint SrcRGB = GL_ONE, DstRGB = GL_ZERO, SrcAlpha = GL_ONE, DstAlpha = GL_ZERO, EquationRGB = GL_FUNC_ADD, EquationAlpha = GL_FUNC_ADD;
        } g_State;

        PFNGLGETINTEGERVPROC w_GetIntegerv = nullptr;
        PFNGLGETBOOLEANVPROC w_GetBooleanv = nullptr;
        PFNGLCREATEPROGRAMPROC w_CreateProgram = nullptr;
        PFNGLCULLFACEPROC w_CullFace = nullptr;
        PFNGLDEPTHFUNCPROC w_DepthFunc = nullptr;
        PFNGLDEPTHMASKPROC w_DepthMask = nullptr;
        PFNGLACTIVETEXTUREPROC w_ActiveTexture = nullptr;
        PFNGLSCISSORPROC w_Scissor = nullptr;
        PFNGLVIEWPORTPROC w_Viewport = nullptr;
        PFNGLBLENDFUNCPROC w_BlendFunc = nullptr;
        PFNGLBLENDFUNCSEPARATEPROC w_BlendFuncSeparate = nullptr;
        PFNGLBLENDEQUATIONPROC w_BlendEquation = nullptr;
        PFNGLBLENDEQUATIONSEPARATEPROC w_BlendEquationSeparate = nullptr;

        // glCheckFramebufferStatus waits in the same way. The attachments of every framebuffer are kept, and a set of attachments that was complete once is not
        // asked about again until a texture or renderbuffer gets other storage or is deleted (the engine attaches the same textures anew in every frame)
        std::set<Attachments> g_Complete;
        uint32_t g_CompleteSince = 0;

        PFNGLFRAMEBUFFERTEXTURE2DPROC w_FramebufferTexture2D = nullptr;
        PFNGLFRAMEBUFFERTEXTURELAYERPROC w_FramebufferTextureLayer = nullptr;
        PFNGLFRAMEBUFFERRENDERBUFFERPROC w_FramebufferRenderbuffer = nullptr;
        PFNGLCHECKFRAMEBUFFERSTATUSPROC w_CheckFramebufferStatus = nullptr;
        PFNGLRENDERBUFFERSTORAGEPROC w_RenderbufferStorage = nullptr;
        PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC w_RenderbufferStorageMultisample = nullptr;
        PFNGLTEXIMAGE3DPROC w_TexImage3D = nullptr;
        PFNGLDELETETEXTURESPROC w_DeleteTextures = nullptr;
        PFNGLDELETERENDERBUFFERSPROC w_DeleteRenderbuffers = nullptr;

        GLuint BoundFramebuffer(GLenum target) { return target == GL_READ_FRAMEBUFFER ? g_ReadFbo : g_DrawFbo; }
        void Attach(GLenum target, GLenum attachment, uint64_t what)
        {
            Attachments& a = g_Attached[BoundFramebuffer(target)];
            if (attachment >= GL_COLOR_ATTACHMENT0 && attachment <= GL_COLOR_ATTACHMENT7) a[attachment - GL_COLOR_ATTACHMENT0] = what;
            if (attachment == GL_DEPTH_ATTACHMENT || attachment == GL_DEPTH_STENCIL_ATTACHMENT) a[8] = what;
            if (attachment == GL_STENCIL_ATTACHMENT || attachment == GL_DEPTH_STENCIL_ATTACHMENT) a[9] = what;
        }
        // kind 1 to 7: a texture's face, 8: a layer, 9: a renderbuffer
        uint64_t Attached(uint64_t kind, uint64_t layer, GLint level, GLuint name) { return name ? kind << 60 | (layer & 0xffff) << 40 | (uint64_t)(level & 0xff) << 32 | name : 0; }
        void APIENTRY W_FramebufferTexture2D(GLenum t, GLenum a, GLenum face, GLuint name, GLint level)
        {
            Attach(t, a, Attached(face >= GL_TEXTURE_CUBE_MAP_POSITIVE_X && face <= GL_TEXTURE_CUBE_MAP_NEGATIVE_Z ? 2 + (face - GL_TEXTURE_CUBE_MAP_POSITIVE_X) : 1, 0, level, name));
            w_FramebufferTexture2D(t, a, face, name, level);
        }
        void APIENTRY W_FramebufferTextureLayer(GLenum t, GLenum a, GLuint name, GLint level, GLint layer)
        {
            Attach(t, a, Attached(8, (uint64_t)layer, level, name));
            w_FramebufferTextureLayer(t, a, name, level, layer);
        }
        void APIENTRY W_FramebufferRenderbuffer(GLenum t, GLenum a, GLenum rt, GLuint name)
        {
            Attach(t, a, Attached(9, 0, 0, name));
            w_FramebufferRenderbuffer(t, a, rt, name);
        }
        GLenum APIENTRY W_CheckFramebufferStatus(GLenum target)
        {
            if (g_CompleteSince != s_StorageChanges)
            {
                g_Complete.clear();
                g_CompleteSince = s_StorageChanges;
            }
            const auto it = g_Attached.find(BoundFramebuffer(target));
            if (it == g_Attached.end() || !it->first)
                return w_CheckFramebufferStatus(target);
            if (g_Complete.count(it->second))
                return GL_FRAMEBUFFER_COMPLETE;
            const GLenum status = w_CheckFramebufferStatus(target);
            if (status == GL_FRAMEBUFFER_COMPLETE)
                g_Complete.insert(it->second);
            return status;
        }
        void APIENTRY W_RenderbufferStorage(GLenum t, GLenum f, GLsizei w, GLsizei h) { ++s_StorageChanges; w_RenderbufferStorage(t, f, w, h); }
        void APIENTRY W_RenderbufferStorageMultisample(GLenum t, GLsizei n, GLenum f, GLsizei w, GLsizei h) { ++s_StorageChanges; w_RenderbufferStorageMultisample(t, n, f, w, h); }
        void APIENTRY W_TexImage3D(GLenum t, GLint l, GLint i, GLsizei w, GLsizei h, GLsizei d, GLint b, GLenum f, GLenum e, const void* p) { ++s_StorageChanges; w_TexImage3D(t, l, i, w, h, d, b, f, e, p); }
        // A deleted texture or renderbuffer leaves the framebuffers that are bound at that moment
        void Detach(GLsizei n, const GLuint* names, bool renderbuffer)
        {
            ++s_StorageChanges;
            for (GLsizei i = 0; names && i < n; ++i)
                for (const GLuint fb : { g_DrawFbo, g_ReadFbo })
                    if (const auto it = g_Attached.find(fb); names[i] && it != g_Attached.end())
                        for (uint64_t& a : it->second)
                            if ((GLuint)a == names[i] && (a >> 60 == 9) == renderbuffer)
                                a = 0;
        }
        void APIENTRY W_DeleteTextures(GLsizei n, const GLuint* names) { Detach(n, names, false); w_DeleteTextures(n, names); }
        void APIENTRY W_DeleteRenderbuffers(GLsizei n, const GLuint* names) { Detach(n, names, true); w_DeleteRenderbuffers(n, names); }

        // The kept values of a state; 0: not kept here
        int KeptState(GLenum name, GLint* v)
        {
            const auto one = [v](GLint x) { v[0] = x; return 1; };
            switch (name)
            {
                case GL_CULL_FACE_MODE: return one(g_State.CullFace);
                case GL_DEPTH_FUNC: return one(g_State.DepthFunc);
                case GL_DEPTH_WRITEMASK: return one(g_State.DepthMask);
                case GL_ACTIVE_TEXTURE: return one(g_State.ActiveTexture);
                case GL_BLEND_SRC_RGB: return one(g_State.SrcRGB);
                case GL_BLEND_DST_RGB: return one(g_State.DstRGB);
                case GL_BLEND_SRC_ALPHA: return one(g_State.SrcAlpha);
                case GL_BLEND_DST_ALPHA: return one(g_State.DstAlpha);
                case GL_BLEND_EQUATION_RGB: return one(g_State.EquationRGB);
                case GL_BLEND_EQUATION_ALPHA: return one(g_State.EquationAlpha);
                case GL_CURRENT_PROGRAM: return one((GLint)g_Program);
                case GL_DRAW_FRAMEBUFFER_BINDING: return one((GLint)g_DrawFbo);
                case GL_READ_FRAMEBUFFER_BINDING: return one((GLint)g_ReadFbo);
                case GL_SCISSOR_BOX: std::copy_n(g_State.Scissor, 4, v); return 4;
                case GL_VIEWPORT: std::copy_n(g_State.Viewport, 4, v); return 4;
                default: return 0;
            }
        }
        void APIENTRY W_GetIntegerv(GLenum name, GLint* v)
        {
            if (!v || !KeptState(name, v))
                w_GetIntegerv(name, v);
        }
        void APIENTRY W_GetBooleanv(GLenum name, GLboolean* v)
        {
            GLint kept[4];
            const int n = v ? KeptState(name, kept) : 0;
            for (int i = 0; i < n; ++i)
                v[i] = kept[i] ? GL_TRUE : GL_FALSE;
            if (!n)
                w_GetBooleanv(name, v);
        }
        GLboolean APIENTRY W_IsProgram(GLuint p) { return g_Programs.count(p) ? GL_TRUE : GL_FALSE; }
        GLuint APIENTRY W_CreateProgram()
        {
            const GLuint p = w_CreateProgram();
            if (p)
                g_Programs.insert(p);
            return p;
        }
        void APIENTRY W_CullFace(GLenum f) { g_State.CullFace = (GLint)f; w_CullFace(f); }
        void APIENTRY W_DepthFunc(GLenum f) { g_State.DepthFunc = (GLint)f; w_DepthFunc(f); }
        void APIENTRY W_DepthMask(GLboolean on) { g_State.DepthMask = on ? GL_TRUE : GL_FALSE; w_DepthMask(on); }
        void APIENTRY W_ActiveTexture(GLenum t) { g_State.ActiveTexture = (GLint)t; w_ActiveTexture(t); }
        void APIENTRY W_Scissor(GLint x, GLint y, GLsizei w, GLsizei h)
        {
            if (w >= 0 && h >= 0) { const GLint box[4] = { x, y, w, h }; std::copy_n(box, 4, g_State.Scissor); }
            w_Scissor(x, y, w, h);
        }
        void APIENTRY W_Viewport(GLint x, GLint y, GLsizei w, GLsizei h)
        {
            if (w >= 0 && h >= 0) { const GLint box[4] = { x, y, w, h }; std::copy_n(box, 4, g_State.Viewport); }
            w_Viewport(x, y, w, h);
        }
        void APIENTRY W_BlendFunc(GLenum s, GLenum d)
        {
            g_State.SrcRGB = g_State.SrcAlpha = (GLint)s; g_State.DstRGB = g_State.DstAlpha = (GLint)d;
            w_BlendFunc(s, d);
        }
        void APIENTRY W_BlendFuncSeparate(GLenum s, GLenum d, GLenum sa, GLenum da)
        {
            g_State.SrcRGB = (GLint)s; g_State.DstRGB = (GLint)d; g_State.SrcAlpha = (GLint)sa; g_State.DstAlpha = (GLint)da;
            w_BlendFuncSeparate(s, d, sa, da);
        }
        void APIENTRY W_BlendEquation(GLenum e) { g_State.EquationRGB = g_State.EquationAlpha = (GLint)e; w_BlendEquation(e); }
        void APIENTRY W_BlendEquationSeparate(GLenum e, GLenum a) { g_State.EquationRGB = (GLint)e; g_State.EquationAlpha = (GLint)a; w_BlendEquationSeparate(e, a); }

        // After the guards, with the context's own values
        void InstallStateMirror()
        {
            if (!w_GetIntegerv)
                w_GetIntegerv = glad_glGetIntegerv;
            const auto read = [](GLenum name, GLint* v) { w_GetIntegerv(name, v); };
            read(GL_CULL_FACE_MODE, &g_State.CullFace); read(GL_DEPTH_FUNC, &g_State.DepthFunc); read(GL_DEPTH_WRITEMASK, &g_State.DepthMask);
            read(GL_ACTIVE_TEXTURE, &g_State.ActiveTexture); read(GL_SCISSOR_BOX, g_State.Scissor); read(GL_VIEWPORT, g_State.Viewport);
            read(GL_BLEND_SRC_RGB, &g_State.SrcRGB); read(GL_BLEND_DST_RGB, &g_State.DstRGB); read(GL_BLEND_SRC_ALPHA, &g_State.SrcAlpha);
            read(GL_BLEND_DST_ALPHA, &g_State.DstAlpha); read(GL_BLEND_EQUATION_RGB, &g_State.EquationRGB); read(GL_BLEND_EQUATION_ALPHA, &g_State.EquationAlpha);
            GLint bound = 0;
            read(GL_CURRENT_PROGRAM, &bound); g_Program = (GLuint)bound;
            read(GL_DRAW_FRAMEBUFFER_BINDING, &bound); g_DrawFbo = (GLuint)bound;
            read(GL_READ_FRAMEBUFFER_BINDING, &bound); g_ReadFbo = (GLuint)bound;
    #define CQ_GUARD(fn, w) if (glad_##fn && glad_##fn != &W_##w) { w_##w = glad_##fn; glad_##fn = &W_##w; }
            CQ_GUARD(glGetIntegerv, GetIntegerv); CQ_GUARD(glGetBooleanv, GetBooleanv); glad_glIsProgram = &W_IsProgram; CQ_GUARD(glCreateProgram, CreateProgram);
            CQ_GUARD(glCullFace, CullFace); CQ_GUARD(glDepthFunc, DepthFunc); CQ_GUARD(glDepthMask, DepthMask); CQ_GUARD(glActiveTexture, ActiveTexture);
            CQ_GUARD(glScissor, Scissor); CQ_GUARD(glViewport, Viewport); CQ_GUARD(glBlendFunc, BlendFunc); CQ_GUARD(glBlendFuncSeparate, BlendFuncSeparate);
            CQ_GUARD(glBlendEquation, BlendEquation); CQ_GUARD(glBlendEquationSeparate, BlendEquationSeparate);
            CQ_GUARD(glFramebufferTexture2D, FramebufferTexture2D); CQ_GUARD(glFramebufferTextureLayer, FramebufferTextureLayer);
            CQ_GUARD(glFramebufferRenderbuffer, FramebufferRenderbuffer); CQ_GUARD(glCheckFramebufferStatus, CheckFramebufferStatus);
            CQ_GUARD(glRenderbufferStorage, RenderbufferStorage); CQ_GUARD(glRenderbufferStorageMultisample, RenderbufferStorageMultisample);
            CQ_GUARD(glTexImage3D, TexImage3D); CQ_GUARD(glDeleteTextures, DeleteTextures); CQ_GUARD(glDeleteRenderbuffers, DeleteRenderbuffers);
    #undef CQ_GUARD
        }

        void InstallWebGLGuards()
        {
    #define CQ_GUARD(fn, w) if (glad_##fn && glad_##fn != &W_##w) { w_##w = glad_##fn; glad_##fn = &W_##w; }
            CQ_GUARD(glCreateShader, CreateShader); CQ_GUARD(glShaderSource, ShaderSource); CQ_GUARD(glCompileShader, CompileShader); CQ_GUARD(glGetShaderiv, GetShaderiv);
            CQ_GUARD(glGetShaderInfoLog, GetShaderInfoLog); CQ_GUARD(glAttachShader, AttachShader); CQ_GUARD(glDetachShader, DetachShader);
            CQ_GUARD(glDeleteShader, DeleteShader); CQ_GUARD(glLinkProgram, LinkProgram); CQ_GUARD(glGetProgramiv, GetProgramiv);
            CQ_GUARD(glGetProgramInfoLog, GetProgramInfoLog);
            w_GetFragDataLocation = glad_glGetFragDataLocation;
            CQ_GUARD(glUseProgram, UseProgram); CQ_GUARD(glDeleteProgram, DeleteProgram); CQ_GUARD(glBindFramebuffer, BindFramebuffer);
            CQ_GUARD(glDeleteFramebuffers, DeleteFramebuffers); CQ_GUARD(glDrawArrays, DrawArrays); CQ_GUARD(glDrawElements, DrawElements);
            CQ_GUARD(glDrawArraysInstanced, DrawArraysInstanced); CQ_GUARD(glDrawElementsInstanced, DrawElementsInstanced);
            CQ_GUARD(glDrawRangeElements, DrawRangeElements);
    #undef CQ_GUARD
        }
    }
#endif

#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__) && !defined(__QNX__) && !defined(__OHOS__)
    // CQ_GL_FEEDBACK=1 (debugging only, off by default): before every draw, the textures the current program samples are compared
    // with the textures attached to the bound draw framebuffer. A texture that is sampled while it is attached is a rendering feedback
    // loop (OpenGL 4.6, 9.3.1: undefined results); each program / attachment combination is reported once in the log with its program
    // label, the attachment and whether the draw can write to it
    namespace FeedbackCheck
    {
        PFNGLDRAWARRAYSPROC o_DrawArrays = nullptr;
        PFNGLDRAWELEMENTSPROC o_DrawElements = nullptr;
        PFNGLDRAWARRAYSINSTANCEDPROC o_DrawArraysInstanced = nullptr;
        PFNGLDRAWELEMENTSINSTANCEDPROC o_DrawElementsInstanced = nullptr;
        PFNGLDRAWRANGEELEMENTSPROC o_DrawRangeElements = nullptr;
        PFNGLDRAWELEMENTSBASEVERTEXPROC o_DrawElementsBaseVertex = nullptr;
        PFNGLDRAWELEMENTSINSTANCEDBASEVERTEXPROC o_DrawElementsInstancedBaseVertex = nullptr;
        PFNGLMULTIDRAWELEMENTSPROC o_MultiDrawElements = nullptr;
        PFNGLDRAWELEMENTSINDIRECTPROC o_DrawElementsIndirect = nullptr;
        PFNGLMULTIDRAWELEMENTSINDIRECTPROC o_MultiDrawElementsIndirect = nullptr;

        struct Sampler { GLint Location; GLenum Binding; std::string Name; };
        std::unordered_map<GLuint, std::vector<Sampler>> s_Programs;
        std::unordered_map<std::string, int> s_Reported;

        GLenum BindingFor(GLenum type)
        {
            switch (type)
            {
                case GL_SAMPLER_2D: case GL_SAMPLER_2D_SHADOW: case GL_INT_SAMPLER_2D: case GL_UNSIGNED_INT_SAMPLER_2D: return GL_TEXTURE_BINDING_2D;
                case GL_SAMPLER_2D_ARRAY: case GL_SAMPLER_2D_ARRAY_SHADOW: case GL_INT_SAMPLER_2D_ARRAY: case GL_UNSIGNED_INT_SAMPLER_2D_ARRAY: return GL_TEXTURE_BINDING_2D_ARRAY;
                case GL_SAMPLER_2D_MULTISAMPLE: case GL_INT_SAMPLER_2D_MULTISAMPLE: case GL_UNSIGNED_INT_SAMPLER_2D_MULTISAMPLE: return GL_TEXTURE_BINDING_2D_MULTISAMPLE;
                case GL_SAMPLER_CUBE: case GL_SAMPLER_CUBE_SHADOW: return GL_TEXTURE_BINDING_CUBE_MAP;
                case GL_SAMPLER_3D: return GL_TEXTURE_BINDING_3D;
                default: return 0;
            }
        }

        const std::vector<Sampler>& SamplersOf(GLuint program)
        {
            auto it = s_Programs.find(program);
            if (it != s_Programs.end())
                return it->second;
            std::vector<Sampler> list;
            GLint count = 0;
            glad_glGetProgramiv(program, GL_ACTIVE_UNIFORMS, &count);
            for (GLint i = 0; i < count; ++i)
            {
                char name[256];
                GLsizei len = 0;
                GLint size = 0;
                GLenum type = 0;
                glad_glGetActiveUniform(program, (GLuint)i, sizeof(name), &len, &size, &type, name);
                const GLenum binding = BindingFor(type);
                if (!binding)
                    continue;
                for (GLint e = 0; e < size; ++e)
                {
                    std::string n = name;
                    if (size > 1)
                    {
                        if (const size_t b = n.find('['); b != std::string::npos)
                            n = n.substr(0, b);
                        n += "[" + std::to_string(e) + "]";
                    }
                    const GLint loc = glad_glGetUniformLocation(program, n.c_str());
                    if (loc >= 0)
                        list.push_back({ loc, binding, n });
                }
            }
            return s_Programs.emplace(program, std::move(list)).first->second;
        }

        // The fragment outputs (locations) a program writes, cached per program
        std::unordered_map<GLuint, unsigned> s_Outputs;
        unsigned OutputMaskOf(GLuint program)
        {
            auto it = s_Outputs.find(program);
            if (it != s_Outputs.end())
                return it->second;
            unsigned mask = 0;
            GLint count = 0;
            glad_glGetProgramInterfaceiv(program, GL_PROGRAM_OUTPUT, GL_ACTIVE_RESOURCES, &count);
            for (GLint i = 0; i < count; ++i)
            {
                const GLenum prop = GL_LOCATION;
                GLint loc = -1;
                glad_glGetProgramResourceiv(program, GL_PROGRAM_OUTPUT, (GLuint)i, 1, &prop, 1, nullptr, &loc);
                if (loc >= 0 && loc < 8)
                    mask |= 1u << loc;
            }
            return s_Outputs.emplace(program, mask).first->second;
        }

        // A colour draw buffer that is enabled (attachment present, colour writes on) while the program writes no output at that location
        // is undefined in OpenGL (4.6, 17.4.1) and, with some drivers (radeonsi before Mesa 26.1: spi_shader_col_format), wrong
        void CheckOutputs(GLuint program, GLint fb)
        {
            if (!program || !fb)
                return;
            const unsigned written = OutputMaskOf(program);
            for (GLint d = 0; d < 8; ++d)
            {
                GLint buf = GL_NONE;
                glad_glGetIntegerv(GL_DRAW_BUFFER0 + d, &buf);
                if ((GLenum)buf == GL_NONE || (written >> d & 1u))
                    continue;
                GLint type = GL_NONE;
                glad_glGetNamedFramebufferAttachmentParameteriv((GLuint)fb, (GLenum)buf, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
                if (type == GL_NONE)
                    continue;
                GLboolean cm[4] = {};
                glad_glGetBooleani_v(GL_COLOR_WRITEMASK, (GLuint)d, cm);
                if (!(cm[0] || cm[1] || cm[2] || cm[3]))
                    continue;
                char label[128] = {};
                if (glad_glGetObjectLabel)
                    glad_glGetObjectLabel(GL_PROGRAM, program, sizeof(label), nullptr, label);
                const std::string key = std::string("out|") + label + "|" + std::to_string(d) + "|" + std::to_string(written);
                if (s_Reported[key]++ == 0)
                    CQ_CORE_WARN("GL output mismatch: program '{0}' writes outputs 0x{1:x} but draw buffer {2} (framebuffer {3}) is enabled with colour writes on", label, written, d, fb);
            }
        }

        void Check()
        {
            GLint program = 0, fb = 0;
            glad_glGetIntegerv(GL_CURRENT_PROGRAM, &program);
            glad_glGetIntegerv(GL_DRAW_FRAMEBUFFER_BINDING, &fb);
            CheckOutputs((GLuint)program, fb);
            if (!program || !fb)
                return;
            struct Attachment { GLenum Point; GLint Texture; };
            Attachment attached[10];
            int numAttached = 0;
            const GLenum points[10] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2, GL_COLOR_ATTACHMENT3, GL_COLOR_ATTACHMENT4,
                                        GL_COLOR_ATTACHMENT5, GL_COLOR_ATTACHMENT6, GL_COLOR_ATTACHMENT7, GL_DEPTH_ATTACHMENT, GL_STENCIL_ATTACHMENT };
            for (GLenum point : points)
            {
                GLint type = GL_NONE, name = 0;
                glad_glGetNamedFramebufferAttachmentParameteriv((GLuint)fb, point, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_TYPE, &type);
                if (type != GL_TEXTURE)
                    continue;
                glad_glGetNamedFramebufferAttachmentParameteriv((GLuint)fb, point, GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &name);
                attached[numAttached++] = { point, name };
            }
            if (!numAttached)
                return;
            GLint active = GL_TEXTURE0;
            glad_glGetIntegerv(GL_ACTIVE_TEXTURE, &active);
            for (const Sampler& smp : SamplersOf((GLuint)program))
            {
                GLint unit = 0;
                glad_glGetUniformiv((GLuint)program, smp.Location, &unit);
                glad_glActiveTexture(GL_TEXTURE0 + (GLenum)unit);
                GLint tex = 0;
                glad_glGetIntegerv(smp.Binding, &tex);
                if (!tex)
                    continue;
                for (int a = 0; a < numAttached; ++a)
                {
                    if (attached[a].Texture != tex)
                        continue;
                    bool writes = false;
                    if (attached[a].Point == GL_DEPTH_ATTACHMENT)
                    {
                        GLboolean mask = GL_FALSE;
                        glad_glGetBooleanv(GL_DEPTH_WRITEMASK, &mask);
                        writes = mask == GL_TRUE;
                    }
                    else if (attached[a].Point == GL_STENCIL_ATTACHMENT)
                    {
                        GLint wm = 0;
                        glad_glGetIntegerv(GL_STENCIL_WRITEMASK, &wm);
                        writes = glad_glIsEnabled(GL_STENCIL_TEST) && wm != 0;
                    }
                    else
                    {
                        for (GLint d = 0; d < 8; ++d)
                        {
                            GLint buf = GL_NONE;
                            glad_glGetIntegerv(GL_DRAW_BUFFER0 + d, &buf);
                            if ((GLenum)buf != attached[a].Point)
                                continue;
                            GLboolean cm[4] = {};
                            glad_glGetBooleani_v(GL_COLOR_WRITEMASK, (GLuint)d, cm);
                            writes = cm[0] || cm[1] || cm[2] || cm[3];
                        }
                    }
                    char label[128] = {};
                    if (glad_glGetObjectLabel)
                        glad_glGetObjectLabel(GL_PROGRAM, (GLuint)program, sizeof(label), nullptr, label);
                    const std::string point = attached[a].Point == GL_DEPTH_ATTACHMENT ? "depth" : attached[a].Point == GL_STENCIL_ATTACHMENT ? "stencil"
                                              : "color" + std::to_string(attached[a].Point - GL_COLOR_ATTACHMENT0);
                    GLint mode = -1;
                    if (const GLint ml = glad_glGetUniformLocation((GLuint)program, "u_Mode"); ml >= 0)
                        glad_glGetUniformiv((GLuint)program, ml, &mode);
                    GLint fmt = 0;
                    glad_glGetTextureLevelParameteriv((GLuint)tex, 0, GL_TEXTURE_INTERNAL_FORMAT, &fmt);
                    const std::string key = std::string(label) + "|" + smp.Name + "|" + point + "|" + (writes ? "w" : "r") + "|" + std::to_string(mode);
                    if (s_Reported[key]++ == 0)
                        CQ_CORE_WARN("GL feedback loop: program '{0}' (u_Mode {1}) sampler {2} (unit {3}) samples the {4} attachment (texture {5}, "
                                     "format 0x{6:x}) of framebuffer {7}; the draw {8} it",
                                     label, mode, smp.Name, unit, point, tex, fmt, fb, writes ? "writes" : "does not write");
                }
            }
            glad_glActiveTexture((GLenum)active);
        }

        void APIENTRY W_DrawArrays(GLenum m, GLint f, GLsizei c) { Check(); o_DrawArrays(m, f, c); }
        void APIENTRY W_DrawElements(GLenum m, GLsizei c, GLenum t, const void* i) { Check(); o_DrawElements(m, c, t, i); }
        void APIENTRY W_DrawArraysInstanced(GLenum m, GLint f, GLsizei c, GLsizei n) { Check(); o_DrawArraysInstanced(m, f, c, n); }
        void APIENTRY W_DrawElementsInstanced(GLenum m, GLsizei c, GLenum t, const void* i, GLsizei n) { Check(); o_DrawElementsInstanced(m, c, t, i, n); }
        void APIENTRY W_DrawRangeElements(GLenum m, GLuint s, GLuint e, GLsizei c, GLenum t, const void* i) { Check(); o_DrawRangeElements(m, s, e, c, t, i); }
        void APIENTRY W_DrawElementsBaseVertex(GLenum m, GLsizei c, GLenum t, const void* i, GLint b) { Check(); o_DrawElementsBaseVertex(m, c, t, i, b); }
        void APIENTRY W_DrawElementsInstancedBaseVertex(GLenum m, GLsizei c, GLenum t, const void* i, GLsizei n, GLint b) { Check(); o_DrawElementsInstancedBaseVertex(m, c, t, i, n, b); }
        void APIENTRY W_MultiDrawElements(GLenum m, const GLsizei* c, GLenum t, const void* const* i, GLsizei n) { Check(); o_MultiDrawElements(m, c, t, i, n); }
        void APIENTRY W_DrawElementsIndirect(GLenum m, GLenum t, const void* i) { Check(); o_DrawElementsIndirect(m, t, i); }
        void APIENTRY W_MultiDrawElementsIndirect(GLenum m, GLenum t, const void* i, GLsizei n, GLsizei s) { Check(); o_MultiDrawElementsIndirect(m, t, i, n, s); }

        void Install()
        {
    #define CQ_FB_WRAP(fn, w) if (glad_##fn && glad_##fn != &W_##w) { o_##w = glad_##fn; glad_##fn = &W_##w; }
            CQ_FB_WRAP(glDrawArrays, DrawArrays); CQ_FB_WRAP(glDrawElements, DrawElements); CQ_FB_WRAP(glDrawArraysInstanced, DrawArraysInstanced);
            CQ_FB_WRAP(glDrawElementsInstanced, DrawElementsInstanced); CQ_FB_WRAP(glDrawRangeElements, DrawRangeElements);
            CQ_FB_WRAP(glDrawElementsBaseVertex, DrawElementsBaseVertex); CQ_FB_WRAP(glDrawElementsInstancedBaseVertex, DrawElementsInstancedBaseVertex);
            CQ_FB_WRAP(glMultiDrawElements, MultiDrawElements); CQ_FB_WRAP(glDrawElementsIndirect, DrawElementsIndirect);
            CQ_FB_WRAP(glMultiDrawElementsIndirect, MultiDrawElementsIndirect);
    #undef CQ_FB_WRAP
            CQ_CORE_WARN("CQ_GL_FEEDBACK: every draw is checked for rendering feedback loops (slow, debugging only)");
        }
    }
#endif

    // Liste 1 item 8: a draw buffer list with an empty (GL_NONE) slot below a bound one. Valid OpenGL, but radeonsi from Mesa 26.1 (88986dcc9)
    // did not write the fragment outputs after the empty slot: native TAA's history and shown image froze while TAA was on, and TAA + NIS showed
    // the separate display target's stale content in the frames of a muzzle flash. The engine's lists have no such gap; every list set is
    // checked here (a few compares per call, a warning on the first one) and the count is read by the automation (expect_drawbuffer_gaps)
    namespace DrawBufferCheck
    {
        PFNGLDRAWBUFFERSPROC o_DrawBuffers = nullptr;
        PFNGLNAMEDFRAMEBUFFERDRAWBUFFERSPROC o_NamedFramebufferDrawBuffers = nullptr;
        std::atomic<unsigned int> s_Gaps{ 0 };

        void Check(GLsizei n, const GLenum* bufs)
        {
            if (!bufs)
                return;
            bool empty = false;
            for (GLsizei i = 0; i < n; ++i)
            {
                if (bufs[i] == GL_NONE)
                    empty = true;
                else if (empty)
                {
                    if (s_Gaps.fetch_add(1) == 0)
                        CQ_CORE_WARN("Draw buffer list with an empty slot below a bound one ({0} slots, slot {1} bound): some drivers lose the outputs after the empty slot", n, i);
                    return;
                }
            }
        }

        void APIENTRY W_DrawBuffers(GLsizei n, const GLenum* bufs)
        {
            Check(n, bufs);
            o_DrawBuffers(n, bufs);
        }

        void APIENTRY W_NamedFramebufferDrawBuffers(GLuint framebuffer, GLsizei n, const GLenum* bufs)
        {
            Check(n, bufs);
            o_NamedFramebufferDrawBuffers(framebuffer, n, bufs);
        }

        // After the profile's own emulations (they stay inside: the ES slot mapping is not the engine's list)
        void Install()
        {
            if (glad_glDrawBuffers && glad_glDrawBuffers != &W_DrawBuffers)
            {
                o_DrawBuffers = glad_glDrawBuffers;
                glad_glDrawBuffers = &W_DrawBuffers;
            }
            if (glad_glNamedFramebufferDrawBuffers && glad_glNamedFramebufferDrawBuffers != &W_NamedFramebufferDrawBuffers)
            {
                o_NamedFramebufferDrawBuffers = glad_glNamedFramebufferDrawBuffers;
                glad_glNamedFramebufferDrawBuffers = &W_NamedFramebufferDrawBuffers;
            }
        }
    }

    unsigned int DrawBufferGapCount() { return DrawBufferCheck::s_Gaps.load(); }

    void OnContextCreated(void* (*getProc)(const char* name))
    {
        const char* version = (const char*)glad_glGetString(GL_VERSION);
        s_Info = Info{};
        s_Info.ES = version && std::strncmp(version, "OpenGL ES", 9) == 0;
        s_WebGL = version && std::strstr(version, "WebGL") != nullptr;
        if (s_Info.ES)
        {
            LoadAllByName(getProc);
            LoadESFunctions(getProc);
            RemoveDesktopFunctions();
        }
        GLint major = 0, minor = 0;
        glad_glGetIntegerv(GL_MAJOR_VERSION, &major);
        glad_glGetIntegerv(GL_MINOR_VERSION, &minor);
        // WebGL does not know the GL_MAJOR_VERSION query (returns 0): from the version text ("OpenGL ES 3.0 (WebGL 2.0
        // ...)", "4.6.0 ...")
        if (major == 0 && version)
        {
            const char* v = version;
            while (*v && (*v < '0' || *v > '9'))
                ++v;
            if (std::sscanf(v, "%d.%d", &major, &minor) != 2)
                major = minor = 0;
        }
        // If the ES request is lower than the context (Mesa gives 3.2 for a 3.0 request), work with the requested
        // version's limits (the WebGL 2 test)
        if (s_Info.ES && major == 3)
        {
            if (s_Requested == Kind::GLES30) minor = 0;
            else if (s_Requested == Kind::GLES31) minor = std::min<GLint>(minor, 1);
        }
        s_Info.Major = major;
        s_Info.Minor = minor;
        if (s_Info.ES && major == 3 && minor < 2)
            RemoveES32Functions();
        s_Info.Description = version ? version : "?";
        // If the profile request is a lower version (e.g. --gl=3.3 compat on a 4.6 driver), test the
        // requested path anyway
        int effective = major * 10 + minor;
        switch (s_Requested)
        {
            case Kind::GL45: effective = std::min(effective, 45); break;
            case Kind::GL41: effective = std::min(effective, 41); break;
            case Kind::GL33: effective = std::min(effective, 33); break;
            default: break;
        }
        if (!s_Info.ES && effective < major * 10 + minor)
            RemoveNewerFunctions(effective);
        // The effective version is the profile's version: on a 4.6 driver --gl=4.1 / 3.3 behave like a real 4.1 (macOS) / 3.3 card (no compute
        // shaders etc.)
        if (!s_Info.ES)
        {
            s_Info.Major = effective / 10;
            s_Info.Minor = effective % 10;
        }
        s_Info.HasDSA = !s_Info.ES && effective >= 45 && glad_glCreateTextures != nullptr;
        if (s_Info.ES)
        {
            s_Info.GLSLES = true;
            s_Info.GLSLVersion = 300 + minor * 10;
            s_Info.UniformBindingLayouts = minor >= 1;
            s_Info.UniformInitializers = false;
            s_Info.MultisampleTextures = minor >= 1;
            s_Info.PolygonMode = false;
        }
        else
        {
            s_Info.GLSLVersion = effective >= 45 ? 450 : effective >= 43 ? 430 : effective >= 42 ? 420 : effective >= 41 ? 410 : 330;
            s_Info.UniformBindingLayouts = effective >= 42;
            if (!s_Info.UniformBindingLayouts && HasExtension("GL_ARB_shading_language_420pack"))
            {
                s_Info.UniformBindingLayouts = true;
                s_Info.Use420Pack = true;
            }
        }

        if (!s_Info.HasDSA)
        {
            o_BindTexture = glad_glBindTexture;
            o_TexImage2D = glad_glTexImage2D;
            o_TexSubImage2D = glad_glTexSubImage2D;
            o_Enable = glad_glEnable;
            o_Disable = glad_glDisable;
            o_IsEnabled = glad_glIsEnabled;
            o_TexStorage2D = glad_glTexStorage2D;
            if (!o_TexStorage2D) Load(o_TexStorage2D, getProc, "glTexStorage2D");
            o_TexParameteri = glad_glTexParameteri;
            if (s_Info.ES)
            {
                s_FloatLinear = HasExtension("GL_OES_texture_float_linear");
                glad_glTexParameteri = &W_TexParameteri;
            }
            Load(o_TexStorage2DMultisample, getProc, "glTexStorage2DMultisample");
            glad_glBindTexture = &W_BindTexture;
            glad_glTexImage2D = &W_TexImage2D;
            glad_glTexSubImage2D = &W_TexSubImage2D;
            glad_glTexStorage2D = &W_TexStorage2D;
            glad_glEnable = &W_Enable;
            glad_glDisable = &W_Disable;
            glad_glIsEnabled = &W_IsEnabled;

            glad_glCreateTextures = &S_CreateTextures;
            glad_glTextureStorage2D = &S_TextureStorage2D;
            glad_glTextureSubImage2D = &S_TextureSubImage2D;
            glad_glTextureParameteri = &S_TextureParameteri;
            glad_glTextureParameterf = &S_TextureParameterf;
            glad_glTextureParameterfv = &S_TextureParameterfv;
            glad_glBindTextureUnit = &S_BindTextureUnit;
            glad_glGenerateTextureMipmap = &S_GenerateTextureMipmap;
            glad_glGetTextureImage = &S_GetTextureImage;
            glad_glGetTextureSubImage = &S_GetTextureSubImage;
            glad_glGetTextureLevelParameteriv = &S_GetTextureLevelParameteriv;
            glad_glCreateBuffers = &S_CreateBuffers;
            glad_glNamedBufferData = &S_NamedBufferData;
            glad_glNamedBufferStorage = &S_NamedBufferStorage;
            glad_glNamedBufferSubData = &S_NamedBufferSubData;
            glad_glCreateVertexArrays = &S_CreateVertexArrays;
            glad_glVertexArrayVertexBuffer = &S_VertexArrayVertexBuffer;
            glad_glVertexArrayAttribFormat = &S_VertexArrayAttribFormat;
            glad_glVertexArrayAttribIFormat = &S_VertexArrayAttribIFormat;
            glad_glVertexArrayAttribBinding = &S_VertexArrayAttribBinding;
            glad_glVertexArrayBindingDivisor = &S_VertexArrayBindingDivisor;
            glad_glEnableVertexArrayAttrib = &S_EnableVertexArrayAttrib;
            glad_glDisableVertexArrayAttrib = &S_DisableVertexArrayAttrib;
            glad_glVertexArrayElementBuffer = &S_VertexArrayElementBuffer;
            glad_glCreateFramebuffers = &S_CreateFramebuffers;
            glad_glNamedFramebufferTexture = &S_NamedFramebufferTexture;
            glad_glNamedFramebufferTextureLayer = &S_NamedFramebufferTextureLayer;
            glad_glNamedFramebufferRenderbuffer = &S_NamedFramebufferRenderbuffer;
            glad_glNamedFramebufferDrawBuffers = &S_NamedFramebufferDrawBuffers;
            glad_glNamedFramebufferDrawBuffer = &S_NamedFramebufferDrawBuffer;
            glad_glNamedFramebufferReadBuffer = &S_NamedFramebufferReadBuffer;
            glad_glBlitNamedFramebuffer = &S_BlitNamedFramebuffer;
            glad_glGetNamedFramebufferAttachmentParameteriv = &S_GetNamedFramebufferAttachmentParameteriv;
            glad_glCheckNamedFramebufferStatus = &S_CheckNamedFramebufferStatus;
            glad_glCreateRenderbuffers = &S_CreateRenderbuffers;
            glad_glNamedRenderbufferStorage = &S_NamedRenderbufferStorage;
            glad_glGetNamedRenderbufferParameteriv = &S_GetNamedRenderbufferParameteriv;
            glad_glCreateSamplers = &S_CreateSamplers;
            glad_glCompressedTextureSubImage2D = &S_CompressedTextureSubImage2D;
            glad_glTextureStorage2DMultisample = &S_TextureStorage2DMultisample;
            if (effective >= 43 && !s_Info.ES)   // only the compute paths call these
            {
                glad_glClearNamedBufferData = &S_ClearNamedBufferData;
                glad_glClearNamedBufferSubData = &S_ClearNamedBufferSubData;
                glad_glGetNamedBufferSubData = &S_GetNamedBufferSubData;
                glad_glCopyNamedBufferSubData = &S_CopyNamedBufferSubData;
            }
            if (effective < 44 || s_Info.ES)
                glad_glClearTexImage = &S_ClearTexImage;
        }
        if (!glad_glCopyImageSubData)   // before OpenGL 4.3 (every Mac) / ES 3.2
            glad_glCopyImageSubData = &S_CopyImageSubDataES;
        if (!glad_glInvalidateFramebuffer)
            glad_glInvalidateFramebuffer = &S_InvalidateFramebufferNoop;
        if (s_Info.ES)
        {
            o_DrawBuffers = glad_glDrawBuffers;
            if (o_DrawBuffers)
                glad_glDrawBuffers = &W_DrawBuffersES;
            glad_glMultiDrawElements = &S_MultiDrawElements;
            glad_glPolygonMode = &S_PolygonModeES;
            glad_glDrawBuffer = &S_DrawBufferES;
            glad_glGetTexImage = &S_GetTexImageES;
            if (!glad_glColorMaski)
                glad_glColorMaski = &S_ColorMaskiES;
            glad_glTexImage2DMultisample = &S_TexImage2DMultisampleES;
            // The reversed depth (Renderer/SceneDepth.h): clip space from 0 to 1
            glad_glClipControl = nullptr;
            if (HasExtension("GL_EXT_clip_control"))
                Load(glad_glClipControl, getProc, "glClipControlEXT");
            // The extension decides, not the address: Android gives one for every function it knows, also when the driver does not have it
            if (HasExtension("GL_EXT_disjoint_timer_query") || HasExtension("GL_EXT_disjoint_timer_query_webgl2"))
            {
                Load(o_QueryCounterEXT, getProc, "glQueryCounterEXT");
                Load(o_GetQueryObjectui64vEXT, getProc, "glGetQueryObjectui64vEXT");
            }
            s_Info.TimerQueries = o_QueryCounterEXT != nullptr && o_GetQueryObjectui64vEXT != nullptr;
            if (HasExtension("GL_EXT_multisampled_render_to_texture"))
            {
                Load(o_FramebufferTexture2DMultisampleEXT, getProc, "glFramebufferTexture2DMultisampleEXT");
                Load(o_RenderbufferStorageMultisampleEXT, getProc, "glRenderbufferStorageMultisampleEXT");
            }
            s_Info.TileResolve = o_FramebufferTexture2DMultisampleEXT != nullptr && o_RenderbufferStorageMultisampleEXT != nullptr;
            glad_glQueryCounter = &S_QueryCounterES;
            glad_glGetQueryObjectui64v = &S_GetQueryObjectui64vES;
            glad_glGetQueryObjectiv = &S_GetQueryObjectivES;
            if (minor < 2)
            {
                glad_glDebugMessageCallback = &S_DebugMessageCallbackNoop;
                glad_glDebugMessageControl = &S_DebugMessageControlNoop;
            }
            else
            {
                Load(glad_glDebugMessageCallback, getProc, "glDebugMessageCallback");
                Load(glad_glDebugMessageControl, getProc, "glDebugMessageControl");
            }
        }
        else if (!glad_glMultiDrawElements)
            glad_glMultiDrawElements = &S_MultiDrawElements;
        if (!glad_glTextureBarrier && !s_Info.ES && HasExtension("GL_NV_texture_barrier"))
            Load(glad_glTextureBarrier, getProc, "glTextureBarrierNV");   // macOS (4.1)
        s_Info.TextureBarrier = glad_glTextureBarrier != nullptr;
        if (!s_Info.TextureBarrier)
            glad_glTextureBarrier = &S_TextureBarrierNoop;
        if (!glad_glDebugMessageCallback) glad_glDebugMessageCallback = &S_DebugMessageCallbackNoop;
        if (!glad_glDebugMessageControl) glad_glDebugMessageControl = &S_DebugMessageControlNoop;

        if (!glad_glClipControl && !s_Info.ES && HasExtension("GL_ARB_clip_control"))
            Load(glad_glClipControl, getProc, "glClipControl");   // before 4.5
        s_Info.ClipControl = glad_glClipControl != nullptr;   // (before the stubs of the missing functions)
#if defined(__EMSCRIPTEN__)
        // Emscripten finds these names in WebGL 1's EXT_disjoint_timer_query first: in a browser without that extension the first query ended the
        // player ("Cannot read properties of null (reading 'createQueryEXT')"). WebGL 2 has queries of its own
        glad_glGenQueries = &emscripten_glGenQueries;
        glad_glDeleteQueries = &emscripten_glDeleteQueries;
        glad_glIsQuery = &emscripten_glIsQuery;
        glad_glBeginQuery = &emscripten_glBeginQuery;
        glad_glEndQuery = &emscripten_glEndQuery;
        glad_glGetQueryiv = &emscripten_glGetQueryiv;
        glad_glGetQueryObjectuiv = &emscripten_glGetQueryObjectuiv;
        InstallWebGLGuards();
        InstallStateMirror();
        if (const int stubs = InstallMissingStubs(); stubs > 0)
            CQ_CORE_INFO("WebGL 2: {0} desktop OpenGL functions are unavailable (calls are ignored with a warning)", stubs);
#endif
        CQ_CORE_INFO("OpenGL profile: {0} (requested {1}), GLSL target {2}{3}{4}", s_Info.Description, KindName(s_Requested), s_Info.GLSLVersion,
                     s_Info.GLSLES ? " es" : "", s_Info.HasDSA ? "" : ", DSA emulated");
        DrawBufferCheck::Install();
#if !defined(__EMSCRIPTEN__) && !defined(__ANDROID__) && !defined(__QNX__) && !defined(__OHOS__)
        if (const char* fbCheck = std::getenv("CQ_GL_FEEDBACK"); fbCheck && fbCheck[0] == '1' && !s_Info.ES)
            FeedbackCheck::Install();
#endif
    }

    const Info& Current() { return s_Info; }

    void FramebufferTexture2DMultisample(unsigned int target, unsigned int attachment, unsigned int texture, int samples)
    {
        if (o_FramebufferTexture2DMultisampleEXT)
            o_FramebufferTexture2DMultisampleEXT(target, attachment, GL_TEXTURE_2D, texture, 0, samples);
    }

    void TileRenderbufferStorage(int samples, unsigned int format, int width, int height)
    {
        if (o_RenderbufferStorageMultisampleEXT)
            o_RenderbufferStorageMultisampleEXT(GL_RENDERBUFFER, samples, format, width, height);
    }

    bool RawComputeShaders()
    {
        // The WebGPU layer reports desktop GL 4.6 but translates no compute shaders yet
        return !s_Info.ES && s_Info.Major * 10 + s_Info.Minor >= 43 && RendererAPI::GetBackend() != RendererAPI::Backend::WebGPU;
    }

    const char* ImGuiGLSLVersion()
    {
        if (s_Info.ES) return "#version 300 es";
        if (s_Info.GLSLVersion < 410) return "#version 330 core";
        return "#version 410";
    }
}
