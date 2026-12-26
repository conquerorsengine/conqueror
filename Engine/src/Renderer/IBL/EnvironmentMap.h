#pragma once

#include "Core/Base/Base.h"

#include <glm/glm.hpp>
#include <array>
#include <cstdint>
#include <memory>

namespace Conqueror
{
    struct ProceduralSkySettings
    {
        glm::vec3 SunDirection = glm::vec3(-0.4f, -0.8f, -0.3f); // the direction the light travels
        glm::vec3 SunColor = glm::vec3(1.0f, 0.96f, 0.9f);
        float SunIntensity = 1.0f;
        glm::vec3 ZenithColor = glm::vec3(0.16f, 0.36f, 0.78f);
        glm::vec3 HorizonColor = glm::vec3(0.65f, 0.78f, 0.92f);
        glm::vec3 GroundColor = glm::vec3(0.30f, 0.28f, 0.26f);
        float Turbidity = 2.0f;

        // Physical atmosphere (Sky Atmosphere): Rayleigh + Mie + ozone single scattering
        bool Physical = false;
        float Rayleigh = 1.0f;
        float Mie = 1.0f;
        float MieAnisotropy = 0.8f;
        float Ozone = 1.0f;
        float SunDisk = 1.0f;
        glm::vec3 GroundAlbedo = glm::vec3(0.12f);

        bool operator==(const ProceduralSkySettings& o) const;
        // The two skies look nearly the same: a step of a sky that changes gradually (the sun within 10 degrees), not a jump to another one
        bool SmallStep(const ProceduralSkySettings& o) const;
    };

    // Image-based lighting data:
    //  - diffuse: L2 spherical harmonics (convolved with the cosine lobe, /π)
    //  - specular: a cube map with a mip chain prefiltered with GGX
    //  - BRDF LUT: a 2D table shared by all environments
    class CQ_API EnvironmentMap
    {
    public:
        ~EnvironmentMap();

        // Generates it from an existing HDR cube map (needs a GL context)
        static std::shared_ptr<EnvironmentMap> FromCubemap(uint32_t cubemapID, uint32_t resolution);
        // Draws a procedural sky cube map and generates the IBL from it
        static std::shared_ptr<EnvironmentMap> FromProceduralSky(const ProceduralSkySettings& settings, uint32_t resolution = 128);

        // The same map in nine pieces, for a sky that changes little by little (a moving sun): Continue once a frame with the number of pieces to do (may be a
        // fraction) until it returns 0, the pieces left. Nothing waits for the GPU. In one go it took 29 ms, one long frame eight times a second
        static std::shared_ptr<EnvironmentMap> StartProceduralSky(const ProceduralSkySettings& settings, uint32_t resolution = 128);
        float Continue(float pieces);
        static constexpr int kPieces = 9;

        uint32_t GetPrefilteredID() const { return m_Prefiltered; }
        float GetPrefilteredMaxMip() const { return (float)(m_PrefilteredMips - 1); }
        const std::array<glm::vec3, 9>& GetIrradianceSH() const
        {
            if (m_SHRetries > 0)
                RetrySH();
            return m_SH;
        }
        // The cube to draw as the skybox for the procedural sky (0 if none)
        uint32_t GetSkyCubemapID() const { return m_OwnedSky; }

        static uint32_t GetBRDFLUT();
        static void ReleaseBRDFLUT();   // the next GetBRDFLUT draws it again
        static void Shutdown();

    private:
        EnvironmentMap() = default;
        // false: the read has not brought data yet (on the web the WebGPU read-back is asynchronous, the result comes
        // a frame or two later)
        bool ComputeSH(uint32_t cubemapID, uint32_t resolution);
        void RetrySH() const;
        void Prefilter(uint32_t cubemapID, uint32_t resolution);
        void CreatePrefiltered(uint32_t resolution);
        void PrefilterLevel(uint32_t cubemapID, uint32_t resolution, int mip, int firstFace, int faceCount);
        static uint32_t CreateSky(uint32_t resolution);
        void DrawSky(const ProceduralSkySettings& settings, uint32_t resolution, int firstFace, int faceCount);

        struct Work
        {
            ProceduralSkySettings Settings;
            uint32_t Resolution = 0;
            int Next = 0;
            float Credit = 0.0f;
            uint32_t Copy = 0;   // pixel buffer with the level the ambient light is read from
        };
        std::unique_ptr<Work> m_Work;

        uint32_t m_Prefiltered = 0;
        int m_PrefilteredMips = 1;
        uint32_t m_OwnedSky = 0;
        std::array<glm::vec3, 9> m_SH{};
        // With an asynchronous read-back the SH is recomputed on the next frames until the data
        // arrives
        mutable int m_SHRetries = 0;
        uint32_t m_SHSource = 0, m_SHResolution = 0;
    };
}
