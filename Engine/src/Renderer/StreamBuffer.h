#pragma once
#include <glad/glad.h>
#include <algorithm>
#include <cstddef>

namespace Conqueror
{
    // Writes vertices or instances that are new in every frame. The GPU may still be reading the buffer's last content: glBufferSubData alone then waits until it is through
    // (AMD, Mesa: 19 to 98 ms in the frames of a shot in the third-person template, whose sparks and dust came while the frame before was still drawn). Fresh storage first:
    // the driver keeps the old one until the GPU has finished with it and nobody waits
    inline void StreamBufferData(GLuint buffer, size_t& capacity, const void* data, size_t bytes)
    {
        if (bytes > capacity)
            capacity = std::max(bytes, capacity * 2);
        glNamedBufferData(buffer, (GLsizeiptr)capacity, nullptr, GL_STREAM_DRAW);
        glNamedBufferSubData(buffer, 0, (GLsizeiptr)bytes, data);
    }
}
