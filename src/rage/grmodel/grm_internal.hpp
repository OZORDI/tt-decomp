/**
 * grm_internal.hpp — What the shader and model files need from the rest of the engine
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "rage/fiAsciiTokenizer.hpp"
#include "rage/fiAssetManager.hpp"
#include "rage/fiStreamBuf.h"

extern "C" {
void  nop_8240E6D0(const char* format, ...);                                   // @ 0x8240E6D0  debug log, empty here
void  rage_free(void* pointer);                                                // @ 0x820C00C0
int   _stricmp(const char* a, const char* b);                                  // @ 0x82433A40
char* rage_snprintf(char* text, size_t size, const char* format, ...);             // @ 0x820C0B40
char* rage_strDuplicate(const char* text);                                     // @ 0x820C29E0
int   util_5A70(void* tokenizer, void* buffer, int maxLength, int delimiter, int skipBlanks);  // @ 0x822E5A70
}
/** Lower case, and '/' instead of '\\'. */
void phNormalizePath(char* out, const char* path, int size);                                // @ 0x820F0908
bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);          // @ 0x822E5908
int  fiAsciiTokenizer_CheckTokenNoCase(void* tokenizer, const char* name, int consume);     // @ 0x822E59C8

/** Prepares a tokenizer for a file. The name is only for messages. */
inline void grmStartTokenizer(rage::fiAsciiTokenizer& tokenizer, const char* pName, fiStreamBuf* pStream) {
    tokenizer.m_objectFlags = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pName));
    tokenizer.m_lineNumber = 1;
    tokenizer.m_pStream = pStream;
    tokenizer.m_currentChar = ' ';
    tokenizer.m_lineState = rage::fiAsciiTokenizer::kLineStart;
}

/** strcat that stops at the end of the buffer. */
template <size_t kSize>
void grmAppendText(char (&text)[kSize], const char* pSource) {
    size_t length = strlen(text);
    while (*pSource != '\0' && length < kSize - 1) {
        text[length++] = *pSource++;
    }
    text[length] = '\0';
}
