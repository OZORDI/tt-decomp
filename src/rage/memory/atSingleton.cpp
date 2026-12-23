/**
 * atSingleton.cpp — game-class routines that the disassembler named atSingleton
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Nothing here manages singletons. Each routine belongs to the class named in
 * its comment, or to one that has not been identified.
 */

#include "memory_internal.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);          // @ 0x8240E6D0 — debug print, empty in retail
extern "C" void fsmMachine_SetNextState(void* machine, int32_t state);       // @ 0x82222800 (was hsmContext_SetNextState_2800)
extern void atArray_Clear(void* array);                         // @ 0x821A8070
extern void PostGameMessage(int32_t message, int32_t a, int32_t b, int32_t c);  // @ 0x8225E6E0 (was pg_E6E0) — posts a message
extern int32_t atSingleton_8210_g(void* self, uint32_t a, uint32_t b, uint32_t c,
                                  uint32_t d, uint32_t e, uint32_t f);       // @ 0x82368210

extern uint8_t* g_pGameData;       // @ 0x825EAB28

/**
 * gdMotionRangeMgr_Destructor @ 0x821CA4C0 (was atSingleton_vfn_0_A4C0_1) | size: 0x70 (vtable slot 0)
 *
 * gdMotionRangeMgr's deleting destructor. Returns `self`.
 */
void* gdMotionRangeMgr_Destructor(void* self, uint32_t flags) {
    Field<uint32_t>(self, 0) = 0x8203EA20;
    atArray_Clear(static_cast<uint8_t*>(self) + 4);
    Field<uint32_t>(self, 0) = 0x820276C4;
    if ((flags & 1) != 0) {
        rage_free(self);
    }
    return self;
}

/**
 * atSingleton_vfn_9_8C18_1 @ 0x82368C18 | size: 0xB0 (vtable slot 9)
 *
 * Fails unless bit 28 of the flags at +0x308 is set, and clears it. Then
 * clears the first word of 64 12-byte records at +0x08. Returns E_OUTOFMEMORY
 * when bit 31 or 29 is set afterwards.
 */
uint32_t atSingleton_vfn_9_8C18_1(void* self) {
    constexpr uint32_t RESULT_FAIL = 0x80004005;
    constexpr uint32_t RESULT_OUT_OF_MEMORY = 0x8007000E;

    uint32_t& flags = Field<uint32_t>(self, 0x308);
    if ((flags & 0x10000000) == 0) {
        return RESULT_FAIL;
    }
    flags &= ~0x10000000u;
    atSingleton_8210_g(self, 0, 0, 0, 0, 0, 0);
    for (int i = 0; i < 64; ++i) {
        Field<uint32_t>(self, 0x08 + i * 12) = 0;
    }
    return (flags & 0xA0000000) != 0 ? RESULT_OUT_OF_MEMORY : 0;
}

/**
 * atSingleton_0828_p46 @ 0x82410828 | size: 0xD8
 *
 * Changes each byte using its index, both neighbours and a running value.
 * Not identified; it looks like an obfuscation step.
 */
void atSingleton_ScrambleData(int8_t* data, int length)
{
    if (length <= 0)
        return;

    int lastIndex = length - 1;
    int accumulator = 0;

    for (int i = 0; i < length; i++) {
        // Fast division: accumulator / 13 (magic constant: 0x4EC4EC4F)
        int32_t div13 = static_cast<int32_t>(
            (static_cast<int64_t>(accumulator) * 0x4EC4EC4FL) >> 32);
        div13 = (div13 >> 2) + ((div13 >> 31) & 1);

        // Fast division: i / 5 (magic constant: 0xCCCCCCCD)
        uint32_t div5 = static_cast<uint32_t>(
            (static_cast<uint64_t>(static_cast<uint32_t>(i)) * 0xCCCCCCCDULL) >> 32);
        div5 >>= 2;

        // Modulo: accumulator % 13
        int32_t mod13 = accumulator - (div13 * 13);

        // Base calculation
        int32_t result = static_cast<int32_t>(div5) - mod13 + data[i] + 61;

        // Add previous byte contribution
        if (i > 0) {
            result += data[i - 1];
        }

        // Subtract half of next byte (with sign-aware rounding)
        if (i < lastIndex) {
            int8_t nextByte = data[i + 1];
            int32_t halfNext = (nextByte >> 1);
            // addze: add carry from arithmetic shift
            if (nextByte < 0 && (nextByte & 1))
                halfNext++;
            result -= halfNext;
        }

        // Final scaling: result += result / 255 (rounding adjustment)
        // Magic constant: 0x80808081 for signed multiply-high ÷ 255
        int32_t scaleHigh = static_cast<int32_t>(
            (static_cast<int64_t>(result) * static_cast<int64_t>(
                static_cast<int32_t>(0x80808081))) >> 32);
        scaleHigh += result;
        int32_t scaled = (scaleHigh >> 7) + ((scaleHigh >> 31) & 1);
        result += scaled;

        data[i] = static_cast<int8_t>(result);

        accumulator += 77;
    }
}
