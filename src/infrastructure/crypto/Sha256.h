#pragma once

#include <array>
#include <cstdint>
#include <cstddef>

namespace infrastructure {

class Sha256 {
public:
    static constexpr size_t kDigestSize = 32;
    static constexpr size_t kBlockSize = 64;

    static std::array<uint8_t, kDigestSize> hash(const uint8_t* data, size_t length);
};

}
