#pragma once

#include <vector>

#include <glm/glm.hpp>

namespace Conqueror
{
    // The weights of TAAU's samples while the camera stands. Every output pixel then gets the same few samples in every jitter cycle, and where they lie around it depends only on the pixel's
    // place in its internal pixel: so the weights that come nearest to SSAA's picture (Lanczos-2 over a dense grid, Downsample.cqsh) can be worked out beforehand, one set for each cell of that
    // place. One fixed curve (exp(-2.7 d2)(1 - 0.7 d2)) does not know that a pixel has its samples on one side: thin lines were drawn too dark and unevenly from pixel to pixel
    struct TemporalKernel
    {
        int Cells = 0;    // the internal pixel is divided into Cells x Cells, the first one's middle at its corner (the places at 1.5, 2 and 3 times the size are then middles)
        int Phases = 0;
        std::vector<glm::vec4> Texels;   // (3 Cells) x (Cells Phases): x = 3 cell.x + the sample's row (0..2), y = Cells phase + cell.y; rgb: the weights of the row's three samples

        // The jitter of every phase in internal pixels (as the post process stack adds it: a sample lies at floor(place + jitter) + 0.5 - jitter, the 3x3 around it is meant), the output resolution over the internal one.
        // The weights of a pixel's whole cycle add up to 0.4 a frame
        static TemporalKernel Build(const std::vector<glm::vec2>& jitter, float scale);
    };
}
