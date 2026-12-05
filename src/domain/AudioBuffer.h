#pragma once

#include <cstdint>
#include <vector>

namespace domain {

class AudioBuffer {
public:
    AudioBuffer() = default;
    AudioBuffer(std::vector<int16_t> samples, uint16_t channels, uint32_t sampleRate)
        : m_samples(std::move(samples)), m_channels(channels), m_sampleRate(sampleRate) {}

    const std::vector<int16_t>& samples() const { return m_samples; }
    std::vector<int16_t>& mutableSamples() { return m_samples; }

    uint16_t channels() const { return m_channels; }
    uint32_t sampleRate() const { return m_sampleRate; }

    bool empty() const { return m_samples.empty(); }

    size_t frameCount() const {
        return m_channels ? m_samples.size() / m_channels : 0;
    }

    double durationSeconds() const {
        return m_sampleRate ? static_cast<double>(frameCount()) / m_sampleRate : 0.0;
    }

    float sampleAt(size_t frame, uint16_t channel) const {
        const size_t index = frame * m_channels + channel;
        return index < m_samples.size() ? m_samples[index] / 32768.0f : 0.0f;
    }

    float monoAt(size_t frame) const {
        if (m_channels == 0) return 0.0f;
        float sum = 0.0f;
        for (uint16_t c = 0; c < m_channels; ++c) {
            sum += sampleAt(frame, c);
        }
        return sum / m_channels;
    }

private:
    std::vector<int16_t> m_samples;
    uint16_t m_channels = 0;
    uint32_t m_sampleRate = 0;
};

}
