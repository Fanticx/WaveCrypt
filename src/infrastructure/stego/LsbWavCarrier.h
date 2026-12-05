#pragma once

#include "application/ports/IAudioDecoder.h"
#include "application/ports/IAudioEncoder.h"
#include "application/ports/ISecretCarrier.h"

namespace infrastructure {

class LsbWavCarrier final : public application::ISecretCarrier {
public:

    LsbWavCarrier(const application::IAudioDecoder& decoder,
                  const application::IAudioEncoder& encoder);

    bool supports(const std::wstring& path) const override;
    size_t capacityBytes(const std::wstring& path) const override;

    domain::Status embed(const std::wstring& sourcePath,
                         const std::wstring& destinationPath,
                         const std::vector<uint8_t>& payload) const override;

    domain::Result<std::vector<uint8_t>> extract(const std::wstring& path) const override;

    application::Concealment concealment() const override {
        return application::Concealment::Inaudible;
    }

    std::wstring describe() const override {
        return L"в младших битах сэмплов — на слух не определить";
    }

private:
    const application::IAudioDecoder& m_decoder;
    const application::IAudioEncoder& m_encoder;
};

}
