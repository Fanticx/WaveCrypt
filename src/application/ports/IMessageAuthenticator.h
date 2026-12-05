#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace application {

class IMessageAuthenticator {
public:
    virtual ~IMessageAuthenticator() = default;

    static constexpr size_t kTagSize = 32;

    virtual std::array<uint8_t, kTagSize> tag(const uint8_t* key, size_t keyLength,
                                              const uint8_t* data, size_t dataLength) const = 0;

    virtual bool verify(const std::array<uint8_t, kTagSize>& expected,
                        const std::array<uint8_t, kTagSize>& actual) const = 0;
};

}
