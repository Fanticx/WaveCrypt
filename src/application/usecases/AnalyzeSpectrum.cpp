#include "application/usecases/AnalyzeSpectrum.h"

#include <algorithm>
#include <cmath>

#include "domain/Fourier.h"

namespace application {

AnalyzeSpectrum::AnalyzeSpectrum(size_t fftSize, size_t bandCount)
    : m_fftSize(fftSize), m_bandCount(bandCount) {}

domain::Spectrum AnalyzeSpectrum::execute(const domain::AudioBuffer& audio,
                                          size_t positionFrames) const {
    const size_t frames = audio.frameCount();
    if (frames < m_fftSize) {
        return domain::Spectrum(std::vector<float>(m_bandCount, 0.0f));
    }

    size_t start = positionFrames;
    if (start + m_fftSize > frames) {
        start = frames - m_fftSize;
    }

    m_window.resize(m_fftSize);
    for (size_t i = 0; i < m_fftSize; ++i) {
        m_window[i] = audio.monoAt(start + i);
    }

    const std::vector<float> magnitudes =
        domain::Fourier::magnitudes(m_window.data(), m_fftSize);
    if (magnitudes.empty()) {
        return domain::Spectrum(std::vector<float>(m_bandCount, 0.0f));
    }

    std::vector<float> bands(m_bandCount, 0.0f);
    const size_t bins = magnitudes.size();
    for (size_t b = 0; b < m_bandCount; ++b) {
        const float t0 = static_cast<float>(b) / m_bandCount;
        const float t1 = static_cast<float>(b + 1) / m_bandCount;

        const size_t from = static_cast<size_t>(std::pow(static_cast<float>(bins), t0));
        size_t to = static_cast<size_t>(std::pow(static_cast<float>(bins), t1));
        to = std::clamp(to, from + 1, bins);

        float peak = 0.0f;
        for (size_t i = from; i < to; ++i) {
            peak = std::max(peak, magnitudes[i]);
        }
        bands[b] = peak;
    }

    return domain::Spectrum(std::move(bands));
}

}
