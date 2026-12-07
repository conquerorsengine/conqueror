#pragma once

#include <cstddef>
#include <cstdint>
#include <string>

#include "../../../../External/FidelityFX-FSR2/src/ffx-fsr2-api/ffx_fsr2.h"

// AMD FidelityFX Super Resolution 2 için OpenGL 4.5 arka ucu (SDK'nın FfxFsr2Interface'i). Kaynaklar GL dokuları; geçişler
// çalışma anında FSR 2'nin Vulkan GLSL kaynaklarından glslang (-> SPIR-V) ve SPIRV-Cross (-> GLSL 450, birleşik örnekleyiciler)
// ile derlenen hesaplama programları. Bağlama noktaları program yansımasından okunur.
namespace Conqueror::FSR2GL
{
    size_t GetScratchMemorySize();

    // shaderDirectory: FSR 2 GLSL kaynaklarının klasörü (Engine/src/Shaders/Include/ThirdParty/FSR2)
    FfxErrorCode GetInterface(FfxFsr2Interface* outInterface, void* scratchBuffer, size_t scratchBufferSize, const std::string& shaderDirectory);

    // GL dokusunu FSR 2 giriş / çıktı kaynağı olarak tanıtır (glInternalFormat: dokunun iç biçimi)
    FfxResource GetTextureResource(uint32_t texture, uint32_t width, uint32_t height, uint32_t glInternalFormat, const wchar_t* name,
                                   bool isDepth = false);

    // 354: sonraki dispatch'lerde birikim geçişi kısa ışık değişimi için geçmişi dondurur (freeze); mask: iç çözünürlükte R8 doku,
    // > 0.5 olan piksel (kendi hızıyla hareket eden nesne) donmaz. Dispatch'ten sonra false ile kapatılır
    void SetLightingFreeze(bool freeze, uint32_t mask);

    // 366: sahne derinliği (iç çözünürlük, gökyüzü 1.0). RCAS çıktının 3x3 komşuluğu tümüyle gökyüzü olan pikseli keskinleştirmez;
    // kamera hareket ederken (cameraMoving) birikim geçişi kaynak ayak izi tümüyle gökyüzü olan pikselin bu kare örneğini geniş
    // Gauss süzgeciyle ve her sütunda aynı ağırlıkla alır. Dispatch'ten sonra (0, false) ile kapatılır
    void SetSkyDepth(uint32_t depth, bool cameraMoving);

    // 367: display-space change of this frame's input from the previous camera's distance fog (iç çözünürlük, RGBA16F; Composite.cqsh).
    // The accumulate pass adds it to the reprojected history; 0 = none. Dispatch'ten sonra 0 ile kapatılır
    void SetFogDelta(uint32_t texture);
    // 369: the camera moved this frame: this frame's jittered inverse view-projection, the previous frame's view-projection (column
    // major, 16 floats each) and this frame's focal length over the previous one; the accumulation pass lowers the history's share
    // where the image is magnified. nullptr: off
    void SetMagnify(const float* invViewProj, const float* prevViewProj, float projScale);
    // 399: the exact depth at display resolution (ExactDepth: range RG near / far view distance, share R, wide RG over 5 x 5) and the
    // projection's (2,2) / (3,2) elements; the accumulation pass rebuilds this frame's colour at depth edges from it. range 0: off
    void SetExactEdge(uint32_t range, uint32_t share, uint32_t wide, float projZx, float projZy);
}
