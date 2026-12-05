#pragma once

#include <string>

#include "domain/AudioBuffer.h"
#include "domain/Result.h"

namespace application {

class IAudioEncoder {
public:
    virtual ~IAudioEncoder() = default;

    virtual domain::Status encode(const std::wstring& path,
                                  const domain::AudioBuffer& audio) const = 0;
};

}
