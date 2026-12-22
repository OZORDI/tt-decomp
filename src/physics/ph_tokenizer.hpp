/**
 * ph_tokenizer.hpp — the fiAsciiTokenizer methods used by the physics loaders,
 * called through the original vtable (0x8202777C). Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"

#include <stdint.h>
#include <string.h>

void fiAsciiTokenizer_ExpectToken(void* tokenizer, const char* name);  // drops a token that should be `name`  @ 0x822E58A8

/** Reads one token and returns whether it is `name`; a token that does not match goes back. */
bool fiAsciiTokenizer_CheckToken(void* tokenizer, const char* name, bool consume);  // case-sensitive @ 0x822E5908 (was ph_5908)
bool fiAsciiTokenizer_CheckTokenNoCase(void* tokenizer, const char* name, int consume);  // ignores case   @ 0x822E59C8 (was ph_59C8)

inline int phTokenizer_GetToken(void* tokenizer, char* out, int size) {
    return phGuestVCall<1, int>(tokenizer, out, size);
}

inline int phTokenizer_GetInt(void* tokenizer) {
    return phGuestVCall<4, int>(tokenizer);
}

inline float phTokenizer_GetFloat(void* tokenizer) {
    return phGuestVCall<5, float>(tokenizer);
}

inline void phTokenizer_GetVector3(void* tokenizer, float* out) {
    phGuestVCall<9>(tokenizer, out);
}

/** Reads and drops one token; the name is passed but not compared. */
inline void phTokenizer_SkipToken(void* tokenizer, const char* name) {
    phGuestVCall<11>(tokenizer, name);
}

inline const char* phTokenizer_GetFileName(const void* tokenizer) {
    return phGuestPtr<const char>(static_cast<const uint32_t*>(tokenizer)[1]);
}

/** A tokenizer object in the original layout, for use on the stack. */
struct phTokenizerStorage {
    uint32_t m_pVtable;         // +0x00
    uint32_t m_pFileName;       // +0x04
    int32_t  m_lineNumber;      // +0x08
    uint32_t m_pStream;         // +0x0C
    int32_t  m_currentChar;     // +0x10
    int32_t  m_lineState;       // +0x14
    int32_t  m_pushbackCount;   // +0x18
    char     m_pushback[0x80];  // +0x1C
    uint32_t m_pDelimiters;     // +0x9C
    int32_t  m_indentDepth;     // +0xA0

    void Init(const char* fileName, void* stream) {
        m_pVtable = 0x8202777C;
        m_pFileName = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(fileName));
        m_lineNumber = 1;
        m_pStream = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(stream));
        m_currentChar = ' ';
        m_lineState = 2;
        m_pushbackCount = 0;
        m_pushback[0] = '\0';
        m_pDelimiters = 0;
        m_indentDepth = 0;
    }
};
static_assert(sizeof(phTokenizerStorage) == 0xA4, "phTokenizerStorage");

void phTokenizer_Construct(phTokenizerStorage* tokenizer);                                     // @ 0x820C2DF0
void phTokenizer_Init(phTokenizerStorage* tokenizer, const char* fileName, void* stream);      // @ 0x822E5278
