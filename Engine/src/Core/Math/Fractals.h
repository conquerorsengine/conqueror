#pragma once
#include "Core/Base/Base.h"
#include "VecMath.h"
#include <string>

namespace Conqueror::Math {
    class CQ_API Fractals {
    public:
        // Mandelbrot set: returns whether the point c = x + iy reaches the maximum iteration
        static int Mandelbrot(float x, float y, int maxIterations);

        // Julia set: for the point z = x + iy and the constant c = cx + icy
        static int Julia(float x, float y, float cx, float cy, int maxIterations);

        // 3D Mandelbulb (Distance Estimation Function)
        static float MandelbulbDistance(const CQVec3& pos, int maxIterations, float power = 8.0f);

        // L-system (a simple rule-based system evaluator). rules: e.g. "F->F+F-F-F+F"
        static std::string EvaluateLSystem(const std::string& axiom, const std::string& ruleMatch, const std::string& ruleReplace, int iterations);
    };
}
