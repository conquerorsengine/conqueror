#pragma once

#include <atomic>
#include <cstdint>

// Where the scene pass's command buffers end (Liste 1 item 8). radeonsi's threaded context records the OpenGL calls into batches and submits the
// GPU commands by itself after every 20th batch, often in the middle of the scene pass; the new command buffer does not wait for the pixels of the
// previous one. When both run back to back (the frames of an anti-aliasing switch draw the scene twice), its first draws did not see the depth of the
// draws before them, and walls / the floor were drawn over the pyramid, the stairs or the pistol for one frame. Measured on an RX 580 (Mesa 25.3.6)
// with 20 switches per run: 10 / 8 / 12 broken frames; the same OpenGL commands through zink + RADV, which submits at the end of the frame, 0 / 0 / 0; a
// driver changed to wait once at the start of every command buffer 0 / 0 / 0.
//
// So the engine ends the batch itself before it is full (without a submission, see EndBatch) and lets the next draw wait once for the pixels before it: wherever
// the driver submits, the first draw after it waits. Only on radeonsi; every other driver and back end runs no extra command.

namespace Conqueror
{
    class PassSplit
    {
    public:
        // The scene pass starts (its target is bound and cleared) / ends
        static void Begin();
        static void End();
        // Before every draw of the scene pass. geometry: the vertex array, nullptr one with instances or one that changes between draws; draws: of a multi draw
        static void BeforeDraw(const void* geometry = nullptr, int draws = 1)
        {
            if (!s_Active)
                return;
            const int slots = kDrawSlots + s_TextureSlots + (!geometry ? kInstancedSlots : geometry == s_Geometry ? 0 : kGeometrySlots) + 2 * (draws - 1);
            s_TextureSlots = kTextureSlots;
            s_Geometry = geometry;
            if ((s_Slots += slots) > kBatchSlots)
                Split(slots);
        }
        // The next draw uses this program; same: with the textures of the draw before it (Material::Bind, or the bind left out for the same material)
        static void MaterialBound(uint32_t program, bool same);

        // A program was linked or the view's targets were rebuilt: in the passes after it the driver sent every texture again with every draw, also
        // where nothing changed (the editor's start, the first frame of an anti-aliasing switch). Counted so for the next 64 passes
        static void Unsettle()
        {
            s_Unsettled.store(64, std::memory_order_relaxed);
            s_Programs.fetch_add(1, std::memory_order_relaxed);
        }

        // r.PassSplit: -1 by the driver, 0 off, 1 on
        static void SetMode(int mode);
        static int GetMode();

    private:
        static void Split(int slots);

        // A batch holds 1536 slots of 8 bytes. What a draw records in Mesa 25.3 (u_threaded_context.c, and counted in the batches of the scene pass):
        // - 6 for itself, 4 for the values of each of the two stages and 3 for those built into the program: 20 (2 more for a changed render state)
        // - other textures: 1 and 1 for each texture the program has, twice (views and samplers): 42 with the whole surface program, 10 with the shortest one
        // - another program: 2 per stage
        // - another vertex array: 2 and 2 per attribute (6 to 9 in a mesh, 5 more with instances)
        // A draw that says nothing about its textures or its vertices counts as one with everything new
        static constexpr int kDrawSlots = 22, kTextureSlots = 44, kProgramSlots = 8, kGeometrySlots = 20, kInstancedSlots = 30, kBatchSlots = 1400;
        static bool s_Active;
        static int s_TextureSlots;   // of the next draw
        static const void* s_Geometry;   // of the last draw
        static int s_Slots;
        static std::atomic<int> s_Unsettled;        // a program can be linked on another thread
        static std::atomic<uint32_t> s_Programs;    // how many were linked
    };
}
