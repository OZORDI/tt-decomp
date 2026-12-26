/**
 * ph_tokenizer.hpp — the fiAsciiTokenizer methods used by the physics loaders, which pass the tokenizer as void*.
 * Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"

#include "rage/fiAsciiTokenizer.hpp"

#include <stdint.h>
#include <string.h>

void fiAsciiTokenizer_ExpectToken(void* tokenizer, const char* name);  // drops a token that should be `name`  @ 0x822E58A8


inline rage::fiBaseTokenizer& phTokenizer(void* tokenizer) {
    return *static_cast<rage::fiBaseTokenizer*>(tokenizer);
}

inline int phTokenizer_GetToken(void* tokenizer, char* out, int size) {
    return phTokenizer(tokenizer).GetToken(out, size);
}

inline int phTokenizer_GetInt(void* tokenizer) {
    return phTokenizer(tokenizer).GetInt();
}

inline float phTokenizer_GetFloat(void* tokenizer) {
    return phTokenizer(tokenizer).GetFloat();
}

inline void phTokenizer_GetVector3(void* tokenizer, float* out) {
    phTokenizer(tokenizer).GetVector3NoStage(out);
}

/** Reads and drops one token; the name is passed but not compared. */
inline void phTokenizer_SkipToken(void* tokenizer, const char* name) {
    phTokenizer(tokenizer).SkipToken(name);
}

inline const char* phTokenizer_GetFileName(const void* tokenizer) {
    return static_cast<const rage::fiBaseTokenizer*>(tokenizer)->m_pFileName;
}
