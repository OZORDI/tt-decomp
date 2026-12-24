/**
 * at_types.cpp — what the hash maps with names share
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>

namespace rage {

/**
 * ComputeHash @ 0x8223A818 | size: 0x50 — ELF hash over signed characters.
 * 0x82165338 is the same code for a pointer to the string pointer.
 */
uint32_t ComputeHash(const char* text) {
    uint32_t hash = 0;
    for (int8_t c = static_cast<int8_t>(*text); c != 0; c = static_cast<int8_t>(*++text)) {
        hash = (hash << 4) + static_cast<uint32_t>(static_cast<int32_t>(c));
        const uint32_t highBits = hash & 0xF0000000;
        hash ^= highBits ^ (highBits >> 24);
    }
    return hash;
}

}  // namespace rage

/**
 * atHashMap_ChooseBucketCount @ 0x8223A710 | size: 0x108
 *
 * Smallest bucket count from a fixed list of primes that is above `entryCount`,
 * or 0 when there is none.
 */
extern "C" uint16_t atHashMap_ChooseBucketCount(uint16_t entryCount) {
    static constexpr uint16_t PRIMES[] = {0x000B, 0x001D, 0x003B, 0x006B, 0x00BF, 0x014B, 0x0233, 0x03B9,
                                          0x0649, 0x0AA9, 0x120D, 0x1EA1, 0x33F1, 0x582B, 0x95CF, 0xFE8F};
    for (const uint16_t prime : PRIMES) {
        if (entryCount < prime) {
            return prime;
        }
    }
    return 0;
}
