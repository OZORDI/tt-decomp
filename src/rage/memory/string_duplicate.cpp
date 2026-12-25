/**
 * string_duplicate.cpp — copies of C strings and formatted text
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "rage/rage_allocator.h"
#include "rage/rage_string.h"

#if defined(__powerpc__)
extern "C" int _vsnprintf(char* text, size_t size, const char* format, va_list arguments);    // @ 0x82432958
#endif
extern "C" void* rage_Alloc(uint32_t byteCount);  // @ 0x820DEC88 (was xe_EC88) — operator new

/**
 * rage_strDuplicate @ 0x820C29E0 | size: 0x78
 *
 * Returns a copy of `text` made with operator new, or null for a null string.
 */
extern "C" char* rage_strDuplicate(const char* text) {
    if (text == nullptr) {
        return nullptr;
    }
    uint32_t size = static_cast<uint32_t>(std::strlen(text)) + 1;
    return static_cast<char*>(std::memcpy(rage_Alloc(size), text, size));
}

/** rage_strReplace @ 0x820CEC58 | size: 0x4C — replaces a text by a copy of another. */
extern "C" void rage_strReplace(char** destination, const char* text) {
    char* const copy = rage_strDuplicate(text);
    rage_free(*destination);
    *destination = copy;
}

/**
 * rage_snprintf @ 0x820C0B40 | size: 0x60
 *
 * Unlike snprintf this returns the text. The C library of the console writes no end mark if the text is too long for
 * the size, so that is set here.
 */
extern "C" char* rage_snprintf(char* text, size_t size, const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
#if defined(__powerpc__)
    text[size - 1] = '\0';
    _vsnprintf(text, size - 1, format, arguments);
#else
    std::vsnprintf(text, size, format, arguments);
#endif
    va_end(arguments);
    return text;
}
