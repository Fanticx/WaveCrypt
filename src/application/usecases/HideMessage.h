#pragma once

#include <memory>
#include <string>
#include <vector>

#include "application/ports/ICipher.h"
#include "application/ports/IKeyDerivation.h"
#include "application/ports/IMessageAuthenticator.h"
#include "application/ports/IRandomSource.h"
#include "application/ports/ISecretCarrier.h"
#include "domain/Result.h"
#include "domain/SecretMessage.h"

namespace application {

struct HideReport {
    size_t messageBytes = 0;
    size_t capacityBytes = 0;
    Concealment concealment = Concealment::Container;
    std::wstring carrierDescription;
};

class HideMessage {
public:
    HideMessage(const IRandomSource& random,
                const IKeyDerivation& keyDerivation,
                const ICipher& cipher,
                const IMessageAuthenticator& authenticator,
                std::vector<const ISecretCarrier*> carriers);

    domain::Result<HideReport> execute(const std::wstring& sourcePath,
                                       const std::wstring& destinationPath,
                                       const domain::SecretMessage& message) const;

    const ISecretCarrier* carrierFor(const std::wstring& path) const;

private:
    const IRandomSource& m_random;
    const IKeyDerivation& m_keyDerivation;
    const ICipher& m_cipher;
    const IMessageAuthenticator& m_authenticator;
    std::vector<const ISecretCarrier*> m_carriers;
};

}
