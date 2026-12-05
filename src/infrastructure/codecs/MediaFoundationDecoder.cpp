#include "infrastructure/codecs/MediaFoundationDecoder.h"

#include <windows.h>
#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <cstring>

#include "infrastructure/PathUtils.h"

namespace infrastructure {
namespace {

template <typename T>
class ComPtr {
public:
    ComPtr() = default;
    ~ComPtr() { reset(); }

    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;

    T** receive() { reset(); return &m_pointer; }
    T* get() const { return m_pointer; }
    T* operator->() const { return m_pointer; }
    explicit operator bool() const { return m_pointer != nullptr; }

    void reset() {
        if (m_pointer) {
            m_pointer->Release();
            m_pointer = nullptr;
        }
    }

private:
    T* m_pointer = nullptr;
};

class MediaFoundationSession {
public:
    MediaFoundationSession() {
        m_comStarted = SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED));
        m_started = SUCCEEDED(MFStartup(MF_VERSION, MFSTARTUP_LITE));
    }
    ~MediaFoundationSession() {
        if (m_started) MFShutdown();
        if (m_comStarted) CoUninitialize();
    }

    MediaFoundationSession(const MediaFoundationSession&) = delete;
    MediaFoundationSession& operator=(const MediaFoundationSession&) = delete;

    bool ok() const { return m_started; }

private:
    bool m_comStarted = false;
    bool m_started = false;
};

}

bool MediaFoundationDecoder::canDecode(const std::wstring& path) const {
    return hasExtension(path, { L".mp3", L".m4a", L".aac", L".wma",
                                L".flac", L".mp4", L".wav" });
}

domain::Result<domain::AudioBuffer> MediaFoundationDecoder::decode(
    const std::wstring& path) const {
    using Res = domain::Result<domain::AudioBuffer>;

    MediaFoundationSession session;
    if (!session.ok()) {
        return Res::fail("Не удалось запустить Media Foundation Windows");
    }

    ComPtr<IMFSourceReader> reader;
    HRESULT hr = MFCreateSourceReaderFromURL(path.c_str(), nullptr, reader.receive());
    if (FAILED(hr)) {
        return Res::fail("Windows не смогла открыть этот файл. "
                         "Возможно, формат не поддерживается или файл повреждён");
    }

    reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
    reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), TRUE);

    ComPtr<IMFMediaType> requested;
    hr = MFCreateMediaType(requested.receive());
    if (FAILED(hr)) {
        return Res::fail("Не удалось подготовить формат вывода");
    }
    requested->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
    requested->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
    requested->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);

    hr = reader->SetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), nullptr,
                                     requested.get());
    if (FAILED(hr)) {
        return Res::fail("В этом файле нет звуковой дорожки, которую можно распаковать");
    }

    ComPtr<IMFMediaType> actual;
    hr = reader->GetCurrentMediaType(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), actual.receive());
    if (FAILED(hr)) {
        return Res::fail("Не удалось выяснить параметры звука");
    }

    UINT32 channels = 0;
    UINT32 sampleRate = 0;
    actual->GetUINT32(MF_MT_AUDIO_NUM_CHANNELS, &channels);
    actual->GetUINT32(MF_MT_AUDIO_SAMPLES_PER_SECOND, &sampleRate);

    if (channels == 0 || sampleRate == 0) {
        return Res::fail("Файл не сообщает частоту или число каналов");
    }
    if (channels > 2) {
        return Res::fail("Многоканальный звук не поддерживается, нужны моно или стерео");
    }

    std::vector<int16_t> samples;

    for (;;) {
        DWORD flags = 0;
        ComPtr<IMFSample> sample;
        hr = reader->ReadSample(static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM), 0, nullptr, &flags,
                                nullptr, sample.receive());
        if (FAILED(hr)) {
            return Res::fail("Ошибка при распаковке звука");
        }
        if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
            break;
        }
        if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
            return Res::fail("Формат меняется по ходу файла, такое не поддерживается");
        }
        if (!sample) {
            continue;
        }

        ComPtr<IMFMediaBuffer> buffer;
        if (FAILED(sample->ConvertToContiguousBuffer(buffer.receive()))) {
            return Res::fail("Не удалось получить распакованные данные");
        }

        BYTE* data = nullptr;
        DWORD length = 0;
        if (FAILED(buffer->Lock(&data, nullptr, &length))) {
            return Res::fail("Не удалось прочитать распакованные данные");
        }

        const size_t count = length / sizeof(int16_t);
        if (samples.size() + count > kMaxSamples) {
            buffer->Unlock();
            return Res::fail("Файл слишком длинный: распакованный звук не поместится в память");
        }

        const size_t previous = samples.size();
        samples.resize(previous + count);
        std::memcpy(samples.data() + previous, data, count * sizeof(int16_t));

        buffer->Unlock();
    }

    if (samples.empty()) {
        return Res::fail("Звуковая дорожка оказалась пустой");
    }

    return Res::ok(domain::AudioBuffer(std::move(samples),
                                       static_cast<uint16_t>(channels),
                                       static_cast<uint32_t>(sampleRate)));
}

}
