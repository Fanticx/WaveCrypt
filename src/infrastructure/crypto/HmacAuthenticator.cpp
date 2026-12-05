#include "infrastructure/crypto/HmacAuthenticator.h"

#include <cstring>
#include <vector>

#include "infrastructure/crypto/Sha256.h"

namespace infrastructure {

std::array<uint8_t, HmacAuthenticator::kTagSize> HmacAuthenticator::tag(
    const uint8_t* key, size_t keyLength,
    const uint8_t* data, size_t dataLength) const {

    uint8_t paddedKey[Sha256::kBlockSize]{};
    if (keyLength > Sha256::kBlockSize) {
        const auto shortened = Sha256::hash(key, keyLength);
        std::memcpy(paddedKey, shortened.data(), shortened.size());
    } else if (keyLength > 0) {
        std::memcpy(paddedKey, key, keyLength);
    }

    uint8_t innerPad[Sha256::kBlockSize];
    uint8_t outerPad[Sha256::kBlockSize];
    for (size_t i = 0; i < Sha256::kBlockSize; ++i) {
        innerPad[i] = paddedKey[i] ^ 0x36;
        outerPad[i] = paddedKey[i] ^ 0x5c;
    }

    std::vector<uint8_t> inner;
    inner.reserve(Sha256::kBlockSize + dataLength);
    inner.insert(inner.end(), innerPad, innerPad + Sha256::kBlockSize);
    if (dataLength > 0) {
        inner.insert(inner.end(), data, data + dataLength);
    }
    const auto innerHash = Sha256::hash(inner.data(), inner.size());

    std::vector<uint8_t> outer;
    outer.reserve(Sha256::kBlockSize + innerHash.size());
    outer.insert(outer.end(), outerPad, outerPad + Sha256::kBlockSize);
    outer.insert(outer.end(), innerHash.begin(), innerHash.end());

    return Sha256::hash(outer.data(), outer.size());
}

bool HmacAuthenticator::verify(const std::array<uint8_t, kTagSize>& expected,
                               const std::array<uint8_t, kTagSize>& actual) const {

    uint8_t difference = 0;
    for (size_t i = 0; i < kTagSize; ++i) {
        difference = static_cast<uint8_t>(difference | (expected[i] ^ actual[i]));
    }
    return difference == 0;
}

}
