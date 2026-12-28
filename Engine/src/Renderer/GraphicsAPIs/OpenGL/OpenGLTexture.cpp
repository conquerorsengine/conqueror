#include "OpenGLTexture.h"
#include "Core/Tiering/QualitySettings.h"
#include "Renderer/Renderer.h"
#include "Core/Logging/Log.h"
#include "Core/Utils/FileSystem.h"
#include "Renderer/TextureStreaming.h"

#include <stb_image.h>
#include <stb_image_resize2.h>
// The Crunch decoder (the implementation is in crnlib's crn_decomp.cpp)
#define CRND_HEADER_FILE_ONLY
#include <crn_decomp.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <vector>
#include "Renderer/StbFlip.h"

namespace Conqueror
{
    namespace
    {
        uint32_t MipCount(uint32_t w, uint32_t h)
        {
            uint32_t levels = 1;
            uint32_t m = std::max(w, h);
            while (m > 1)
            {
                m >>= 1;
                ++levels;
            }
            return levels;
        }

        // Unity's Mipmap Filtering "Kaiser" (as NVIDIA Texture Tools: a sinc windowed by a Kaiser window, width 3 texels of the smaller
        // level, alpha 4). Separable, the source index wraps / mirrors / clamps like the texture's wrap mode; the result is clamped to
        // 0..255 (the sinc's negative lobes ring at hard edges)
        float BesselI0(float x)
        {
            float sum = 1.0f, term = 1.0f;
            const float q = x * x * 0.25f;
            for (int k = 1; k < 30; ++k)
            {
                term *= q / (float)(k * k);
                sum += term;
                if (term < sum * 1e-7f)
                    break;
            }
            return sum;
        }

        float KaiserWeight(float x)
        {
            constexpr float kWidth = 3.0f, kAlpha = 4.0f;
            const float ax = std::fabs(x);
            if (ax >= kWidth)
                return 0.0f;
            const float px = 3.14159265f * x;
            const float sinc = ax < 1e-5f ? 1.0f : std::sin(px) / px;
            const float r = x / kWidth;
            return sinc * BesselI0(kAlpha * std::sqrt(std::max(0.0f, 1.0f - r * r))) / BesselI0(kAlpha);
        }

        int WrapIndex(int i, int n, TextureWrap wrap)
        {
            if (wrap == TextureWrap::Repeat)
                return ((i % n) + n) % n;
            if (wrap == TextureWrap::Mirror)
            {
                const int period = 2 * n;
                int m = ((i % period) + period) % period;
                return m < n ? m : period - 1 - m;
            }
            return std::clamp(i, 0, n - 1);
        }

        // One axis: n -> m texels (m = max(1, n / 2)); data is rows x n x comps (floats), out rows x m x comps
        void KaiserAxis(const std::vector<float>& in, int rows, int n, int m, int comps, int strideIn, int strideOut, int stepIn, int stepOut,
                        TextureWrap wrap, std::vector<float>& out)
        {
            const float scale = (float)n / (float)m;
            for (int o = 0; o < m; ++o)
            {
                const float centre = ((float)o + 0.5f) * scale;
                const int j0 = (int)std::floor(centre - 3.0f * scale), j1 = (int)std::ceil(centre + 3.0f * scale);
                float wsum = 0.0f;
                std::vector<std::pair<int, float>> taps;
                for (int j = j0; j <= j1; ++j)
                {
                    const float w = KaiserWeight(((float)j + 0.5f - centre) / scale);
                    if (w != 0.0f)
                    {
                        taps.emplace_back(WrapIndex(j, n, wrap), w);
                        wsum += w;
                    }
                }
                for (auto& t : taps)
                    t.second /= wsum;
                for (int r = 0; r < rows; ++r)
                    for (int c = 0; c < comps; ++c)
                    {
                        float v = 0.0f;
                        for (const auto& t : taps)
                            v += in[(size_t)r * strideIn + (size_t)t.first * stepIn + c] * t.second;
                        out[(size_t)r * strideOut + (size_t)o * stepOut + c] = v;
                    }
            }
        }

        // The next level of an 8-bit image (w x h x comps) with the Kaiser filter
        void KaiserDownsample(const std::vector<float>& src, uint32_t w, uint32_t h, int comps, TextureWrap wrap, std::vector<float>& dst,
                              uint32_t& ow, uint32_t& oh)
        {
            ow = std::max(1u, w / 2);
            oh = std::max(1u, h / 2);
            std::vector<float> tmp((size_t)ow * h * comps);
            // Rows: x axis
            if (ow != w)
                KaiserAxis(src, (int)h, (int)w, (int)ow, comps, (int)(w * comps), (int)(ow * comps), comps, comps, wrap, tmp);
            else
                tmp = src;
            dst.assign((size_t)ow * oh * comps, 0.0f);
            if (oh != h)
                // Columns: y axis (a "row" here is one column x; its texels are a stride of ow * comps apart)
                KaiserAxis(tmp, (int)ow, (int)h, (int)oh, comps, comps, comps, (int)(ow * comps), (int)(ow * comps), wrap, dst);
            else
                dst = tmp;
        }

        void TrackMemory(uint64_t& tracked, uint64_t bytes)
        {
            auto& stat = Renderer::GetStats().TextureMemory;
            stat = std::max(0.0f, stat - (float)tracked / (1024.0f * 1024.0f));
            tracked = bytes;
            stat += (float)bytes / (1024.0f * 1024.0f);
        }

        bool ReadFile(const std::filesystem::path& path, std::vector<uint8_t>& out)
        {
            std::ifstream stream(path, std::ios::binary | std::ios::ate);
            if (!stream)
                return false;
            std::streamsize size = stream.tellg();
            if (size <= 0)
                return false;
            stream.seekg(0, std::ios::beg);
            out.resize((size_t)size);
            return (bool)stream.read(reinterpret_cast<char*>(out.data()), size);
        }

        // A tangent-space normal map from a greyscale (or RGB-averaged) height (Sobel)
        void HeightToNormals(std::vector<uint8_t>& rgba, uint32_t w, uint32_t h, float bumpiness)
        {
            std::vector<float> height((size_t)w * h);
            for (size_t i = 0; i < height.size(); ++i)
                height[i] = (rgba[i * 4 + 0] + rgba[i * 4 + 1] + rgba[i * 4 + 2]) / (3.0f * 255.0f);
            auto H = [&](int x, int y) {
                x = (x % (int)w + (int)w) % (int)w;
                y = (y % (int)h + (int)h) % (int)h;
                return height[(size_t)y * w + x];
            };
            for (uint32_t y = 0; y < h; ++y)
                for (uint32_t x = 0; x < w; ++x)
                {
                    float dx = (H(x + 1, y - 1) + 2.0f * H(x + 1, y) + H(x + 1, y + 1)) - (H(x - 1, y - 1) + 2.0f * H(x - 1, y) + H(x - 1, y + 1));
                    float dy = (H(x - 1, y + 1) + 2.0f * H(x, y + 1) + H(x + 1, y + 1)) - (H(x - 1, y - 1) + 2.0f * H(x, y - 1) + H(x + 1, y - 1));
                    float nx = -dx * bumpiness, ny = -dy * bumpiness, nz = 1.0f;
                    float len = std::sqrt(nx * nx + ny * ny + nz * nz);
                    uint8_t* p = &rgba[((size_t)y * w + x) * 4];
                    p[0] = (uint8_t)std::lround((nx / len * 0.5f + 0.5f) * 255.0f);
                    p[1] = (uint8_t)std::lround((ny / len * 0.5f + 0.5f) * 255.0f);
                    p[2] = (uint8_t)std::lround((nz / len * 0.5f + 0.5f) * 255.0f);
                    p[3] = 255;
                }
        }
    }

    namespace
    {
        // An 8-bit image: decode (stbi), normal generation, MaxSize downscale, Format / Compression. CPU only (no GL
        // calls): the texture streaming background thread uses the same path. tw / th: the target size (the MaxSize limit)
        bool DecodeLDR(const unsigned char* bytes, size_t size, const TextureImportSettings& settings, int channels, uint32_t tw, uint32_t th,
                       std::vector<uint8_t>& pixels, int& comps, GLenum& internalFormat, GLenum& dataFormat)
        {
            int w = 0, h = 0, got = 0;
            // 8 bit: 1/2-channel (grey, grey+alpha) images are expanded to RGBA
            const int wanted = channels == 3 ? 3 : 4;
            stbi_uc* data = stbi_load_from_memory(bytes, (int)size, &w, &h, &got, wanted);
            if (!data)
                return false;
            pixels.assign(data, data + (size_t)w * h * wanted);
            stbi_image_free(data);
            comps = wanted;
            if (settings.Type == TextureType::NormalMap && settings.NormalFromGrayscale)
            {
                if (comps == 3)
                {
                    std::vector<uint8_t> rgba((size_t)w * h * 4);
                    for (size_t i = 0; i < (size_t)w * h; ++i)
                    {
                        rgba[i * 4 + 0] = pixels[i * 3 + 0];
                        rgba[i * 4 + 1] = pixels[i * 3 + 1];
                        rgba[i * 4 + 2] = pixels[i * 3 + 2];
                        rgba[i * 4 + 3] = 255;
                    }
                    pixels.swap(rgba);
                    comps = 4;
                }
                HeightToNormals(pixels, (uint32_t)w, (uint32_t)h, settings.Bumpiness);
            }
            if (tw != (uint32_t)w || th != (uint32_t)h)
            {
                std::vector<uint8_t> scaled((size_t)tw * th * comps);
                // Colour textures are sRGB-encoded: scaling in linear space (normal maps are linear). Resize Algorithm: Mitchell or Bilinear
                stbir_resize(pixels.data(), w, h, 0, scaled.data(), (int)tw, (int)th, 0, comps == 4 ? STBIR_RGBA : STBIR_RGB,
                             settings.Type == TextureType::NormalMap ? STBIR_TYPE_UINT8 : STBIR_TYPE_UINT8_SRGB, STBIR_EDGE_CLAMP,
                             settings.Resize == TextureResizeAlgorithm::Bilinear ? STBIR_FILTER_TRIANGLE : STBIR_FILTER_MITCHELL);
                pixels.swap(scaled);
            }
            // Format and Compression (Import Settings): the GPU format
            const size_t pixelCount = (size_t)tw * th;
            if (settings.Format == TextureFormatChoice::R8)
            {
                std::vector<uint8_t> red(pixelCount);
                for (size_t i = 0; i < pixelCount; ++i)
                    red[i] = pixels[i * (size_t)comps];
                pixels.swap(red);
                comps = 1;
                internalFormat = GL_R8;
                dataFormat = GL_RED;
                return true;
            }
            if (settings.Format == TextureFormatChoice::RGB24 && comps == 4)
            {
                std::vector<uint8_t> rgb(pixelCount * 3);
                for (size_t i = 0; i < pixelCount; ++i)
                    for (int k = 0; k < 3; ++k)
                        rgb[i * 3 + (size_t)k] = pixels[i * 4 + (size_t)k];
                pixels.swap(rgb);
                comps = 3;
            }
            else if (settings.Format == TextureFormatChoice::RGBA32 && comps == 3)
            {
                std::vector<uint8_t> rgba(pixelCount * 4, 255);
                for (size_t i = 0; i < pixelCount; ++i)
                    for (int k = 0; k < 3; ++k)
                        rgba[i * 4 + (size_t)k] = pixels[i * 3 + (size_t)k];
                pixels.swap(rgba);
                comps = 4;
            }
            internalFormat = comps == 3 ? GL_RGB8 : GL_RGBA8;
            dataFormat = comps == 3 ? GL_RGB : GL_RGBA;
            if (settings.Format == TextureFormatChoice::Automatic && settings.Compression != TextureCompression::None)
            {
                bool hasAlpha = false;
                if (comps == 4)
                    for (size_t i = 0; i < pixelCount && !hasAlpha; ++i)
                        hasAlpha = pixels[i * 4 + 3] != 255;
                // The driver compresses while uploading; stays uncompressed if there is no
                // extension
                if (settings.Compression == TextureCompression::HighQuality && (GLAD_GL_VERSION_4_2 || GLAD_GL_ARB_texture_compression_bptc))
                    internalFormat = GL_COMPRESSED_RGBA_BPTC_UNORM;
                else if (GLAD_GL_EXT_texture_compression_s3tc)
                    internalFormat = hasAlpha ? GL_COMPRESSED_RGBA_S3TC_DXT5_EXT : GL_COMPRESSED_RGB_S3TC_DXT1_EXT;
            }
            return true;
        }

        // Texture streaming: shrink from the full-size image to the size of mip level "level" (w >> level) (colour in sRGB
        // linear space)
        void DownscaleLevel(std::vector<uint8_t>& pixels, uint32_t& w, uint32_t& h, int comps, int level, bool linearData)
        {
            if (level <= 0)
                return;
            const uint32_t nw = std::max(1u, w >> level), nh = std::max(1u, h >> level);
            std::vector<uint8_t> scaled((size_t)nw * nh * (size_t)comps);
            const stbir_pixel_layout layout = comps == 4 ? STBIR_RGBA : comps == 3 ? STBIR_RGB : STBIR_1CHANNEL;
            stbir_resize(pixels.data(), (int)w, (int)h, 0, scaled.data(), (int)nw, (int)nh, 0, layout,
                         linearData ? STBIR_TYPE_UINT8 : STBIR_TYPE_UINT8_SRGB, STBIR_EDGE_CLAMP, STBIR_FILTER_BOX);
            pixels.swap(scaled);
            w = nw;
            h = nh;
        }

        // The target size: the MaxSize limit (the aspect ratio is kept)
        void TargetSize(int w, int h, const TextureImportSettings& settings, uint32_t& tw, uint32_t& th)
        {
            tw = (uint32_t)w;
            th = (uint32_t)h;
            const uint32_t maxSize = (uint32_t)std::max(32, settings.MaxSize);
            if (std::max(tw, th) > maxSize)
            {
                float k = (float)maxSize / (float)std::max(tw, th);
                tw = std::max(1u, (uint32_t)std::lround(tw * k));
                th = std::max(1u, (uint32_t)std::lround(th * k));
            }
        }
    }

    bool OpenGLTexture2D::DecodeStreamingLevel(const std::string& path, const TextureImportSettings& settings, int level, StreamingPixels& out)
    {
        std::vector<uint8_t> bytes;
        if (!ReadFile(path, bytes))
            return false;
        // Background thread: the flip flag specific to this thread (other loaders change the global flag)
        const StbFlipScope stbFlip(true);
        int w = 0, h = 0, channels = 0;
        if (!stbi_info_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &channels))
            return false;
        if (stbi_is_hdr_from_memory(bytes.data(), (int)bytes.size()) || stbi_is_16_bit_from_memory(bytes.data(), (int)bytes.size()))
            return false;
        uint32_t tw = 0, th = 0;
        TargetSize(w, h, settings, tw, th);
        GLenum internalFormat = GL_RGBA8, dataFormat = GL_RGBA;
        if (!DecodeLDR(bytes.data(), bytes.size(), settings, channels, tw, th, out.Pixels, out.Comps, internalFormat, dataFormat))
            return false;
        out.Width = tw;
        out.Height = th;
        DownscaleLevel(out.Pixels, out.Width, out.Height, out.Comps, level, settings.Type == TextureType::NormalMap || out.Comps == 1);
        out.InternalFormat = (uint32_t)internalFormat;
        out.DataFormat = (uint32_t)dataFormat;
        out.Level = level;
        return true;
    }

    // ------------------------------------------------------------------ Loading

    // DXT1 / DXT5 blocks as RGBA8 pixels, for the drivers without these formats (Direct3D, Vulkan and Metal through the OpenGL translation, phones, the
    // web). A game made with Crunch has only the .crn in its folder: its textures were white there
    static void UnpackBlocks(const std::vector<uint8_t>& blocks, bool dxt5, uint32_t width, uint32_t height, std::vector<uint8_t>& rgba)
    {
        rgba.resize((size_t)width * height * 4);
        const uint8_t* block = blocks.data();
        for (uint32_t by = 0; by < height; by += 4)
            for (uint32_t bx = 0; bx < width; bx += 4, block += dxt5 ? 16 : 8)
            {
                uint32_t alpha[8] = { 255, 255, 255, 255, 255, 255, 255, 255 };
                uint64_t alphaIndices = 0;
                if (dxt5)
                {
                    const uint32_t a0 = alpha[0] = block[0], a1 = alpha[1] = block[1];
                    for (uint32_t i = 1; i < 7; ++i)
                        alpha[i + 1] = a0 > a1 ? ((7 - i) * a0 + i * a1 + 3) / 7 : i < 5 ? ((5 - i) * a0 + i * a1 + 2) / 5 : i == 5 ? 0 : 255;
                    for (int i = 0; i < 6; ++i)
                        alphaIndices |= (uint64_t)block[2 + i] << (8 * i);
                }
                const uint8_t* color = dxt5 ? block + 8 : block;
                const uint32_t c0 = color[0] | color[1] << 8, c1 = color[2] | color[3] << 8;
                const uint32_t indices = color[4] | color[5] << 8 | color[6] << 16 | (uint32_t)color[7] << 24;
                uint32_t palette[4][3];
                for (int e = 0; e < 2; ++e)
                {
                    const uint32_t c = e ? c1 : c0, red = c >> 11, green = c >> 5 & 63, blue = c & 31;
                    palette[e][0] = red << 3 | red >> 2;
                    palette[e][1] = green << 2 | green >> 4;
                    palette[e][2] = blue << 3 | blue >> 2;
                }
                for (int k = 0; k < 3; ++k)
                {
                    const uint32_t a = palette[0][k], b = palette[1][k];
                    const bool four = dxt5 || c0 > c1;
                    palette[2][k] = four ? (2 * a + b + 1) / 3 : (a + b + 1) / 2;
                    palette[3][k] = four ? (a + 2 * b + 1) / 3 : 0;
                }
                for (uint32_t y = 0; y < 4 && by + y < height; ++y)
                    for (uint32_t x = 0; x < 4 && bx + x < width; ++x)
                    {
                        const uint32_t i = y * 4 + x;
                        const uint32_t* c = palette[indices >> (2 * i) & 3];
                        uint8_t* out = &rgba[((size_t)(by + y) * width + bx + x) * 4];
                        out[0] = (uint8_t)c[0];
                        out[1] = (uint8_t)c[1];
                        out[2] = (uint8_t)c[2];
                        out[3] = (uint8_t)alpha[alphaIndices >> (3 * i) & 7];
                    }
            }
    }

    bool OpenGLTexture2D::LoadCrunched(const std::vector<uint8_t>& data)
    {
        crnd::crn_texture_info info;
        if (data.empty() || !crnd::crnd_get_texture_info(data.data(), (crnd::uint32)data.size(), &info))
            return false;
        const bool dxt5 = info.m_format == cCRNFmtDXT5, dxt1 = info.m_format == cCRNFmtDXT1;
        if ((!dxt1 && !dxt5) || info.m_faces != 1)
            return false;
        const bool native = GLAD_GL_EXT_texture_compression_s3tc != 0;
        crnd::crnd_unpack_context ctx = crnd::crnd_unpack_begin(data.data(), (crnd::uint32)data.size());
        if (!ctx)
            return false;
        Release();
        m_Width = m_SourceWidth = info.m_width;
        m_Height = m_SourceHeight = info.m_height;
        m_SourceChannels = dxt5 ? 4 : 3;
        // The same as the other loads: a linear format, the sRGB decode in the shader
        m_InternalFormat = !native ? GL_RGBA8 : dxt5 ? GL_COMPRESSED_RGBA_S3TC_DXT5_EXT : GL_COMPRESSED_RGB_S3TC_DXT1_EXT;
        m_DataFormat = dxt5 || !native ? GL_RGBA : GL_RGB;
        m_DataType = GL_UNSIGNED_BYTE;
        m_MipLevels = m_Settings.Mipmaps ? std::max(1u, info.m_levels) : 1u;
        m_Streamed = false;
        m_StreamLevel = 0;
        TextureStreaming::Unregister(this);
        glCreateTextures(GL_TEXTURE_2D, 1, &m_RendererID);
        glTextureStorage2D(m_RendererID, (GLsizei)m_MipLevels, m_InternalFormat, (GLsizei)m_Width, (GLsizei)m_Height);
        const uint32_t blockBytes = dxt5 ? 16u : 8u;
        std::vector<uint8_t> level, pixels;
        bool ok = true;
        for (uint32_t l = 0; l < m_MipLevels && ok; ++l)
        {
            const uint32_t lw = std::max(1u, m_Width >> l), lh = std::max(1u, m_Height >> l);
            const uint32_t rowPitch = ((lw + 3) / 4) * blockBytes, size = rowPitch * ((lh + 3) / 4);
            level.resize(size);
            void* dst = level.data();
            ok = crnd::crnd_unpack_level(ctx, &dst, size, rowPitch, l);
            if (ok && !native)
            {
                UnpackBlocks(level, dxt5, lw, lh, pixels);
                glTextureSubImage2D(m_RendererID, (GLint)l, 0, 0, (GLsizei)lw, (GLsizei)lh, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            }
            else if (ok)
                glCompressedTextureSubImage2D(m_RendererID, (GLint)l, 0, 0, (GLsizei)lw, (GLsizei)lh, m_InternalFormat, (GLsizei)size, level.data());
        }
        crnd::crnd_unpack_end(ctx);
        if (!ok)
        {
            Release();
            return false;
        }
        ApplySampler();
        m_BytesPerPixel = native ? 1 : 4;
        UpdateMemory(m_Width, m_Height);
        return true;
    }

    bool OpenGLTexture2D::LoadEncoded(const unsigned char* bytes, size_t size)
    {
        const StbFlipScope stbFlip(true);
        int w = 0, h = 0, channels = 0;
        if (!stbi_info_from_memory(bytes, (int)size, &w, &h, &channels))
        {
            const char* why = stbi_failure_reason();
            CQ_CORE_ERROR("Texture decode failed: {0} ({1})", m_Path.empty() ? std::string("<memory>") : m_Path, why ? why : "unknown");
            return false;
        }
        m_SourceWidth = (uint32_t)w;
        m_SourceHeight = (uint32_t)h;
        m_SourceChannels = (uint32_t)channels;

        uint32_t tw = 0, th = 0;
        TargetSize(w, h, m_Settings, tw, th);
        const bool resize = tw != (uint32_t)w || th != (uint32_t)h;
        // HDR / 16-bit textures are not streamed (loaded in full)
        m_Streamed = false;
        m_StreamLevel = 0;

        if (stbi_is_hdr_from_memory(bytes, (int)size))
        {
            // HDR (.hdr): 16-bit floating point
            float* data = stbi_loadf_from_memory(bytes, (int)size, &w, &h, &channels, 4);
            if (!data)
                return false;
            std::vector<float> pixels(data, data + (size_t)w * h * 4);
            stbi_image_free(data);
            if (resize)
            {
                std::vector<float> scaled((size_t)tw * th * 4);
                stbir_resize_float_linear(pixels.data(), w, h, 0, scaled.data(), (int)tw, (int)th, 0, STBIR_RGBA);
                pixels.swap(scaled);
            }
            Upload(pixels.data(), tw, th, GL_RGBA16F, GL_RGBA, GL_FLOAT, 8);
            return true;
        }
        if (stbi_is_16_bit_from_memory(bytes, (int)size))
        {
            // 16 bit (height maps): full precision with RGBA16
            stbi_us* data = stbi_load_16_from_memory(bytes, (int)size, &w, &h, &channels, 4);
            if (!data)
                return false;
            std::vector<uint16_t> pixels(data, data + (size_t)w * h * 4);
            stbi_image_free(data);
            if (resize)
            {
                std::vector<uint16_t> scaled((size_t)tw * th * 4);
                stbir_resize(pixels.data(), w, h, 0, scaled.data(), (int)tw, (int)th, 0, STBIR_RGBA, STBIR_TYPE_UINT16, STBIR_EDGE_CLAMP,
                             STBIR_FILTER_DEFAULT);
                pixels.swap(scaled);
            }
            Upload(pixels.data(), tw, th, GL_RGBA16, GL_RGBA, GL_UNSIGNED_SHORT, 8);
            return true;
        }

        // 8 bit: decoding and all conversions in DecodeLDR (the texture streaming background thread uses the same
        // path)
        std::vector<uint8_t> pixels;
        int comps = 4;
        GLenum internalFormat = GL_RGBA8, dataFormat = GL_RGBA;
        if (!DecodeLDR(bytes, size, m_Settings, channels, tw, th, pixels, comps, internalFormat, dataFormat))
            return false;
        // Texture Streaming (Streaming Mipmaps): only the coarsest allowed mip level is loaded, TextureStreaming brings what
        // the cameras need later. The width / height stay the full size (like Unity's texture.width)
        const bool streamable = !m_Path.empty() && m_Settings.StreamingMipmaps && m_Settings.Mipmaps;
        const int level = streamable ? TextureStreaming::InitialLevel(tw, th) : 0;
        uint32_t lw = tw, lh = th;
        DownscaleLevel(pixels, lw, lh, comps, level, m_Settings.Type == TextureType::NormalMap || comps == 1);
        Upload(pixels.data(), lw, lh, internalFormat, dataFormat, GL_UNSIGNED_BYTE, (uint32_t)comps);
        m_Width = tw;
        m_Height = th;
        m_Streamed = streamable;
        m_StreamLevel = level;
        if (streamable)
            TextureStreaming::Register(this);
        else
            TextureStreaming::Unregister(this);
        return true;
    }

    void OpenGLTexture2D::Upload(const void* pixels, uint32_t width, uint32_t height, GLenum internalFormat, GLenum dataFormat, GLenum type,
                                 uint32_t bytesPerPixel)
    {
        Release();
        m_Width = width;
        m_Height = height;
        m_InternalFormat = internalFormat;
        m_DataFormat = dataFormat;
        m_DataType = type;
        m_MipLevels = m_Settings.Mipmaps ? MipCount(width, height) : 1;

        glCreateTextures(GL_TEXTURE_2D, 1, &m_RendererID);
        glTextureStorage2D(m_RendererID, (GLsizei)m_MipLevels, internalFormat, (GLsizei)width, (GLsizei)height);
        // Row alignment (RGB8 / odd widths)
        GLint previousAlign = 4;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlign);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTextureSubImage2D(m_RendererID, 0, 0, 0, (GLsizei)width, (GLsizei)height, dataFormat, type, pixels);
        if (m_MipLevels > 1 && m_Settings.MipFilter == MipmapFilter::Kaiser && type == GL_UNSIGNED_BYTE && bytesPerPixel >= 1 && bytesPerPixel <= 4)
        {
            // Unity Mipmap Filtering: Kaiser (each level from the one above, as NVIDIA Texture Tools does)
            const int comps = (int)bytesPerPixel;
            std::vector<float> level((size_t)width * height * comps), next;
            const uint8_t* src = static_cast<const uint8_t*>(pixels);
            for (size_t i = 0; i < level.size(); ++i)
                level[i] = (float)src[i];
            uint32_t lw = width, lh = height;
            std::vector<uint8_t> bytes;
            for (uint32_t m = 1; m < m_MipLevels; ++m)
            {
                uint32_t nw = 0, nh = 0;
                KaiserDownsample(level, lw, lh, comps, m_Settings.Wrap, next, nw, nh);
                bytes.resize(next.size());
                for (size_t i = 0; i < next.size(); ++i)
                    bytes[i] = (uint8_t)std::clamp((int)std::lround(next[i]), 0, 255);
                glTextureSubImage2D(m_RendererID, (GLint)m, 0, 0, (GLsizei)nw, (GLsizei)nh, dataFormat, type, bytes.data());
                level.swap(next);
                lw = nw;
                lh = nh;
            }
        }
        else if (m_MipLevels > 1)
            glGenerateTextureMipmap(m_RendererID);
        glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlign);
        ApplySampler();
        m_BytesPerPixel = bytesPerPixel;
        UpdateMemory(width, height);
    }

    void OpenGLTexture2D::UpdateMemory(uint32_t width, uint32_t height)
    {
        uint64_t bytes = (uint64_t)width * height * m_BytesPerPixel;
        if (m_MipLevels > 1)
            bytes = bytes * 4 / 3;   // a full mip chain ~ 33 % extra
        GLint compressed = GL_FALSE;
        glGetTextureLevelParameteriv(m_RendererID, 0, GL_TEXTURE_COMPRESSED, &compressed);
        if (compressed == GL_TRUE)
        {
            // Compressed: the real size from the driver
            bytes = 0;
            for (uint32_t level = 0; level < m_MipLevels; ++level)
            {
                GLint size = 0;
                glGetTextureLevelParameteriv(m_RendererID, (GLint)level, GL_TEXTURE_COMPRESSED_IMAGE_SIZE, &size);
                bytes += (uint64_t)std::max(size, 0);
            }
        }
        TrackMemory(m_MemoryBytes, bytes);
    }

    // ------------------------------------------------------------------ Texture Streaming

    bool OpenGLTexture2D::StreamDropTo(int level)
    {
        // A coarser level: the old texture's lower mips are copied on the GPU into the new (smaller) storage (no disk
        // read, instant)
        if (!m_Streamed || !m_RendererID || level <= m_StreamLevel)
            return false;
        const int delta = level - m_StreamLevel;
        if ((uint32_t)delta >= m_MipLevels)
            return false;
        const uint32_t nw = std::max(1u, m_Width >> level), nh = std::max(1u, m_Height >> level);
        const uint32_t levels = std::min(MipCount(nw, nh), m_MipLevels - (uint32_t)delta);
        GLuint id = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &id);
        glTextureStorage2D(id, (GLsizei)levels, m_InternalFormat, (GLsizei)nw, (GLsizei)nh);
        for (uint32_t k = 0; k < levels; ++k)
        {
            const GLsizei lw = (GLsizei)std::max(1u, nw >> k), lh = (GLsizei)std::max(1u, nh >> k);
            glCopyImageSubData(m_RendererID, GL_TEXTURE_2D, (GLint)(k + (uint32_t)delta), 0, 0, 0, id, GL_TEXTURE_2D, (GLint)k, 0, 0, 0, lw, lh, 1);
        }
        glDeleteTextures(1, &m_RendererID);
        m_RendererID = id;
        m_MipLevels = levels;
        m_StreamLevel = level;
        ApplySampler();
        UpdateMemory(nw, nh);
        return true;
    }

    void OpenGLTexture2D::StreamUpload(const StreamingPixels& pixels)
    {
        // A more detailed level: the image decoded in the background is uploaded; the width / height stay
        // the full size
        if (!m_Streamed || pixels.Pixels.empty())
            return;
        const uint32_t fullW = m_Width, fullH = m_Height;
        Upload(pixels.Pixels.data(), pixels.Width, pixels.Height, (GLenum)pixels.InternalFormat, (GLenum)pixels.DataFormat, GL_UNSIGNED_BYTE,
               (uint32_t)pixels.Comps);
        m_Width = fullW;
        m_Height = fullH;
        m_StreamLevel = pixels.Level;
    }

    int OpenGLTexture2D::GetStreamingMaxLevel() const
    {
        return m_Streamed ? (int)MipCount(m_Width, m_Height) - 1 : 0;
    }

    void OpenGLTexture2D::ApplySampler()
    {
        if (!m_RendererID)
            return;
        GLenum minFilter = GL_LINEAR, magFilter = GL_LINEAR;
        switch (m_Settings.Filter)
        {
            case TextureFilter::Point:
                magFilter = GL_NEAREST;
                minFilter = m_MipLevels > 1 ? GL_NEAREST_MIPMAP_NEAREST : GL_NEAREST;
                break;
            case TextureFilter::Bilinear:
                minFilter = m_MipLevels > 1 ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR;
                break;
            default:
                minFilter = m_MipLevels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR;
                break;
        }
        glTextureParameteri(m_RendererID, GL_TEXTURE_MIN_FILTER, (GLint)minFilter);
        glTextureParameteri(m_RendererID, GL_TEXTURE_MAG_FILTER, (GLint)magFilter);
        GLenum wrap = m_Settings.Wrap == TextureWrap::Clamp ? GL_CLAMP_TO_EDGE : m_Settings.Wrap == TextureWrap::Mirror ? GL_MIRRORED_REPEAT : GL_REPEAT;
        glTextureParameteri(m_RendererID, GL_TEXTURE_WRAP_S, (GLint)wrap);
        glTextureParameteri(m_RendererID, GL_TEXTURE_WRAP_T, (GLint)wrap);
        m_SamplerKey = TextureSamplerKey(minFilter, magFilter, wrap, 1.0f);
        // Anisotropic filtering: sharpness on slanted surfaces (only with a mip chain and non-point
        // filtering)
        if (m_MipLevels > 1 && m_Settings.Filter != TextureFilter::Point && m_Settings.Anisotropy > 1 &&
            (GLAD_GL_VERSION_4_6 || GLAD_GL_ARB_texture_filter_anisotropic || GLAD_GL_EXT_texture_filter_anisotropic))
        {
            GLfloat maxAniso = 1.0f;
            glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY, &maxAniso);
            // The quality level's upper limit for anisotropic filtering
            const GLfloat qualityAniso = (GLfloat)std::max(QualitySettings::GetPreset().AnisotropicFiltering, 1);
            const GLfloat anisotropy = std::min(std::min((GLfloat)m_Settings.Anisotropy, maxAniso), qualityAniso);
            glTextureParameterf(m_RendererID, GL_TEXTURE_MAX_ANISOTROPY, anisotropy);
            m_SamplerKey = TextureSamplerKey(minFilter, magFilter, wrap, anisotropy);
        }
    }

    void OpenGLTexture2D::Release()
    {
        if (m_RendererID)
        {
            glDeleteTextures(1, &m_RendererID);
            m_RendererID = 0;
        }
    }

    std::string OpenGLTexture2D::GetFormatName() const
    {
        switch (m_InternalFormat)
        {
            case GL_RGBA8: return "RGBA8";
            case GL_RGB8: return "RGB8";
            case GL_RGBA16: return "RGBA16";
            case GL_RGBA16F: return "RGBA16F (HDR)";
            case GL_R8: return "R8";
            case GL_COMPRESSED_RGB_S3TC_DXT1_EXT: return "RGB Compressed DXT1|BC1";
            case GL_COMPRESSED_RGBA_S3TC_DXT5_EXT: return "RGBA Compressed DXT5|BC3";
            case GL_COMPRESSED_RGBA_BPTC_UNORM: return "RGBA Compressed BC7";
            default: return "Unknown";
        }
    }

    void OpenGLTexture2D::SetMissing()
    {
        m_Streamed = false;
        m_StreamLevel = 0;
        TextureStreaming::Unregister(this);
        const uint32_t clear = 0u;
        const bool mips = m_Settings.Mipmaps;
        m_Settings.Mipmaps = false;
        Upload(&clear, 1, 1, GL_RGBA8, GL_RGBA, GL_UNSIGNED_BYTE, 4);
        m_Settings.Mipmaps = mips;
        CQ_CORE_WARN("[Texture] Source file missing: {0}", m_Path);
    }

    bool OpenGLTexture2D::Reload()
    {
        if (m_Path.empty())
            return false;
        TextureImportSettings::Load(m_Path, m_Settings);
        m_Settings = m_Settings.ForPlatform(TextureImportSettings::CurrentPlatform());
        std::vector<uint8_t> bytes;
        // Like the constructor, the Crunched "<image>.crn" first: the single source in a project with the original image
        // removed and in a game build
        {
            std::error_code ec;
            const std::string crn = m_Path + ".crn";
            if (std::filesystem::is_regular_file(crn, ec))
            {
                if (ReadFile(crn, bytes) && LoadCrunched(bytes))
                {
                    CQ_CORE_INFO("[Texture] Reimported {0} ({1}x{2}, {3} mips, crunched)", std::filesystem::path(crn).filename().string(), m_Width, m_Height,
                                 m_MipLevels);
                    return true;
                }
                CQ_CORE_WARN("Crunched texture could not be loaded, using the image: {0}", crn);
                bytes.clear();
            }
        }
        if (!ReadFile(m_Path, bytes))
        {
            CQ_CORE_ERROR("Texture reload failed: {0}", m_Path);
            return false;
        }
        bool ok = LoadEncoded(bytes.data(), bytes.size());
        if (ok)
            CQ_CORE_INFO("[Texture] Reimported {0} ({1}x{2}, {3} mips, {4})", std::filesystem::path(m_Path).filename().string(), m_Width, m_Height,
                         m_MipLevels, TextureImportSettings::FilterName(m_Settings.Filter));
        return ok;
    }

    bool OpenGLTexture2D::ReloadFrom(const std::string& file)
    {
        if (file.empty())
            return false;
        // The counterpart file's own import settings; texture streaming off (streaming would read the mip levels from the original
        // file in GetPath)
        TextureImportSettings settings;
        TextureImportSettings::Load(file, settings);
        settings = settings.ForPlatform(TextureImportSettings::CurrentPlatform());
        settings.StreamingMipmaps = false;
        std::vector<uint8_t> bytes;
        if (!ReadFile(file, bytes))
        {
            CQ_CORE_ERROR("Texture remap failed: {0}", file);
            return false;
        }
        const TextureImportSettings previous = m_Settings;
        m_Settings = settings;
        if (!LoadEncoded(bytes.data(), bytes.size()))
        {
            m_Settings = previous;
            return false;
        }
        return true;
    }

    // ------------------------------------------------------------------ Constructors

    OpenGLTexture2D::OpenGLTexture2D(uint32_t width, uint32_t height)
        : m_Width(width > 0 ? width : 1), m_Height(height > 0 ? height : 1)   // GL does not accept a zero-size texture
    {
        // A texture filled at run time (a white pixel, render target previews): no mips, clamp to edge
        m_Settings = TextureImportSettings::DefaultsFor(TextureType::UI);
        m_Settings.Filter = TextureFilter::Bilinear;
        m_SourceWidth = m_Width;
        m_SourceHeight = m_Height;
        m_InternalFormat = GL_RGBA8;
        m_DataFormat = GL_RGBA;
        m_MipLevels = 1;
        glCreateTextures(GL_TEXTURE_2D, 1, &m_RendererID);
        glTextureStorage2D(m_RendererID, 1, m_InternalFormat, m_Width, m_Height);
        ApplySampler();
        TrackMemory(m_MemoryBytes, (uint64_t)m_Width * m_Height * 4);
    }

    OpenGLTexture2D::OpenGLTexture2D(const std::string& path)
    {
        namespace fs = std::filesystem;
        std::string resolved = FileSystem::ResolveResourcePath(path);
        fs::path filePath = fs::path(resolved).lexically_normal();
        m_Path = filePath.string();

        std::error_code ec;
        // A Crunched texture (game build): "<image>.crn" first; the original image is not in the build if Read/Write
        // is off
        {
            fs::path crn = filePath;
            crn += ".crn";
            if (fs::is_regular_file(crn, ec))
            {
                if (fs::path canonical = fs::weakly_canonical(filePath, ec); !ec)
                    m_Path = canonical.string();
                TextureImportSettings::Load(m_Path, m_Settings);
                m_Settings = m_Settings.ForPlatform(TextureImportSettings::CurrentPlatform());
                std::vector<uint8_t> crnBytes;
                if (ReadFile(crn.string(), crnBytes) && LoadCrunched(crnBytes))
                    return;
                CQ_CORE_WARN("Crunched texture could not be loaded, using the image: {0}", crn.string());
            }
        }
        if (!fs::is_regular_file(filePath, ec))
        {
            CQ_CORE_ERROR("Texture file not found: {0}", m_Path);
            return;
        }
        fs::path canonical = fs::weakly_canonical(filePath, ec);
        if (!ec)
            m_Path = canonical.string();

        TextureImportSettings::Load(m_Path, m_Settings);
        m_Settings = m_Settings.ForPlatform(TextureImportSettings::CurrentPlatform());
        std::vector<uint8_t> bytes;
        if (!ReadFile(m_Path, bytes))
        {
            CQ_CORE_ERROR("Texture file could not be read: {0}", m_Path);
            return;
        }
        LoadEncoded(bytes.data(), bytes.size());
    }

    OpenGLTexture2D::OpenGLTexture2D(const unsigned char* imageBytes, uint32_t byteLength)
    {
        // A texture embedded in a model: the default settings (mip chain, trilinear)
        if (!LoadEncoded(imageBytes, byteLength))
            CQ_CORE_ERROR("Failed to decode texture from embedded memory ({0} bytes)", byteLength);
    }

    OpenGLTexture2D::OpenGLTexture2D(uint32_t width, uint32_t height, const unsigned char* bgraPixels)
    {
        m_SourceWidth = width;
        m_SourceHeight = height;
        Upload(bgraPixels, width, height, GL_RGBA8, GL_BGRA, GL_UNSIGNED_BYTE, 4);
    }

    OpenGLTexture2D::~OpenGLTexture2D()
    {
        TextureStreaming::Unregister(this);
        Release();
        TrackMemory(m_MemoryBytes, 0);
    }

    void OpenGLTexture2D::SetData(void* data, [[maybe_unused]] uint32_t size)
    {
        if (!m_RendererID)
            return;
        GLint previousAlign = 4;
        glGetIntegerv(GL_UNPACK_ALIGNMENT, &previousAlign);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        glTextureSubImage2D(m_RendererID, 0, 0, 0, m_Width, m_Height, m_DataFormat, m_DataType, data);
        glPixelStorei(GL_UNPACK_ALIGNMENT, previousAlign);
        if (m_MipLevels > 1)
            glGenerateTextureMipmap(m_RendererID);
    }

    void OpenGLTexture2D::Bind(uint32_t slot) const
    {
        if (!m_RendererID)
            return;
        glBindTextureUnit(slot, m_RendererID);
    }

    std::shared_ptr<Texture2D> Texture2D::CreateThumbnail(const std::string& path, uint32_t maxSize)
    {
        if (Renderer::GetAPI() != RendererAPI::API::OpenGL || maxSize == 0)
            return nullptr;
        int w = 0, h = 0, comps = 0;
        // The thumbnail is loaded flipped (drawn with v reversed on the card); does not look at the setting the
        // previous load left (278)
        const StbFlipScope stbFlip(true);
        stbi_uc* data = stbi_load(path.c_str(), &w, &h, &comps, 4);
        if (!data || w <= 0 || h <= 0)
        {
            if (data)
                stbi_image_free(data);
            return nullptr;
        }
        const float scale = std::min(1.0f, (float)maxSize / (float)std::max(w, h));
        const int tw = std::max(1, (int)std::lround(w * scale)), th = std::max(1, (int)std::lround(h * scale));
        std::vector<uint8_t> pixels((size_t)tw * th * 4);
        if (tw != w || th != h)
            stbir_resize(data, w, h, 0, pixels.data(), tw, th, 0, STBIR_RGBA, STBIR_TYPE_UINT8_SRGB, STBIR_EDGE_CLAMP, STBIR_FILTER_MITCHELL);
        else
            std::memcpy(pixels.data(), data, pixels.size());
        stbi_image_free(data);
        for (size_t i = 0; i < pixels.size(); i += 4)
            std::swap(pixels[i], pixels[i + 2]);   // RGBA -> BGRA
        // Default settings: a mip chain + a trilinear filter (shrinks nicely when the card size changes
        // too)
        auto tex = std::make_shared<OpenGLTexture2D>((uint32_t)tw, (uint32_t)th, pixels.data());
        if (!tex->GetRendererID())
            return nullptr;
        return tex;
    }
}
