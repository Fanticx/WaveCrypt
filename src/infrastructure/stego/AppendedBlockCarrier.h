#pragma once

#include "application/ports/ISecretCarrier.h"

namespace infrastructure {

class AppendedBlockCarrier final : public application::ISecretCarrier {
public:
    static constexpr size_t kMarkerSize = 4;
    static constexpr size_t kLengthSize = 4;
    static constexpr size_t kTrailerOverhead = kMarkerSize * 2 + kLengthSize;

    static constexpr size_t kMaxPayload = 8u * 1024u * 1024u;

    bool supports(const std::wstring& path) const override;
    size_t capacityBytes(const std::wstring& path) const override;

    domain::Status embed(const std::wstring& sourcePath,
                         const std::wstring& destinationPath,
                         const std::vector<uint8_t>& payload) const override;

    domain::Result<std::vector<uint8_t>> extract(const std::wstring& path) const override;

    application::Concealment concealment() const override {
        return application::Concealment::Container;
    }

    std::wstring describe() const override {
        return L"отдельным блоком в конце файла — звук не меняется, но блок заметен";
    }
};

}
