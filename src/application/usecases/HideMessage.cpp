#include "application/usecases/HideMessage.h"

#include "domain/SecretEnvelope.h"

namespace application {
namespace {

constexpr char kAuthLabel[] = "WaveCrypt-auth-v2";

}

HideMessage::HideMessage(const IRandomSource& random,
                         const IKeyDerivation& keyDerivation,
                         const ICipher& cipher,
                         const IMessageAuthenticator& authenticator,
                         std::vector<const ISecretCarrier*> carriers)
    : m_random(random),
      m_keyDerivation(keyDerivation),
      m_cipher(cipher),
      m_authenticator(authenticator),
      m_carriers(std::move(carriers)) {}

const ISecretCarrier* HideMessage::carrierFor(const std::wstring& path) const {
    for (const ISecretCarrier* carrier : m_carriers) {
        if (carrier && carrier->supports(path)) {
            return carrier;
        }
    }
    return nullptr;
}

domain::Result<HideReport> HideMessage::execute(const std::wstring& sourcePath,
                                                const std::wstring& destinationPath,
                                                const domain::SecretMessage& message) const {
    using Res = domain::Result<HideReport>;

    if (message.text().empty()) {
        return Res::fail("Сообщение пустое");
    }
    if (message.password().empty()) {
        return Res::fail("Пароль пустой");
    }

    const ISecretCarrier* carrier = carrierFor(sourcePath);
    if (!carrier) {
        return Res::fail("Этот формат не поддерживается. Подходят WAV и MP3");
    }

    const size_t capacity = carrier->capacityBytes(sourcePath);
    if (capacity == 0) {
        return Res::fail("Файл не годится как носитель: он слишком короткий или повреждён");
    }
    if (message.byteLength() > capacity) {
        return Res::fail("Сообщение не помещается: влезает " + std::to_string(capacity) +
                         " байт, а нужно " + std::to_string(message.byteLength()));
    }

    domain::SecretEnvelope envelope;
    if (!m_random.fill(envelope.salt.data(), envelope.salt.size()) ||
        !m_random.fill(envelope.nonce.data(), envelope.nonce.size())) {
        return Res::fail("Система не выдала случайные данные. Без них шифровать нельзя");
    }

    const auto key = m_keyDerivation.derive(message.password(), envelope.salt);

    envelope.ciphertext.assign(message.text().begin(), message.text().end());
    m_cipher.apply(key, envelope.nonce, envelope.ciphertext);

    const auto authKey = m_authenticator.tag(
        key.data(), key.size(),
        reinterpret_cast<const uint8_t*>(kAuthLabel), sizeof(kAuthLabel) - 1);

    envelope.tag = m_authenticator.tag(authKey.data(), authKey.size(),
                                       envelope.ciphertext.data(),
                                       envelope.ciphertext.size());

    const domain::Status stored =
        carrier->embed(sourcePath, destinationPath, envelope.serialize());
    if (!stored) {
        return Res::fail(stored.error());
    }

    HideReport report;
    report.messageBytes = message.byteLength();
    report.capacityBytes = capacity;
    report.concealment = carrier->concealment();
    report.carrierDescription = carrier->describe();
    return Res::ok(report);
}

}
