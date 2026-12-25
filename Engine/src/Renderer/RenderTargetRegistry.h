#pragma once

#include "Core/Base/Base.h"
#include "Renderer/RHI/Texture.h"

#include <memory>
#include <string>

// Camera render targets (Godot SubViewport / Unity RenderTexture): the texture path "rt://Name" gives this
// texture in every texture field (Mesh Renderer, Sprite, UI Raw Image, material, decal). The texture
// object is fixed; when the size changes the GL texture inside it is renewed, so all users holding it stay
// current.
namespace Conqueror
{
    class CQ_API RenderTargetTexture : public Texture2D
    {
    public:
        explicit RenderTargetTexture(const std::string& name);
        ~RenderTargetTexture() override;

        uint32_t GetWidth() const override { return m_Width; }
        uint32_t GetHeight() const override { return m_Height; }
        uint32_t GetRendererID() const override { return m_Texture; }
        const std::string& GetPath() const override { return m_Path; }
        void SetData(void*, uint32_t) override {}
        void Bind(uint32_t slot = 0) const override;
        bool operator==(const Texture& other) const override { return GetRendererID() == other.GetRendererID(); }
        uint64_t GetMemoryBytes() const override { return (uint64_t)m_Width * m_Height * 4; }
        std::string GetFormatName() const override { return "RGBA8 (render target)"; }
        uint32_t GetSamplerKey() const override;

        const std::string& GetName() const { return m_Name; }
        // For targets from an asset the path = the asset file (a saved scene / material loads the asset when
        // reopened)
        void SetPath(const std::string& path) override { m_Path = path; }
        // Reallocate if the size differs (the contents turn black)
        void Resize(uint32_t width, uint32_t height);
        // The framebuffer drawing into this texture (the tone-mapping resolve writes here)
        uint32_t GetFramebuffer() const { return m_Framebuffer; }
        // 313: mipmaps (Unity RenderTexture useMipMap + autoGenerateMips): when on, minification samples trilinearly, UpdateMipmaps
        // generates them after every draw
        void SetMipmaps(bool on);
        void UpdateMipmaps();
        // Wrap mode: repeat, or clamp to the edge (default)
        void SetRepeat(bool on);
        // How many times it was drawn (automation / diagnostics)
        uint64_t RenderCount = 0;

    private:
        void Release();

        std::string m_Name, m_Path;
        uint32_t m_Texture = 0, m_Framebuffer = 0;
        uint32_t m_Width = 0, m_Height = 0;
        bool m_Mipmaps = false, m_Repeat = false;
    };

    namespace RenderTargetRegistry
    {
        // "rt://Name" or just "Name"; created as 4x4 black if missing (the camera sizes it on the first draw)
        CQ_API std::shared_ptr<RenderTargetTexture> Acquire(const std::string& name);
        CQ_API std::shared_ptr<RenderTargetTexture> Find(const std::string& name);
        // Does the path point at a render target ("…rt://Name"), the name if so
        CQ_API bool ParsePath(const std::string& path, std::string& outName);
        CQ_API void Clear();

        // Render Texture asset (.cqrt, Unity Render Texture): name = the file name, the size in the file. Dragged
        // into any texture slot and the "Target Texture" slot of the Render Target component.
        constexpr const char* AssetExtension = ".cqrt";
        constexpr const char* CanvasExtension = ".cqcanvasrt";   // Canvas Render Target: drawn from a script
        CQ_API bool IsAsset(const std::string& path);
        CQ_API bool ReadAsset(const std::string& path, std::string& outName, int& outWidth, int& outHeight);
        CQ_API bool WriteAsset(const std::string& path, int width, int height);
    }
}
