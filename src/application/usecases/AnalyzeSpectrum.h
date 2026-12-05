#pragma once

#include <cstddef>
#include <vector>

#include "domain/AudioBuffer.h"
#include "domain/Spectrum.h"

namespace application {

class AnalyzeSpectrum {
public:

    AnalyzeSpectrum(size_t fftSize, size_t bandCount);

    domain::Spectrum execute(const domain::AudioBuffer& audio, size_t positionFrames) const;

    size_t bandCount() const { return m_bandCount; }

private:
    size_t m_fftSize;
    size_t m_bandCount;
    mutable std::vector<float> m_window;
};

}
