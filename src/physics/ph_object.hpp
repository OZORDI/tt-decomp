/**
 * ph_object.hpp — phObject.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

// ── phObject  [vtable @ 0x82008918] ──────────────────────────────────────────
// The name comes from the symbol map and is misleading: this is not a physics
// object. It reads a stream through a 64 KB window, decodes it with a 2040-byte
// decoder context and hands the result to an output object. Slots 1-8 are the
// CCal reference-count and lock methods (src/game/misc/cal_object.cpp).
//
// The original is polymorphic; the slots are listed in the comments and called
// through `vtable`, so the C++ class itself declares no virtual functions and
// its fields keep their original offsets on a 32-bit target.
struct phObject {
    // Argument of Initialize(). The last three words are copied unchanged.
    struct InitParams {
        void* m_pInput;         // +0x00 — passed to slot 17 when not null
        void* m_pOutput;        // +0x04 — passed to slot 18 when not null
        uint32_t m_bLockInput;  // +0x08
        uint32_t m_unk0C;       // +0x0C
        uint32_t m_unk10;       // +0x10
    };

    void** vtable;              // +0x000
    uint8_t m_unk04[0x2C];      // +0x004
    void* m_pOutput;            // +0x030 — reference counted
    void* m_pInput;             // +0x034 — reference counted
    uint8_t m_unk38[0x38];      // +0x038 — object embedded at +0x38
    uint32_t m_bLockInput;      // +0x070 — lock the input (slots 3/5) around reads
    uint32_t m_unk74;           // +0x074
    uint32_t m_unk78;           // +0x078
    uint8_t m_unk7C[0x16C];     // +0x07C — objects embedded at +0x7C and +0xC8
    uint32_t m_unk1E8;          // +0x1E8
    uint32_t m_unk1EC;          // +0x1EC
    uint32_t m_unk1F0;          // +0x1F0
    void* m_pStreamContext;     // +0x1F4 — see phObject_CreateStreamContext
    uint32_t m_unk1F8;          // +0x1F8
    uint8_t* m_pReadBuffer;     // +0x1FC — 64 KB window over the input
    uint64_t m_windowOffset;    // +0x200 — input position of the window
    uint32_t m_windowSize;      // +0x208 — valid bytes in the window
    uint32_t m_unk20C;          // +0x20C
    uint32_t m_unk210;          // +0x210

    phObject* ScalarDestructor(uint32_t flags);             // [0]
    int32_t Initialize(const InitParams* params);           // [11]
    int32_t InitializeWith(void* input, void* output);      // [12]
    int32_t InitializeWithInput(void* input);               // [13]
    int32_t InitializeEmpty();                              // [14]
    int32_t Shutdown();                                     // [15]
    int32_t ReopenInput();                                  // [16]
    int32_t SetInput(void* input);                          // [17]
    int32_t SetOutput(void* output);                        // [18]
    int32_t ReleaseInput();                                 // [19]
    int32_t ReleaseOutput();                                // [20]
    void ResetState();                                      // [32]
};
