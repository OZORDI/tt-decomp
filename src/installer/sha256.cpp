/**
 * sha256.cpp — digests of files, to know them again
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. FIPS 180-4; Apple's systems have it in their library, where the processor does the work.
 */
#include "installer/sha256.hpp"

#include <algorithm>
#include <cstring>

#if defined(__APPLE__)
#include <CommonCrypto/CommonDigest.h>
#endif

namespace installer {

namespace {

#if defined(__APPLE__)

class Hasher {
public:
    Hasher() { CC_SHA256_Init(&m_context); }
    void Add(const uint8_t* pData, size_t size) {
        while (size != 0) {
            const size_t part = std::min<size_t>(size, 1u << 30);
            CC_SHA256_Update(&m_context, pData, static_cast<CC_LONG>(part));
            pData += part;
            size -= part;
        }
    }
    Digest Finish() {
        Digest digest;
        CC_SHA256_Final(digest.data(), &m_context);
        return digest;
    }

private:
    CC_SHA256_CTX m_context;
};

#else

/** The first 32 bits of the fractions of the cube roots of the first 64 primes. */
constexpr uint32_t kRound[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5, 0xd807aa98, 0x12835b01, 0x243185be,
    0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174, 0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa,
    0x5cb0a9dc, 0x76f988da, 0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967, 0x27b70a85,
    0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85, 0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3,
    0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070, 0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f,
    0x682e6ff3, 0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};

uint32_t Turn(uint32_t value, int count) {
    return value >> count | value << (32 - count);
}

class Hasher {
public:
    void Add(const uint8_t* pData, size_t size) {
        m_length += size;
        while (size != 0) {
            const size_t part = std::min(size, sizeof(m_block) - m_used);
            std::memcpy(m_block + m_used, pData, part);
            m_used += part;
            pData += part;
            size -= part;
            if (m_used == sizeof(m_block)) {
                Mix();
                m_used = 0;
            }
        }
    }
    Digest Finish() {
        const uint64_t bits = m_length * 8;
        const uint8_t mark = 0x80, zero = 0;
        Add(&mark, 1);
        while (m_used != 56) {
            Add(&zero, 1);
        }
        uint8_t length[8];
        WriteBig32(length, static_cast<uint32_t>(bits >> 32));
        WriteBig32(length + 4, static_cast<uint32_t>(bits));
        Add(length, 8);
        Digest digest;
        for (int i = 0; i < 8; ++i) {
            WriteBig32(&digest[i * 4], m_state[i]);
        }
        return digest;
    }

private:
    void Mix() {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i) {
            w[i] = ReadBig32(m_block + 4 * i);
        }
        for (int i = 16; i < 64; ++i) {
            const uint32_t a = Turn(w[i - 15], 7) ^ Turn(w[i - 15], 18) ^ w[i - 15] >> 3;
            const uint32_t b = Turn(w[i - 2], 17) ^ Turn(w[i - 2], 19) ^ w[i - 2] >> 10;
            w[i] = w[i - 16] + a + w[i - 7] + b;
        }
        uint32_t s[8];
        std::memcpy(s, m_state, sizeof(s));
        for (int i = 0; i < 64; ++i) {
            const uint32_t first = s[7] + (Turn(s[4], 6) ^ Turn(s[4], 11) ^ Turn(s[4], 25)) + ((s[4] & s[5]) ^ (~s[4] & s[6])) + kRound[i] + w[i];
            const uint32_t second = (Turn(s[0], 2) ^ Turn(s[0], 13) ^ Turn(s[0], 22)) + ((s[0] & s[1]) ^ (s[0] & s[2]) ^ (s[1] & s[2]));
            std::memmove(s + 1, s, 7 * sizeof(s[0]));
            s[4] += first;
            s[0] = first + second;
        }
        for (int i = 0; i < 8; ++i) {
            m_state[i] += s[i];
        }
    }

    uint32_t m_state[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    uint8_t m_block[64];
    size_t m_used = 0;
    uint64_t m_length = 0;
};

#endif

}  // namespace

Digest GetDigest(const void* pData, size_t size) {
    Hasher hasher;
    hasher.Add(static_cast<const uint8_t*>(pData), size);
    return hasher.Finish();
}

Digest GetDigest(const ByteSource& source) {
    Hasher hasher;
    Buffer part(4 << 20);
    for (uint64_t at = 0; at < source.Size(); at += part.Size()) {
        const size_t size = static_cast<size_t>(std::min<uint64_t>(part.Size(), source.Size() - at));
        source.Read(at, part.Data(), size);
        hasher.Add(part.Data(), size);
    }
    return hasher.Finish();
}

std::string ToHex(const Digest& digest, size_t count) {
    static const char kDigits[] = "0123456789abcdef";
    std::string text;
    for (size_t i = 0; i < count && i < digest.size(); ++i) {
        text += kDigits[digest[i] >> 4];
        text += kDigits[digest[i] & 15];
    }
    return text;
}

}  // namespace installer
