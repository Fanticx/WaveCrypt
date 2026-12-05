#pragma once

#include "application/ports/IAudioDecoder.h"
#include "application/ports/IAudioEncoder.h"

namespace infrastructure {

class WavCodec final : public application::IAudioDecoder,
                       public application::IAudioEncoder {
public:
    bool canDecode(const std::wstring& path) const override;
    domain::Result<domain::AudioBuffer> decode(const std::wstring& path) const override;
    std::wstring name() const override { return L"WAV"; }

    domain::Status encode(const std::wstring& path,
                          const domain::AudioBuffer& audio) const override;

    static bool hasWavExtension(const std::wstring& path);
};

}
