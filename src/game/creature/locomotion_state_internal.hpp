/**
 * locomotion_state_internal.hpp - helpers of the locomotion states
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstring>

extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0, empty in the retail build
/** Consumes the next token and returns non-zero if it equals name, else leaves it unread. */
extern int fiAsciiTokenizer_CheckTokenNoCase(void* tokenizer, const char* name, int consume);  // @ 0x822E59C8 (was ph_59C8)
/** Reads a word; returns its length, 0 for an empty one. */
extern "C" int util_5A70(void* tokenizer, void* buffer, int maxLength, int delimiter, int skipBlanks);

namespace rage {
class fiAsciiTokenizer;
}

inline void SetIdentity(float* matrix) {
    std::memset(matrix, 0, 16 * sizeof(float));
    matrix[0] = matrix[5] = matrix[10] = 1.0f;
}

inline void CopyMatrix(float* out, const float* matrix) {
    std::memcpy(out, matrix, 16 * sizeof(float));
}

inline bool MatchToken(rage::fiAsciiTokenizer* tokenizer, const char* name) {
    return (fiAsciiTokenizer_CheckTokenNoCase(tokenizer, name, 1) & 0xFF) != 0;
}

inline void ReadName(rage::fiAsciiTokenizer* tokenizer, char (&name)[256]) {
    while (util_5A70(tokenizer, name, 255, '\n', 1) == 0) {
    }
}

/** Keeps v within [0, 1]; NaN gives 0. */
inline float ClampUnit(float v) {
    return v >= 0.0f ? (v >= 1.0f ? 1.0f : v) : 0.0f;
}
