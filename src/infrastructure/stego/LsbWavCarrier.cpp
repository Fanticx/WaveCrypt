#include "infrastructure/stego/LsbWavCarrier.h"

#include "domain/SecretEnvelope.h"

namespace infrastructure {
namespace {

void writeBits(std::vector<int16_t>& samples, const std::vector<uint8_t>& payload) {
    size_t bitIndex = 0;
    for (uint8_t byte : payload) {
        for (int bit = 7; bit >= 0; --bit) {
            const uint8_t value = (byte >> bit) & 1;
            int16_t& sample = samples[bitIndex];
            sample = static_cast<int16_t>((sample & ~1) | value);
            ++bitIndex;
        }
    }
}

std::vector<uint8_t> readBits(const std::vector<int16_t>& samples,
                              size_t offsetBytes, size_t countBytes) {
    std::vector<uint8_t> out(countBytes, 0);
    size_t bitIndex = offsetBytes * 8;
    for (size_t i = 0; i < countBytes; ++i) {
        uint8_t byte = 0;
        for (int bit = 7; bit >= 0; --bit) {
            byte = static_cast<uint8_t>(byte | ((samples[bitIndex] & 1) << bit));
            ++bitIndex;
        }
        out[i] = byte;
    }
    return out;
}

}

LsbWavCarrier::LsbWavCarrier(const application::IAudioDecoder& decoder,
                             const application::IAudioEncoder& encoder)
    : m_decoder(decoder), m_encoder(encoder) {}

bool LsbWavCarrier::supports(const std::wstring& path) const {
    return m_decoder.canDecode(path);
}

size_t LsbWavCarrier::capacityBytes(const std::wstring& path) const {
    const auto audio = m_decoder.decode(path);
    if (!audio) return 0;

    const size_t total = audio.value().samples().size() / 8;
    return total > domain::SecretEnvelope::kHeaderSize
               ? total - domain::SecretEnvelope::kHeaderSize
               : 0;
}

domain::Status LsbWavCarrier::embed(const std::wstring& sourcePath,
                                    const std::wstring& destinationPath,
                                    const std::vector<uint8_t>& payload) const {
    auto decoded = m_decoder.decode(sourcePath);
    if (!decoded) {
        return domain::Status::fail(decoded.error());
    }

    domain::AudioBuffer& audio = decoded.value();
    if (payload.size() * 8 > audio.samples().size()) {
        return domain::Status::fail("Сообщение не помещается в этот файл");
    }

    writeBits(audio.mutableSamples(), payload);
    return m_encoder.encode(destinationPath, audio);
}

domain::Result<std::vector<uint8_t>> LsbWavCarrier::extract(
    const std::wstring& path) const {
    using Res = domain::Result<std::vector<uint8_t>>;

    const auto decoded = m_decoder.decode(path);
    if (!decoded) {
        return Res::fail(decoded.error());
    }

    const std::vector<int16_t>& samples = decoded.value().samples();
    const size_t headerSize = domain::SecretEnvelope::kHeaderSize;
    if (samples.size() / 8 < headerSize) {
        return Res::fail("Файл слишком короткий, в нём ничего не спрятано");
    }

    const std::vector<uint8_t> header = readBits(samples, 0, headerSize);

    uint32_t length = 0;
    if (!domain::SecretEnvelope::peekCiphertextLength(header.data(), header.size(), length)) {
        return Res::fail("В этом файле нет спрятанного сообщения");
    }

    const size_t available = samples.size() / 8 - headerSize;
    if (length == 0 || length > available) {
        return Res::fail("Заголовок повреждён: указана неправдоподобная длина");
    }

    return Res::ok(readBits(samples, 0, headerSize + length));
}

}
