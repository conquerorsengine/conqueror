#pragma once

#include "Core/Base/Base.h"
#include "QualitySettings.h"
#include <functional>

namespace Conqueror
{
    // Performance benchmark and automatic quality adjustment
    class CQ_API PerformanceBenchmark
    {
    public:
        struct BenchmarkResult
        {
            float AverageFPS = 0.0f;
            float MinFPS = 0.0f;
            float MaxFPS = 0.0f;
            float AverageFrameTime = 0.0f; // ms
            
            float CPUTime = 0.0f; // ms
            float GPUTime = 0.0f; // ms
            
            uint64_t MemoryUsed = 0; // MB
            uint64_t VRAMUsed = 0;   // MB
            
            QualityLevel RecommendedQuality = QualityLevel::Medium;
            bool Passed = false;
        };

        static void Init();
        
        // Run the benchmark (for duration seconds)
        static BenchmarkResult RunBenchmark(float duration = 5.0f);
        
        // Benchmark at a given quality level
        static BenchmarkResult RunBenchmarkAtQuality(QualityLevel level, float duration = 3.0f);
        
        // Find the quality level automatically (by the target FPS)
        static QualityLevel FindOptimalQuality(float targetFPS = 60.0f);
        
        // Custom benchmark (user-defined scene)
        static BenchmarkResult RunCustomBenchmark(
            std::function<void()> setupFunc,
            std::function<void(float)> updateFunc,
            float duration = 5.0f
        );
        
        // The last benchmark result
        static const BenchmarkResult& GetLastResult() { return s_LastResult; }
        
    private:
        static BenchmarkResult s_LastResult;
        
        static void MeasureFrameTime(BenchmarkResult& result, float duration);
        static void MeasureMemoryUsage(BenchmarkResult& result);
    };
}
