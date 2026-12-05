#pragma once

#include "application/ports/ICipher.h"

namespace infrastructure {

class ChaCha20Cipher final : public application::ICipher {
public:
    void apply(const std::array<uint8_t, kKeySize>& key,
               const std::array<uint8_t, kNonceSize>& nonce,
               std::vector<uint8_t>& data) const override;

    const char* algorithmName() const override { return "ChaCha20"; }
};

}
