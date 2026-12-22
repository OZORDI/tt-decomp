/**
 * fiAsciiTokenizerState.hpp — Native ASCII tokenizer input state.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * This preserves the existing host record, not the PPC32 object layout. The
 * original offsets documented below are evidence references only. Guest object
 * pointers and virtual dispatch require an adapter; neither is provided here.
 * The other legacy fiAsciiTokenizer class declarations are not this record.
 */
#pragma once

#include "rage/fiStreamBuf.h"

#include <cstdint>

namespace rage {

struct fiAsciiTokenizerState {
    void* m_pVTable;                       // Original +0x00; not dispatched by these methods.
    std::uint32_t m_objectFlags;           // Original +0x04; legacy opaque word, not interpreted here.
    std::int32_t m_lineNumber;             // Original +0x08; increments with 32-bit wraparound.
    fiStreamBuf* m_pInputStream;           // Original +0x0C; live host stream, not FILE* or a handle.
    std::int32_t m_currentChar;            // Original +0x10; lookahead, distinct from ReadChar's result.
    std::int32_t m_parseMode;              // Original +0x14; initialized to 2.
    std::int32_t m_pushbackCount;          // Original +0x18; valid range 0..128.
    char m_aPushbackBuffer[128];           // Original +0x1C; last-in, first-out bytes.
    const char* m_pAdditionalTokenDelimiters; // Original +0x9C; reset clears this pointer.
    std::int32_t m_parseScratchState;      // Original +0xA0; NOT cleared by the input reset.

    // Input preconditions: a live native stream and valid pushback count.
    // ReadChar advances the input and line counter, but does not change lookahead.
    std::int32_t ReadChar();               // @ 0x822E53F8 | size: 0x68
    void SkipComment();                   // @ 0x822E5460 | size: 0xF0

    // tokenLength must equal the non-overlapping NUL-terminated token's length.
    // Maximum is 127 bytes, or 125 when added quotes are needed. Existing
    // pushback is replaced; lookahead and the line counter remain untouched.
    void PushToken(const char* token, std::int32_t tokenLength); // @ 0x822E5310 | size: 0xE4

    // Returns the number of bytes STORED, not a boolean or the untruncated size.
    // outputCapacity is nonnegative. Non-null output has at least max(1, capacity)
    // writable bytes; null output is permitted only with capacity <= 1. Excess
    // token bytes are consumed, not left pending. No locale or escape processing.
    std::int32_t ReadToken(char* output, std::int32_t outputCapacity); // @ 0x822E5550 | size: 0x354
};

// Existing host entry point: rewind the stream, then reset input state. The
// original ignores seek errors. Existing null-state/null-stream compatibility
// is retained here and is not a property of the original guest routine.
void InitializeAsciiTokenizerState(fiAsciiTokenizerState* state); // @ 0x822E52B0 | size: 0x5C

} // namespace rage

extern "C" void rage_52B0_1(rage::fiAsciiTokenizerState* state);
