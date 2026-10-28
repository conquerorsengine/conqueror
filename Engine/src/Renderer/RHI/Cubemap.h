#pragma once

#include "Core/Base/Base.h"
#include <string>
#include <memory>

namespace Conqueror
{
    class CQ_API Cubemap
    {
    public:
        virtual ~Cubemap() = default;

        virtual void Bind(uint32_t slot = 0) const = 0;
        virtual void Unbind() const = 0;

        virtual uint32_t GetRendererID() const = 0;
        virtual uint32_t GetWidth() const = 0;
        virtual uint32_t GetHeight() const = 0;
        virtual const std::string& GetPath() const = 0;
        // Source path (e.g. .cqcubemap): the scene stores this path, reloading reads the same asset
        virtual void SetPath(const std::string& path) { (void)path; }

        // Create a cubemap from an HDR equirectangular texture; a .cqcubemap asset may be given too (faces or
        // panorama)
        static std::shared_ptr<Cubemap> CreateFromEquirectangular(const std::string& path, uint32_t resolution = 512);
        
        // Create a cubemap from 6 separate textures
        static std::shared_ptr<Cubemap> CreateFromFaces(const std::string faces[6]);
    };
}
