#pragma once

#include <array>
#include <cstdint>
#include <string>

namespace application {

class IKeyDerivation {
public:
    virtual ~IKeyDerivation() = default;

    static constexpr size_t kSaltSize = 16;
    static constexpr size_t kKeySize = 32;

    virtual std::array<uint8_t, kKeySize> derive(
        const std::string& password,
        const std::array<uint8_t, kSaltSize>& salt) const = 0;
};

}
