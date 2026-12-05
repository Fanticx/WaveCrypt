#pragma once

#include "application/ports/IKeyDerivation.h"

namespace infrastructure {

class IteratedHashDerivation final : public application::IKeyDerivation {
public:
    explicit IteratedHashDerivation(uint32_t iterations = 200000);

    std::array<uint8_t, kKeySize> derive(
        const std::string& password,
        const std::array<uint8_t, kSaltSize>& salt) const override;

    uint32_t iterations() const { return m_iterations; }

private:
    uint32_t m_iterations;
};

}
