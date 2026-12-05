#pragma once

#include <complex>
#include <cstddef>
#include <vector>

namespace domain {

class Fourier {
public:

    static void transform(std::vector<std::complex<float>>& data);

    static const std::vector<float>& hannWindow(size_t size);

    static std::vector<float> magnitudes(const float* samples, size_t size);

    static bool isPowerOfTwo(size_t n) { return n && (n & (n - 1)) == 0; }
};

}
