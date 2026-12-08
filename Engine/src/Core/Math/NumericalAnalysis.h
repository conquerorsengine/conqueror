#pragma once
#include "Core/Base/Base.h"
#include <vector>
#include <functional>

namespace Conqueror::Math {
    class CQ_API NumericalAnalysis {
    public:
        // Optimisation: Gradient Descent. Approximates the function's gradient
        static std::vector<double> GradientDescent(
            const std::function<double(const std::vector<double>&)>& func,
            std::vector<double> startPoint,
            double learningRate = 0.01,
            int maxIterations = 1000,
            double tolerance = 1e-6
        );

        // Optimisation: Newton-Raphson method (single variable)
        static double NewtonRaphson(
            const std::function<double(double)>& func,
            const std::function<double(double)>& deriv,
            double startPoint,
            int maxIterations = 100,
            double tolerance = 1e-6
        );

        // Integral: Romberg method (high-accuracy numerical integration)
        static double RombergIntegration(
            const std::function<double(double)>& func,
            double a, double b,
            int maxSteps = 10,
            double tolerance = 1e-6
        );

        // Differential equation solver: Runge-Kutta-Fehlberg (RKF45). Adaptive step size, 4th and
        // 5th order RK
        static void RKF45(
            const std::function<double(double, double)>& func,
            double t0, double y0, double tEnd,
            double& tOut, double& yOut,
            double initialStepSize = 0.01,
            double tolerance = 1e-6
        );
    };
}
