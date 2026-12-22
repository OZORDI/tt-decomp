/**
 * string_duplicate.cpp — Heap copy of a C string
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>
#include <cstring>

extern "C" void* rage_Alloc(uint32_t byteCount);  // @ 0x820DEC88 (was xe_EC88) — operator new

/**
 * rage_strDuplicate @ 0x820C29E0 | size: 0x78
 *
 * Returns a copy of `str` made with operator new, or null for a null string.
 */
extern "C" char* rage_strDuplicate(const char* str) {
    if (str == nullptr) {
        return nullptr;
    }
    uint32_t size = static_cast<uint32_t>(std::strlen(str)) + 1;
    return static_cast<char*>(std::memcpy(rage_Alloc(size), str, size));
}
