#pragma once

#include <cstddef>
#include <vector>

namespace domain {

class Spectrum {
public:
    Spectrum() = default;
    explicit Spectrum(std::vector<float> bands) : m_bands(std::move(bands)) {}

    const std::vector<float>& bands() const { return m_bands; }
    size_t size() const { return m_bands.size(); }
    bool empty() const { return m_bands.empty(); }

    float at(size_t index) const { return index < m_bands.size() ? m_bands[index] : 0.0f; }

private:
    std::vector<float> m_bands;
};

}
