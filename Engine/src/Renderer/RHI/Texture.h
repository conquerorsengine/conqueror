#pragma once

#include "Core/Base/Base.h"
#include "Renderer/RHI/TextureSettings.h"

#include <string>
#include <unordered_map>
#include <memory>

namespace Conqueror
{
    class CQ_API Texture
    {
    public:
        virtual ~Texture() = default;

        virtual uint32_t GetWidth() const = 0;
        virtual uint32_t GetHeight() const = 0;
        virtual uint32_t GetRendererID() const = 0;
        virtual const std::string& GetPath() const = 0;

        virtual void SetData(void* data, uint32_t size) = 0;

        virtual void Bind(uint32_t slot = 0) const = 0;

        virtual bool operator==(const Texture& other) const = 0;

        // Details (texture inspector / statistics)
        virtual uint32_t GetMipLevels() const { return 1; }
        // The filter / wrap / anisotropy state as one number: textures with the same key can share a sampler (Renderer2D's slot groups)
        virtual uint32_t GetSamplerKey() const { return 0; }
        virtual uint64_t GetMemoryBytes() const { return 0; }
        virtual std::string GetFormatName() const { return {}; }
        virtual uint32_t GetSourceWidth() const { return GetWidth(); }
        virtual uint32_t GetSourceHeight() const { return GetHeight(); }
        virtual uint32_t GetSourceChannels() const { return 4; }
        virtual const TextureImportSettings& GetImportSettings() const
        {
            static const TextureImportSettings s_Default;
            return s_Default;
        }
        // Reload in place from the file and the .meta settings (the same object, a new GPU texture)
        virtual bool Reload() { return false; }
        // Load the contents from another file without changing the path (GetPath) (localisation Remaps: the counterpart
        // file by language)
        virtual bool ReloadFrom(const std::string& file) { (void)file; return false; }
        // The source file was deleted: the contents become a transparent 1x1 (in Unity a texture with a missing
        // reference does not show), the path is kept
        virtual void SetMissing() {}
        // The source file was moved / renamed in the editor (394): the same object reports the new path (the contents
        // do not change)
        virtual void SetPath(const std::string& path) { (void)path; }
        // Texture Streaming (Unity Mipmap Streaming, Streaming Mipmaps at import): the most detailed mip level on the GPU
        // (0 = full size) and the texture's coarsest level. The width / height are always the full size
        virtual bool IsStreamed() const { return false; }
        virtual int GetStreamingLevel() const { return 0; }
        virtual int GetStreamingMaxLevel() const { return 0; }
        virtual bool StreamDropTo(int level) { (void)level; return false; }
    };

    // The key of a sampler state given with OpenGL's names (Texture::GetSamplerKey)
    inline uint32_t TextureSamplerKey(uint32_t minFilter, uint32_t magFilter, uint32_t wrap, float anisotropy)
    {
        return 0x80000000u | ((minFilter & 0x1FFu) << 22) | ((magFilter & 1u) << 21) | ((wrap & 0xFFFFu) << 5) | ((uint32_t)anisotropy & 31u);
    }

    class CQ_API Texture2D : public Texture
    {
    public:
        static std::shared_ptr<Texture2D> Create(uint32_t width, uint32_t height);
        static std::shared_ptr<Texture2D> Create(const std::string& path);
        /// a compressed image buffer stb supports (FBX/Assimp embedded)
        static std::shared_ptr<Texture2D> CreateFromCompressedImageMemory(const unsigned char* data, uint32_t byteSize);
        /// an uncompressed Assimp embedded texture (BGRA)
        static std::shared_ptr<Texture2D> CreateFromRawBGRA(uint32_t width, uint32_t height, const unsigned char* bgraPixels);
        // A small preview (Content Browser, 272): independently of the image import settings it is downscaled with an sRGB-correct
        // filter (Mitchell) so the longest side is maxSize, and uploaded with a mip chain. When a Sprite / UI image without mipmaps
        // was itself drawn at 60-160 pixels, the sampling stayed sparse and the thumbnail looked dotted. nullptr for a format that
        // cannot be decoded
        static std::shared_ptr<Texture2D> CreateThumbnail(const std::string& path, uint32_t maxSize);

        static void ClearCache() { s_Cache.clear(); }
        // 394: a file or folder was moved / renamed in the editor: the cached textures (and the changed-file check) follow the
        // new path, the shared texture objects in the scene and the materials do not go empty. oldPath / newPath absolute
        static void OnFileMoved(const std::string& oldPath, const std::string& newPath);
        // Refresh a cached (loaded) texture in place: when the import settings change all users are updated
        static bool ReloadFromDisk(const std::string& path);
        // Checks the source files of the loaded textures (the editor calls it): a changed file is reloaded in place,
        // the texture of a deleted file goes empty, a file that comes back is reloaded. The number of changed textures
        static int CheckFileChanges(int slice = 0, int slices = 1);   // only the files of one slice (a file always has the same one): spreads the work over frames
        static std::unordered_map<std::string, std::weak_ptr<Texture2D>>& GetCache() { return s_Cache; }

    private:
        static inline std::unordered_map<std::string, std::weak_ptr<Texture2D>> s_Cache;
    };
}
