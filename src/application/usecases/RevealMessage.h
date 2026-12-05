#pragma once

#include <string>
#include <vector>

#include "application/ports/ICipher.h"
#include "application/ports/IKeyDerivation.h"
#include "application/ports/IMessageAuthenticator.h"
#include "application/ports/ISecretCarrier.h"
#include "domain/Result.h"

namespace application {

class RevealMessage {
public:
    RevealMessage(const IKeyDerivation& keyDerivation,
                  const ICipher& cipher,
                  const IMessageAuthenticator& authenticator,
                  std::vector<const ISecretCarrier*> carriers);

    domain::Result<std::string> execute(const std::wstring& path,
                                        const std::string& password) const;

private:
    const IKeyDerivation& m_keyDerivation;
    const ICipher& m_cipher;
    const IMessageAuthenticator& m_authenticator;
    std::vector<const ISecretCarrier*> m_carriers;
};

}
