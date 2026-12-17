#pragma once

#ifdef CQ_D3D11_ENABLED

struct ID3D11Device;

namespace Conqueror::DxGL
{
    // 0.59.3: on a laptop with an Intel HD 620 the graphics driver spent 13 seconds turning the compiled programs into its own code in the editor's first frames
    // (on the thread that draws, after the window was already up). Worker threads create the D3D11 shader objects of the shipped / user shader cache right after
    // the device exists (the creation is free-threaded), oldest cache file first (= the order the editor asked for them at its start), while the main thread
    // loads the scripts and the project; when the main thread creates the same program the driver has it ready. Stopped at shutdown.
    void StartShaderPrewarm(ID3D11Device* device);
    void StopShaderPrewarm();
}

#endif
