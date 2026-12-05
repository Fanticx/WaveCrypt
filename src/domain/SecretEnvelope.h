#pragma once

#include <array>
#include <cstdint>
#include <vector>

namespace domain {

class SecretEnvelope {
public:
    static constexpr size_t kMagicSize = 4;
    static constexpr size_t kSaltSize = 16;
    static constexpr size_t kNonceSize = 12;
    static constexpr size_t kTagSize = 32;
    static constexpr size_t kLengthSize = 4;
    static constexpr size_t kHeaderSize =
        kMagicSize + kSaltSize + kNonceSize + kTagSize + kLengthSize;

    static const uint8_t* magic();

    std::array<uint8_t, kSaltSize> salt{};
    std::array<uint8_t, kNonceSize> nonce{};
    std::array<uint8_t, kTagSize> tag{};
    std::vector<uint8_t> ciphertext;

    size_t totalSize() const { return kHeaderSize + ciphertext.size(); }

    std::vector<uint8_t> serialize() const;

    static bool parse(const std::vector<uint8_t>& raw, SecretEnvelope& out);

    static bool peekCiphertextLength(const uint8_t* header, size_t headerSize,
                                     uint32_t& lengthOut);
};

}
