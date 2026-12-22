/**
 * xam_stubs.c - debug output, end of the title and character conversion
 * Rockstar Presents Table Tennis
 */

#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void Crt_SetLastError(int32_t error);

/** @ 0x82585DCC */
void DbgPrint(const char* fmt, ...)
{
    va_list arguments;
    va_start(arguments, fmt);
    vprintf(fmt, arguments);
    va_end(arguments);
}

/** Ends the title: the host process exits. @ 0x82585D0C */
void XamLoaderTerminateTitle(void)
{
    exit(0);
}

/* ── MultiByteToWideChar ─────────────────────────────────────────────────── */

/** Reads one character. Malformed input gives U+FFFD and advances by a byte. */
static uint32_t DecodeUtf8(const uint8_t** pText, const uint8_t* end)
{
    const uint8_t* text = *pText;
    const uint32_t first = *text++;
    *pText = text;
    if (first < 0x80) {
        return first;
    }

    const int extra = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : 1;
    if (first < 0xC2 || first > 0xF4 || end - text < extra) {
        return 0xFFFD;
    }
    uint32_t code = first & (0x3Fu >> extra);
    for (int i = 0; i < extra; ++i) {
        if ((text[i] & 0xC0) != 0x80) {
            return 0xFFFD;
        }
        code = code << 6 | (text[i] & 0x3F);
    }
    *pText = text + extra;
    return code;
}

/**
 * MultiByteToWideChar @ 0x82566FA8 (was RtlMultiByteToUnicodeN_6FA8_w) | size: 0xD8
 *
 * This is MultiByteToWideChar. A sourceLength of -1 means a terminated string,
 * whose terminator is converted too. Returns the number of UTF-16 units, or 0
 * if they do not fit; with destChars 0 it only counts them.
 *
 * Code page 65001 is UTF-8. For the others the console uses its own code page;
 * here each byte becomes the character with the same number, as in Latin-1.
 * The original's UTF-8 reader (0x82568E10) does not check for malformed input.
 */
int MultiByteToWideChar(uint32_t codePage, uint32_t flags, const char* source,
                        int sourceLength, uint16_t* dest, int destChars)
{
    enum { kCodePageUtf8 = 65001, kErrorInsufficientBuffer = 122 };
    (void)flags;

    const uint8_t* text = (const uint8_t*)source;
    const uint8_t* const end = text + (sourceLength == -1 ? strlen(source) + 1
                                                          : (size_t)sourceLength);
    int count = 0;
    while (text < end) {
        const uint32_t code = codePage == kCodePageUtf8 ? DecodeUtf8(&text, end) : *text++;
        const int unitCount = code > 0xFFFF ? 2 : 1;
        if (destChars != 0) {
            if (count + unitCount > destChars) {
                Crt_SetLastError(kErrorInsufficientBuffer);
                return 0;
            }
            if (unitCount == 2) {
                dest[count] = (uint16_t)(0xD7C0 + (code >> 10));
                dest[count + 1] = (uint16_t)(0xDC00 + (code & 0x3FF));
            } else {
                dest[count] = (uint16_t)code;
            }
        }
        count += unitCount;
    }
    return count;
}
