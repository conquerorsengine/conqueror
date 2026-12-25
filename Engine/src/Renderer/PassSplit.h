#pragma once

#include <atomic>

// Where the scene pass's command buffers end (Liste 1 item 8). radeonsi's threaded context records the OpenGL calls into batches and submits the
// GPU commands by itself after every 20th batch, often in the middle of the scene pass; the new command buffer does not wait for the pixels of the
// previous one. When both run back to back (the frames of an anti-aliasing switch draw the scene twice), its first draws did not see the depth of the
// draws before them, and walls / the floor were drawn over the pyramid, the stairs or the pistol for one frame. Measured on an RX 580 (Mesa 25.3.6)
// with 20 switches per run: 10 / 8 / 12 broken frames; the same OpenGL commands through zink + RADV, which submits at the end of the frame, 0 / 0 / 0; a
// driver changed to wait once at the start of every command buffer 0 / 0 / 0.
//
// So the engine closes the batch itself before it is full (glFlush does) and lets the next draw wait once for the pixels before it. Only on radeonsi;
// every other driver and back end runs no extra command.

namespace Conqueror
{
    class PassSplit
    {
    public:
        // The scene pass starts (its target is bound and cleared) / ends
        static void Begin();
        static void End();
        // Before every draw of the scene pass
        static void BeforeDraw()
        {
            if (!s_Active)
                return;
            const int slots = s_SameTextures && s_Unsettled.load(std::memory_order_relaxed) == 0 ? kDrawSlots : kDrawSlots + kTextureSlots;
            s_SameTextures = false;
            if ((s_Slots += slots) > kBatchSlots)
                Split(slots);
        }
        // The material bound for the next draw uses the program and textures of the draw before it (Material::Bind)
        static void KeepsTextures(bool same) { s_SameTextures = same; }

        // A program was linked or the view's targets were rebuilt: in the passes after it the driver sent every texture again with every draw, also
        // where nothing changed (the editor's start, the first frame of an anti-aliasing switch). Counted so for the next 64 passes
        static void Unsettle() { s_Unsettled.store(64, std::memory_order_relaxed); }

        // Another OpenGL context shares this one's objects (a game window, a floating editor window) or no longer does
        static void AddSharedContext(int change);

        // r.PassSplit: -1 by the driver, 0 off, 1 on
        static void SetMode(int mode);
        static int GetMode();

    private:
        static void Split(int slots);

        // A batch holds 1536 slots. In the batches of the Lit shader's draws (2000 recorded ones) a draw took 20 (at most 23) slots and a change of any
        // texture 42 (at most 43) more: Mesa then sends the views and samplers of all twenty textures again; in the first frames after Play a
        // draw took up to 62. A draw whose textures are not known counts as a change
        static constexpr int kDrawSlots = 24, kTextureSlots = 44, kBatchSlots = 1400;
        static bool s_Active, s_SameTextures;
        static int s_Slots;
        static std::atomic<int> s_Unsettled;   // a program can be linked on another thread
    };
}
