#include "infrastructure/audio/WaveOutPlayer.h"

#include <cstring>

namespace infrastructure {

WaveOutPlayer::~WaveOutPlayer() {
    unload();
}

domain::Status WaveOutPlayer::load(const domain::AudioBuffer& audio) {
    unload();

    if (audio.empty()) {
        return domain::Status::fail("Нечего воспроизводить: в файле нет звука");
    }
    if (audio.channels() != 1 && audio.channels() != 2) {
        return domain::Status::fail("Поддерживается только моно или стерео");
    }

    WAVEFORMATEX format{};
    format.wFormatTag = WAVE_FORMAT_PCM;
    format.nChannels = audio.channels();
    format.nSamplesPerSec = audio.sampleRate();
    format.wBitsPerSample = 16;
    format.nBlockAlign = static_cast<WORD>(format.nChannels * format.wBitsPerSample / 8);
    format.nAvgBytesPerSec = format.nSamplesPerSec * format.nBlockAlign;
    format.cbSize = 0;

    const MMRESULT opened =
        waveOutOpen(&m_device, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL);
    if (opened != MMSYSERR_NOERROR) {
        m_device = nullptr;
        return domain::Status::fail("Звуковое устройство не открылось (код " +
                                    std::to_string(opened) + ")");
    }

    m_audio = &audio;
    return submitBuffer();
}

domain::Status WaveOutPlayer::submitBuffer() {
    if (!m_device || !m_audio) {
        return domain::Status::fail("Проигрыватель не готов");
    }

    std::memset(&m_header, 0, sizeof(m_header));

    m_header.lpData = reinterpret_cast<LPSTR>(
        const_cast<int16_t*>(m_audio->samples().data()));
    m_header.dwBufferLength =
        static_cast<DWORD>(m_audio->samples().size() * sizeof(int16_t));

    if (waveOutPrepareHeader(m_device, &m_header, sizeof(m_header)) != MMSYSERR_NOERROR) {
        return domain::Status::fail("Не удалось подготовить звуковой буфер");
    }

    waveOutPause(m_device);
    m_paused = true;

    if (waveOutWrite(m_device, &m_header, sizeof(m_header)) != MMSYSERR_NOERROR) {
        return domain::Status::fail("Не удалось отправить звук на воспроизведение");
    }
    return domain::Status::ok();
}

void WaveOutPlayer::releaseHeader() {
    if (m_device && (m_header.dwFlags & WHDR_PREPARED)) {
        waveOutUnprepareHeader(m_device, &m_header, sizeof(m_header));
    }
    std::memset(&m_header, 0, sizeof(m_header));
}

void WaveOutPlayer::unload() {
    if (!m_device) return;

    waveOutReset(m_device);
    releaseHeader();
    waveOutClose(m_device);

    m_device = nullptr;
    m_audio = nullptr;
    m_paused = true;
}

void WaveOutPlayer::play() {
    if (!m_device) return;
    waveOutRestart(m_device);
    m_paused = false;
}

void WaveOutPlayer::pause() {
    if (!m_device) return;
    waveOutPause(m_device);
    m_paused = true;
}

void WaveOutPlayer::rewind() {
    if (!m_device || !m_audio) return;

    const bool wasPlaying = !m_paused;

    waveOutReset(m_device);
    releaseHeader();
    submitBuffer();

    if (wasPlaying) play();
}

size_t WaveOutPlayer::positionFrames() const {
    if (!m_device) return 0;

    MMTIME time{};
    time.wType = TIME_SAMPLES;
    if (waveOutGetPosition(m_device, &time, sizeof(time)) != MMSYSERR_NOERROR) {
        return 0;
    }

    if (time.wType != TIME_SAMPLES) {
        return 0;
    }
    return static_cast<size_t>(time.u.sample);
}

}
