#pragma once

#include "domain/AudioBuffer.h"
#include "domain/Result.h"

namespace application {

class IAudioPlayer {
public:
    virtual ~IAudioPlayer() = default;

    virtual domain::Status load(const domain::AudioBuffer& audio) = 0;
    virtual void unload() = 0;

    virtual void play() = 0;
    virtual void pause() = 0;
    virtual void rewind() = 0;

    virtual bool isLoaded() const = 0;
    virtual bool isPlaying() const = 0;

    virtual size_t positionFrames() const = 0;
};

}
