#pragma once

#include <windows.h>
#include <mmsystem.h>

#include "application/ports/IAudioPlayer.h"

namespace infrastructure {

class WaveOutPlayer final : public application::IAudioPlayer {
public:
    WaveOutPlayer() = default;
    ~WaveOutPlayer() override;

    WaveOutPlayer(const WaveOutPlayer&) = delete;
    WaveOutPlayer& operator=(const WaveOutPlayer&) = delete;

    domain::Status load(const domain::AudioBuffer& audio) override;
    void unload() override;

    void play() override;
    void pause() override;
    void rewind() override;

    bool isLoaded() const override { return m_device != nullptr; }
    bool isPlaying() const override { return m_device != nullptr && !m_paused; }
    size_t positionFrames() const override;

private:
    domain::Status submitBuffer();
    void releaseHeader();

    HWAVEOUT m_device = nullptr;
    WAVEHDR m_header{};
    const domain::AudioBuffer* m_audio = nullptr;
    bool m_paused = true;
};

}
