#pragma once

#include <stb_image.h>

namespace Conqueror
{
    // stb_image's "flip vertically" setting (in OpenGL row 0 is the image's bottom). The setting used to be shared by the whole program:
    // when a texture load left it on, the next load expecting an unflipped image (or the other way round) got an upside-down image; e.g.
    // the Content Browser thumbnail came out upside down when the same photo was dropped from the file manager a second time (278). Each
    // load turns the setting on / off only on its own thread and only for this scope; when the scope ends "flip" (the default) comes back
    // on every thread
    struct StbFlipScope
    {
        explicit StbFlipScope(bool flip) { stbi_set_flip_vertically_on_load_thread(flip ? 1 : 0); }
        ~StbFlipScope() { stbi_set_flip_vertically_on_load_thread(0); }
        StbFlipScope(const StbFlipScope&) = delete;
        StbFlipScope& operator=(const StbFlipScope&) = delete;
    };
}
