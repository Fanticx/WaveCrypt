#include "infrastructure/crypto/IteratedHashDerivation.h"

#include <cstring>
#include <vector>

#include "infrastructure/crypto/Sha256.h"

namespace infrastructure {

IteratedHashDerivation::IteratedHashDerivation(uint32_t iterations)
    : m_iterations(iterations) {}

std::array<uint8_t, IteratedHashDerivation::kKeySize> IteratedHashDerivation::derive(
    const std::string& password,
    const std::array<uint8_t, kSaltSize>& salt) const {

    std::vector<uint8_t> seed;
    seed.reserve(password.size() + salt.size());
    seed.insert(seed.end(), password.begin(), password.end());
    seed.insert(seed.end(), salt.begin(), salt.end());

    auto key = Sha256::hash(seed.data(), seed.size());

    std::array<uint8_t, kKeySize + kSaltSize> round{};
    std::memcpy(round.data() + kKeySize, salt.data(), salt.size());
    for (uint32_t i = 0; i < m_iterations; ++i) {
        std::memcpy(round.data(), key.data(), key.size());
        key = Sha256::hash(round.data(), round.size());
    }
    return key;
}

}
