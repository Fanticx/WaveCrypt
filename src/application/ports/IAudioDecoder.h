#pragma once

#include <string>

#include "domain/AudioBuffer.h"
#include "domain/Result.h"

namespace application {

class IAudioDecoder {
public:
    virtual ~IAudioDecoder() = default;

    virtual bool canDecode(const std::wstring& path) const = 0;

    virtual domain::Result<domain::AudioBuffer> decode(const std::wstring& path) const = 0;

    virtual std::wstring name() const = 0;
};

}
