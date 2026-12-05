#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "domain/Result.h"

namespace application {

enum class Concealment {
    Inaudible,
    Container
};

class ISecretCarrier {
public:
    virtual ~ISecretCarrier() = default;

    virtual bool supports(const std::wstring& path) const = 0;

    virtual size_t capacityBytes(const std::wstring& path) const = 0;

    virtual domain::Status embed(const std::wstring& sourcePath,
                                 const std::wstring& destinationPath,
                                 const std::vector<uint8_t>& payload) const = 0;

    virtual domain::Result<std::vector<uint8_t>> extract(
        const std::wstring& path) const = 0;

    virtual Concealment concealment() const = 0;

    virtual std::wstring describe() const = 0;
};

}
