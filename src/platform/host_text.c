/**
 * host_text.c - printing as the C library of the console does it
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */

#include "platform/host_text.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if !TT_PLATFORM_XBOX360

/**
 * As in the C library of the console: no end mark if the text does not fit with one, and -1 if it does not fit at all.
 * The text is complete before the buffer changes, because the game also prints a buffer into itself.
 */
int _vsnprintf(char* text, size_t size, const char* format, va_list arguments)
{
    va_list copy;
    va_copy(copy, arguments);
    const int length = vsnprintf(NULL, 0, format, copy);
    va_end(copy);
    if (length < 0) {
        return -1;
    }

    char* const complete = malloc((size_t)length + 1);
    if (complete == NULL) {
        return -1;
    }
    vsnprintf(complete, (size_t)length + 1, format, arguments);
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
