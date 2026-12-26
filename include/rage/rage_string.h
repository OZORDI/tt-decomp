/**
 * rage_string.h — functions for C strings
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** A copy that rage_free releases; null for null. @ 0x820C29E0 */
char* rage_strDuplicate(const char* text);
/** Releases *destination and puts a copy of the text there. @ 0x820CEC58 */
void rage_strReplace(char** destination, const char* text);
/** Like snprintf, but returns the text. @ 0x820C0B40 */
char* rage_snprintf(char* text, size_t size, const char* format, ...);
/** Finds a character from 0 to 255; no other number is ever found. @ 0x824321B0 */
const char* rage_strchr(const char* text, int character);
/** Compares without regard to upper and lower case. @ 0x82433A40 */
int _stricmp(const char* a, const char* b);

#ifdef __cplusplus
}

/** Copies a path of at most `size` bytes, in lower case and with '/' instead of '\\'. @ 0x820F0908 */
void phNormalizePath(char* out, const char* path, int size);
#endif
