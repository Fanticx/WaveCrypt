#pragma once

#include <cstdint>
#include <cstddef>

namespace application {

class IRandomSource {
public:
    virtual ~IRandomSource() = default;

    virtual bool fill(uint8_t* destination, size_t length) const = 0;
};

}
