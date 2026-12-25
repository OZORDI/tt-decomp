/**
 * host_text.c - printing as the C library of the console does it
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */

#include "platform/host_text.h"

#include <inttypes.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if !TT_PLATFORM_XBOX360

/**
 * Copies a format with another form for "%p": the console prints all digits of an address and no "0x" in front, and the
 * game reads such texts again (fiDeviceMemory::Create). The caller frees the copy.
 */
static char* CopyFormat(const char* format)
{
    static const char kAddress[] = "%016" PRIXPTR;
    size_t addressCount = 0;
    for (const char* found = strstr(format, "%p"); found != NULL; found = strstr(found + 2, "%p")) {
        ++addressCount;
    }
    char* const copy = malloc(strlen(format) + addressCount * sizeof(kAddress) + 1);
    if (copy == NULL) {
        return NULL;
    }
    char* end = copy;
    while (*format != '\0') {
        if (format[0] == '%' && format[1] == 'p') {
            memcpy(end, kAddress, sizeof(kAddress) - 1);
            end += sizeof(kAddress) - 1;
            format += 2;
        } else if (format[0] == '%' && format[1] == '%') {
            *end++ = *format++;
            *end++ = *format++;
        } else {
            *end++ = *format++;
        }
    }
    *end = '\0';
    return copy;
}

/**
 * As in the C library of the console: no end mark if the text does not fit with one, and -1 if it does not fit at all.
 * The text is complete before the buffer changes, because the game also prints a buffer into itself.
 */
int _vsnprintf(char* text, size_t size, const char* originalFormat, va_list arguments)
{
    char* const format = CopyFormat(originalFormat);
    if (format == NULL) {
        return -1;
    }
    va_list copy;
    va_copy(copy, arguments);
    const int length = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    char* const complete = length >= 0 ? malloc((size_t)length + 1) : NULL;
    if (complete == NULL) {
        free(format);
        return -1;
    }
    vsnprintf(complete, (size_t)length + 1, format, arguments);
    free(format);
    const size_t needed = (size_t)length + 1;
    memcpy(text, complete, needed < size ? needed : size);
    free(complete);
    return (size_t)length <= size ? length : -1;
}

int hostText_Print(char* text, size_t size, const char* format, va_list arguments)
{
    const int length = vsnprintf(text, size, format, arguments);
    return length < (int)size ? length : (int)size - 1;
}

#endif
