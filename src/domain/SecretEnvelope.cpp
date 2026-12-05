#include "domain/SecretEnvelope.h"

#include <cstring>

namespace domain {
namespace {

constexpr uint8_t kMagicBytes[SecretEnvelope::kMagicSize] = { 'W', 'C', 'R', '2' };

void appendBigEndian32(std::vector<uint8_t>& out, uint32_t value) {
    out.push_back(static_cast<uint8_t>(value >> 24));
    out.push_back(static_cast<uint8_t>(value >> 16));
    out.push_back(static_cast<uint8_t>(value >> 8));
    out.push_back(static_cast<uint8_t>(value));
}

uint32_t readBigEndian32(const uint8_t* p) {
    return (static_cast<uint32_t>(p[0]) << 24) |
           (static_cast<uint32_t>(p[1]) << 16) |
           (static_cast<uint32_t>(p[2]) << 8) |
           static_cast<uint32_t>(p[3]);
}

}

const uint8_t* SecretEnvelope::magic() {
    return kMagicBytes;
}

std::vector<uint8_t> SecretEnvelope::serialize() const {
    std::vector<uint8_t> out;
    out.reserve(totalSize());

    out.insert(out.end(), kMagicBytes, kMagicBytes + kMagicSize);
    out.insert(out.end(), salt.begin(), salt.end());
    out.insert(out.end(), nonce.begin(), nonce.end());
    out.insert(out.end(), tag.begin(), tag.end());
    appendBigEndian32(out, static_cast<uint32_t>(ciphertext.size()));
    out.insert(out.end(), ciphertext.begin(), ciphertext.end());

    return out;
}

bool SecretEnvelope::peekCiphertextLength(const uint8_t* header, size_t headerSize,
                                          uint32_t& lengthOut) {
    if (!header || headerSize < kHeaderSize) return false;
    if (std::memcmp(header, kMagicBytes, kMagicSize) != 0) return false;

    lengthOut = readBigEndian32(header + kMagicSize + kSaltSize + kNonceSize + kTagSize);
    return true;
}

bool SecretEnvelope::parse(const std::vector<uint8_t>& raw, SecretEnvelope& out) {
    if (raw.size() < kHeaderSize) return false;

    uint32_t length = 0;
    if (!peekCiphertextLength(raw.data(), raw.size(), length)) return false;
    if (length == 0 || raw.size() < kHeaderSize + length) return false;

    const uint8_t* p = raw.data() + kMagicSize;
    std::memcpy(out.salt.data(), p, kSaltSize);
    p += kSaltSize;
    std::memcpy(out.nonce.data(), p, kNonceSize);
    p += kNonceSize;
    std::memcpy(out.tag.data(), p, kTagSize);

    const uint8_t* body = raw.data() + kHeaderSize;
    out.ciphertext.assign(body, body + length);
    return true;
}

}
