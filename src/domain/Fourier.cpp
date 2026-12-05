#include "domain/Fourier.h"

#include <algorithm>
#include <cmath>
#include <map>
#include <mutex>

namespace domain {
namespace {
constexpr float kPi = 3.14159265358979323846f;

constexpr float kFloorDb = -90.0f;
}

void Fourier::transform(std::vector<std::complex<float>>& data) {
    const size_t n = data.size();
    if (n < 2 || !isPowerOfTwo(n)) return;

    for (size_t i = 1, j = 0; i < n; ++i) {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) {
            j ^= bit;
        }
        j ^= bit;
        if (i < j) {
            std::swap(data[i], data[j]);
        }
    }

    for (size_t len = 2; len <= n; len <<= 1) {
        const float angle = -2.0f * kPi / static_cast<float>(len);
        const std::complex<float> step(std::cos(angle), std::sin(angle));
        for (size_t i = 0; i < n; i += len) {
            std::complex<float> w(1.0f, 0.0f);
            for (size_t j = 0; j < len / 2; ++j) {
                const std::complex<float> u = data[i + j];
                const std::complex<float> v = data[i + j + len / 2] * w;
                data[i + j] = u + v;
                data[i + j + len / 2] = u - v;
                w *= step;
            }
        }
    }
}

const std::vector<float>& Fourier::hannWindow(size_t size) {
    static std::map<size_t, std::vector<float>> cache;
    static std::mutex guard;

    std::lock_guard<std::mutex> lock(guard);
    auto it = cache.find(size);
    if (it != cache.end()) {
        return it->second;
    }

    std::vector<float> window(size);
    for (size_t i = 0; i < size; ++i) {
        window[i] = 0.5f * (1.0f - std::cos(2.0f * kPi * static_cast<float>(i) /
                                            static_cast<float>(size - 1)));
    }
    return cache.emplace(size, std::move(window)).first->second;
}

std::vector<float> Fourier::magnitudes(const float* samples, size_t size) {
    if (!samples || !isPowerOfTwo(size) || size < 2) {
        return {};
    }

    const std::vector<float>& window = hannWindow(size);

    std::vector<std::complex<float>> buffer(size);
    for (size_t i = 0; i < size; ++i) {
        buffer[i] = std::complex<float>(samples[i] * window[i], 0.0f);
    }

    transform(buffer);

    const size_t half = size / 2;
    std::vector<float> result(half);
    for (size_t i = 0; i < half; ++i) {
        const float amplitude = std::abs(buffer[i]) / static_cast<float>(half);

        const float db = 20.0f * std::log10(std::max(amplitude, 1e-9f));
        result[i] = std::clamp((db - kFloorDb) / -kFloorDb, 0.0f, 1.0f);
    }
    return result;
}

}
