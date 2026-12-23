/**
 * swf_name_hash.cpp — a hash of names that ignores case
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Only the names of values of the Flash scripts use it. Its original name is not known.
 */

#include <cstdint>

/**
 * HashStringUppercase @ 0x8223A868 | size: 0x68
 * ELF hash of the text with ASCII letters in upper case.
 */
uint32_t HashStringUppercase(const char* text) {
    uint32_t hash = 0;
    for (; *text != '\0'; ++text) {
        const auto letter = static_cast<signed char>(*text);
        const int32_t upper = letter >= 'a' && letter <= 'z' ? letter - 0x20 : letter;
        hash = (hash << 4) + static_cast<uint32_t>(upper);
        const uint32_t highBits = hash & 0xF0000000;
        if (highBits != 0) {
            hash ^= highBits ^ (highBits >> 24);
        }
    }
    return hash;
}
