#include "application/usecases/RevealMessage.h"

#include "domain/SecretEnvelope.h"

namespace application {
namespace {
constexpr char kAuthLabel[] = "WaveCrypt-auth-v2";
}

RevealMessage::RevealMessage(const IKeyDerivation& keyDerivation,
                             const ICipher& cipher,
                             const IMessageAuthenticator& authenticator,
                             std::vector<const ISecretCarrier*> carriers)
    : m_keyDerivation(keyDerivation),
      m_cipher(cipher),
      m_authenticator(authenticator),
      m_carriers(std::move(carriers)) {}

domain::Result<std::string> RevealMessage::execute(const std::wstring& path,
                                                   const std::string& password) const {
    using Res = domain::Result<std::string>;

    if (password.empty()) {
        return Res::fail("Пароль пустой");
    }

    const ISecretCarrier* carrier = nullptr;
    for (const ISecretCarrier* candidate : m_carriers) {
        if (candidate && candidate->supports(path)) {
            carrier = candidate;
            break;
        }
    }
    if (!carrier) {
        return Res::fail("Этот формат не поддерживается. Подходят WAV и MP3");
    }

    const auto raw = carrier->extract(path);
    if (!raw) {
        return Res::fail(raw.error());
    }

    domain::SecretEnvelope envelope;
    if (!domain::SecretEnvelope::parse(raw.value(), envelope)) {
        return Res::fail("В этом файле нет спрятанного сообщения");
    }

    const auto key = m_keyDerivation.derive(password, envelope.salt);

    const auto authKey = m_authenticator.tag(
        key.data(), key.size(),
        reinterpret_cast<const uint8_t*>(kAuthLabel), sizeof(kAuthLabel) - 1);

    const auto actual = m_authenticator.tag(authKey.data(), authKey.size(),
                                            envelope.ciphertext.data(),
                                            envelope.ciphertext.size());

    if (!m_authenticator.verify(envelope.tag, actual)) {
        return Res::fail("Неверный пароль или файл был изменён");
    }

    m_cipher.apply(key, envelope.nonce, envelope.ciphertext);
    return Res::ok(std::string(envelope.ciphertext.begin(), envelope.ciphertext.end()));
}

}
