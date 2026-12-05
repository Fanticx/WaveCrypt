#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace application {

class ICipher {
public:
    virtual ~ICipher() = default;

    static constexpr size_t kKeySize = 32;
    static constexpr size_t kNonceSize = 12;

    virtual void apply(const std::array<uint8_t, kKeySize>& key,
                       const std::array<uint8_t, kNonceSize>& nonce,
                       std::vector<uint8_t>& data) const = 0;

    virtual const char* algorithmName() const = 0;
};

}
