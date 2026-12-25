/**
 * host_text.h - printing into a buffer that the original does not protect
 * Rockstar Presents Table Tennis
 *
 * Where the original overruns its buffer with a text that is too long, the host cuts the text off.
 */
#pragma once

#include <stdarg.h>
#include <stddef.h>
#include <stdio.h>

#include "platform/platform.h"

#ifdef __cplusplus
extern "C" {
#endif

/** vsprintf; `size` is that of the buffer. Returns the length of the text in the buffer. */
#if TT_PLATFORM_XBOX360
static inline int hostText_Print(char* text, size_t size, const char* format, va_list arguments)
{
    (void)size;
    return vsprintf(text, format, arguments);
}
#else
int hostText_Print(char* text, size_t size, const char* format, va_list arguments);
#endif

#ifdef __cplusplus
}
#endif
