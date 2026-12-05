#pragma once

#include <string>
#include <vector>

#include "application/ports/IAudioDecoder.h"
#include "domain/AudioBuffer.h"
#include "domain/Result.h"

namespace application {

class LoadTrack {
public:
    explicit LoadTrack(std::vector<const IAudioDecoder*> decoders);

    domain::Result<domain::AudioBuffer> execute(const std::wstring& path) const;

    bool isSupported(const std::wstring& path) const;

private:
    std::vector<const IAudioDecoder*> m_decoders;
};

}
