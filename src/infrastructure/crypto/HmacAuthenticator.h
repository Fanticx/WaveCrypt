#pragma once

#include "application/ports/IMessageAuthenticator.h"

namespace infrastructure {

class HmacAuthenticator final : public application::IMessageAuthenticator {
public:
    std::array<uint8_t, kTagSize> tag(const uint8_t* key, size_t keyLength,
                                      const uint8_t* data,
                                      size_t dataLength) const override;

    bool verify(const std::array<uint8_t, kTagSize>& expected,
                const std::array<uint8_t, kTagSize>& actual) const override;
};

}
