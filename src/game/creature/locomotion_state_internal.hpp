/**
 * locomotion_state_internal.hpp - helpers of the locomotion states
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstring>

#include "rage/fiAsciiTokenizer.hpp"

extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in the retail build
/** Consumes the next token and returns true if it equals name, else leaves it unread. */
extern bool fiAsciiTokenizer_CheckTokenNoCase(void* tokenizer, const char* name, int consume);  // @ 0x822E59C8 (was ph_59C8)

/** The w lanes of the three axes keep what they had. */
inline void SetIdentity(float* matrix) {
    for (int axis = 0; axis < 3; axis++) {
        for (int lane = 0; lane < 3; lane++) {
            matrix[4 * axis + lane] = axis == lane ? 1.0f : 0.0f;
        }
    }
    std::memset(&matrix[12], 0, 4 * sizeof(float));
}

inline void CopyMatrix(float* out, const float* matrix) {
    std::memcpy(out, matrix, 16 * sizeof(float));
}

inline bool MatchToken(rage::fiAsciiTokenizer* tokenizer, const char* name) {
    return fiAsciiTokenizer_CheckTokenNoCase(tokenizer, name, 1);
}

inline void ReadName(rage::fiAsciiTokenizer* tokenizer, char (&name)[256]) {
    while (tokenizer->ReadLine(name, 255, '\n', true) == 0) {
    }
}

/** Keeps v within [0, 1]; NaN gives 0. */
inline float ClampUnit(float v) {
    return v >= 0.0f ? (v >= 1.0f ? 1.0f : v) : 0.0f;
}
