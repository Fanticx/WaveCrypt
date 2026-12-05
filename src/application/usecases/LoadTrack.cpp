#include "application/usecases/LoadTrack.h"

namespace application {

LoadTrack::LoadTrack(std::vector<const IAudioDecoder*> decoders)
    : m_decoders(std::move(decoders)) {}

bool LoadTrack::isSupported(const std::wstring& path) const {
    for (const IAudioDecoder* decoder : m_decoders) {
        if (decoder && decoder->canDecode(path)) return true;
    }
    return false;
}

domain::Result<domain::AudioBuffer> LoadTrack::execute(const std::wstring& path) const {
    using Res = domain::Result<domain::AudioBuffer>;

    std::string firstError;
    bool anyTried = false;

    for (const IAudioDecoder* decoder : m_decoders) {
        if (!decoder || !decoder->canDecode(path)) continue;

        anyTried = true;
        auto result = decoder->decode(path);
        if (result) return result;

        if (firstError.empty()) {
            firstError = result.error();
        }
    }

    if (anyTried) {
        return Res::fail(firstError);
    }
    return Res::fail("Формат не поддерживается. Подходят WAV, MP3, M4A, AAC, WMA, FLAC");
}

}
