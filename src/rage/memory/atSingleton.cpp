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
extern void SinglesNetworkClient_A508_h(void* self, void* argument);         // @ 0x8219A508
extern void atSingleton_B848(void* self, void* argument);       // @ 0x8219B848
extern int32_t atSingleton_8210_g(void* self, uint32_t a, uint32_t b, uint32_t c,
                                  uint32_t d, uint32_t e, uint32_t f);       // @ 0x82368210

extern uint8_t* g_pGameData;       // @ 0x825EAB28
extern uint8_t* g_pShell;          // @ 0x825EAB30
extern const uint32_t g_unk825C4B78[47][2];  // @ 0x825C4B78 — {event name, word} for each match event

/**
 * pongPlayer_Destruct @ 0x8218B410 | size: 0x2E0
 *
 * Body of pongPlayer's destructor (vtables 0x8203A43C, 0x8203A46C and
 * 0x8203A47C). Deletes the owned objects, then resets the vtables of the
 * members and base classes. The members at +0x1F8, +0x5DC, +0x9C0, +0xDA4,
 * +0xE70, +0xF3C, +0x1328 and +0x1714 are FloatAverager variants.
 */
void pongPlayer_Destruct(void* self) {
    const auto deleteObject = [](uint32_t& field) {
        if (field != 0) {
            void* object = GuestPointer(field);
            using DestroyFn = void (*)(void* self, int32_t deleteFlag);
            GuestVirtual<DestroyFn>(object, 0)(object, 1);
        }
        field = 0;
    };

    Field<uint32_t>(self, 0x00) = 0x8203A43C;
    Field<uint32_t>(self, 0x04) = 0x8203A46C;
    Field<uint32_t>(self, 0x08) = 0x8203A47C;
    deleteObject(Field<uint32_t>(self, 0x1C4));
    deleteObject(Field<uint32_t>(self, 0x17F4));
    deleteObject(Field<uint32_t>(self, 0x1840));

    // Array {elements, u16 count, u16 capacity} at +0x1814.
    for (int32_t i = 0; i < Field<uint16_t>(self, 0x1818); ++i) {
        deleteObject(static_cast<uint32_t*>(GuestPointer(Field<uint32_t>(self, 0x1814)))[i]);
    }

    deleteObject(Field<uint32_t>(self, 0x181C));
    deleteObject(Field<uint32_t>(self, 0x1EC));
    deleteObject(Field<uint32_t>(self, 0x1F0));
    deleteObject(Field<uint32_t>(self, 0x1F4));
    rage_free(GuestPointer(Field<uint32_t>(self, 0x17F0)));
    Field<uint32_t>(self, 0x17F0) = 0;
    deleteObject(Field<uint32_t>(self, 0x17FC));
    deleteObject(Field<uint32_t>(self, 0x1800));
    for (size_t offset = 0x1804; offset < 0x1814; offset += 4) {
        rage_free(GuestPointer(Field<uint32_t>(self, offset)));
        Field<uint32_t>(self, offset) = 0;
    }

    Field<uint32_t>(self, 0x185C) = 0x820276C4;
    if (Field<uint16_t>(self, 0x181A) != 0) {
        rage_free(GuestPointer(Field<uint32_t>(self, 0x1814)));
    }
    for (const size_t offset : {0x1714, 0xE70, 0xDA4}) {
        Field<uint32_t>(self, offset) = 0x8203A91C;
    }
    for (const size_t offset : {0x1328, 0xF3C, 0x9C0, 0x5DC, 0x1F8}) {
        Field<uint32_t>(self, offset) = 0x8203A910;
    }
    Field<uint32_t>(self, 0x04) = 0x82027B34;
    Field<uint32_t>(self, 0x00) = 0x820276C4;
}

/**
 * atSingleton_vfn_0_A4C0_1 @ 0x821CA4C0 | size: 0x70 (vtable slot 0)
 *
 * gdMotionRangeMgr's deleting destructor. Returns `self`.
 */
void* atSingleton_vfn_0_A4C0_1(void* self, uint32_t flags) {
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
 * atSingleton_rtti_92D4_1 @ 0x8219C528 | size: 0x88
 *
 * Runs 0x8219A508 and 0x8219B848, unless the word at +0x14 of
 * g_pGameData is positive or the byte at +0x240 of g_pShell is set.
 */
void atSingleton_rtti_92D4_1(void* self, void* argument) {
    if (Field<int32_t>(g_pGameData, 0x14) > 0 || Field<uint8_t>(g_pShell, 0x240) != 0) {
        return;
    }
    SinglesNetworkClient_A508_h(self, argument);
    atSingleton_B848(self, argument);
}

/**
 * atSingleton_FC98_p39 @ 0x8225FC98 | size: 0x70
 *
 * Event id (0x4001 and up) for the name of a match event such as
 * "ServiceAce", or 0 for an unknown name.
 */
uint16_t atSingleton_FC98_p39(const char* name) {
    for (int i = 0; i < 47; ++i) {
        const auto* entry = static_cast<const uint8_t*>(GuestPointer(g_unk825C4B78[i][0]));
        const auto* text = reinterpret_cast<const uint8_t*>(name);
        while (*entry != 0 && *entry == *text) {
            ++entry;
            ++text;
        }
        if (*entry == *text) {
            return static_cast<uint16_t>(0x4001 + i);
        }
    }
    return 0;
}

/**
 * atSingleton_1E38_h @ 0x823D1E38 | size: 0x138
 *
 * StartBeforeSyncState, going by its messages: sets a state machine up to
 * enter `state` (stored at +0x34) after a synchronisation. While waiting
 * (machine state 6) it ends the wait first; otherwise it refuses when a
 * synchronisation is already under way (+0x3C). `name` is only printed.
 */
bool atSingleton_1E38_h(void* self, const uint32_t* first, const uint32_t* second, uint32_t state,
                        float value, const char* name) {
    using MachineFn = void (*)(void* self);

    if (Field<int32_t>(self, 0x0C) == 6) {
        nop_8240E6D0("StartBeforeSyncState %s, killing wait time", name);
        GuestVirtual<MachineFn>(self, 3)(self);
        PostGameMessage(0x3806, 0x80, 0, 0);
        Field<uint8_t>(g_pGameData, 0x14F) = 0;
    } else {
        if (Field<int32_t>(self, 0x3C) != 0) {
            nop_8240E6D0("Cannot StartBeforeSyncState %s, still syncing", name);
            return false;
        }
        nop_8240E6D0("StartBeforeSyncState %s", name);
        GuestVirtual<MachineFn>(self, 3)(self);
    }

    for (size_t i = 0; i < 4; ++i) {
        Field<uint32_t>(self, 0x14 + i * 4) = first[i];
        Field<uint32_t>(self, 0x24 + i * 4) = second[i];
    }
    Field<float>(self, 0x40) = value;
    Field<int32_t>(self, 0x3C) = 2;
    Field<uint32_t>(self, 0x34) = state;
    fsmMachine_SetNextState(self, 1);
    return true;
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
