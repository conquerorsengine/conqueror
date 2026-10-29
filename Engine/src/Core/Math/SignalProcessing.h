#pragma once
#include "Core/Base/Base.h"
#include "Complex.h"
#include <vector>

namespace Conqueror::Math {
    class CQ_API SignalProcessing {
    public:
        // Fourier transforms
        static void DFT(const std::vector<CQComplex>& input, std::vector<CQComplex>& output);
        static void IDFT(const std::vector<CQComplex>& input, std::vector<CQComplex>& output);
        
        // Fast Fourier transform (the input size must be a power of 2)
        static void FFT(std::vector<CQComplex>& data);
        static void IFFT(std::vector<CQComplex>& data);

        // Discrete cosine transform
        static std::vector<double> DCT(const std::vector<double>& input);
        static std::vector<double> IDCT(const std::vector<double>& input);

        // Haar Wavelet Transform
        static void Haar1D(std::vector<double>& data);
        static void InverseHaar1D(std::vector<double>& data);

        // Window functions
        static std::vector<double> WindowHamming(int size);
        static std::vector<double> WindowHanning(int size);
        static std::vector<double> WindowBlackman(int size);
        static std::vector<double> WindowBartlett(int size);

        // Filtreler
        static std::vector<double> FIRFilter(const std::vector<double>& input, const std::vector<double>& coefficients);
    };
}
