#include "infrastructure/crypto/ChaCha20Cipher.h"

#include <cstring>

namespace infrastructure {
namespace {

constexpr size_t kBlockSize = 64;

constexpr uint32_t kFirstCounter = 1;

inline uint32_t rotateLeft(uint32_t x, int n) {
    return (x << n) | (x >> (32 - n));
}

inline void quarterRound(uint32_t& a, uint32_t& b, uint32_t& c, uint32_t& d) {
    a += b; d ^= a; d = rotateLeft(d, 16);
    c += d; b ^= c; b = rotateLeft(b, 12);
    a += b; d ^= a; d = rotateLeft(d, 8);
    c += d; b ^= c; b = rotateLeft(b, 7);
}

inline uint32_t loadLittleEndian32(const uint8_t* p) {
    return static_cast<uint32_t>(p[0]) |
           (static_cast<uint32_t>(p[1]) << 8) |
           (static_cast<uint32_t>(p[2]) << 16) |
           (static_cast<uint32_t>(p[3]) << 24);
}

void generateBlock(const uint32_t state[16], uint8_t output[kBlockSize]) {
    uint32_t x[16];
    std::memcpy(x, state, sizeof(x));

    for (int i = 0; i < 10; ++i) {
        quarterRound(x[0], x[4], x[8],  x[12]);
        quarterRound(x[1], x[5], x[9],  x[13]);
        quarterRound(x[2], x[6], x[10], x[14]);
        quarterRound(x[3], x[7], x[11], x[15]);

        quarterRound(x[0], x[5], x[10], x[15]);
        quarterRound(x[1], x[6], x[11], x[12]);
        quarterRound(x[2], x[7], x[8],  x[13]);
        quarterRound(x[3], x[4], x[9],  x[14]);
    }

    for (int i = 0; i < 16; ++i) {
        const uint32_t value = x[i] + state[i];
        output[i * 4 + 0] = static_cast<uint8_t>(value);
        output[i * 4 + 1] = static_cast<uint8_t>(value >> 8);
        output[i * 4 + 2] = static_cast<uint8_t>(value >> 16);
        output[i * 4 + 3] = static_cast<uint8_t>(value >> 24);
    }
}

}

void ChaCha20Cipher::apply(const std::array<uint8_t, kKeySize>& key,
                           const std::array<uint8_t, kNonceSize>& nonce,
                           std::vector<uint8_t>& data) const {
    uint32_t state[16];

    state[0] = 0x61707865u;
    state[1] = 0x3320646eu;
    state[2] = 0x79622d32u;
    state[3] = 0x6b206574u;
    for (int i = 0; i < 8; ++i) {
        state[4 + i] = loadLittleEndian32(key.data() + i * 4);
    }
    state[12] = kFirstCounter;
    for (int i = 0; i < 3; ++i) {
        state[13 + i] = loadLittleEndian32(nonce.data() + i * 4);
    }

    uint8_t keyStream[kBlockSize];
    for (size_t offset = 0; offset < data.size(); offset += kBlockSize) {
        generateBlock(state, keyStream);
        const size_t count = (data.size() - offset < kBlockSize)
                                 ? (data.size() - offset)
                                 : kBlockSize;
        for (size_t i = 0; i < count; ++i) {
            data[offset + i] ^= keyStream[i];
        }
        ++state[12];
    }
}

}
