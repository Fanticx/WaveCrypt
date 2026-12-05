#pragma once

#include "application/ports/IAudioDecoder.h"

namespace infrastructure {

class MediaFoundationDecoder final : public application::IAudioDecoder {
public:
    bool canDecode(const std::wstring& path) const override;
    domain::Result<domain::AudioBuffer> decode(const std::wstring& path) const override;
    std::wstring name() const override { return L"MP3, M4A, AAC, WMA, FLAC"; }

    static constexpr size_t kMaxSamples = 400u * 1024u * 1024u / sizeof(int16_t);
};

}
