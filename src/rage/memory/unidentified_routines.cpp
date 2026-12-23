/**
 * unidentified_routines.cpp — routines whose class has not been identified
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The atSingleton_ names come from the disassembler and carry no meaning.
 */

#include "memory_internal.hpp"


extern int32_t atSingleton_BEF0_wrh(void* self, int32_t value);     // @ 0x824BBEF0
extern void atSingleton_BA68_w(const void* target, int32_t value);  // @ 0x824BBA68
extern void rage_FreePhysicalBlock(void* ptr);                      // @ 0x824ADC40

extern "C" void nop_8240E6D0(const char* format, ...);                // @ 0x8240E6D0
extern void datBase_SetState(void* self, int state);                 // @ 0x8244AA58

extern uint8_t* g_pDialogManager;  // @ 0x8271A33C
extern uint8_t g_unk8262F378[];    // @ 0x8262F378 — 128-byte records

namespace {

/** Copies eight rows of 16 bytes; only the destination has a stride. */
void CopyRows8(uint8_t* dest, const uint8_t* source, uint32_t stride) {
    for (int row = 0; row < 8; ++row) {
        for (int column = 0; column < 4; ++column) {
            reinterpret_cast<uint32_t*>(dest)[column] = reinterpret_cast<const uint32_t*>(source)[column];
        }
        source += 16;
        dest += stride;
    }
}

/** Line through (x0, base) with a 12.20 fixed-point slope, constant below x0. */
struct ClampedLine {
    int32_t m_base;   // +0x00
    int32_t m_slope;  // +0x04
    int32_t m_x0;     // +0x08

    /** Value at `x`, minus `x - x0` above x0. */
    int32_t Offset(int32_t x) const {
        if (x <= m_x0) {
            return m_base;
        }
        const int64_t rise = (static_cast<int64_t>(x - m_x0) * m_slope) >> 20;
        return static_cast<int32_t>(rise) + m_base - x + m_x0;
    }
};

}  // namespace

/**
 * atSingleton_BFE8_w @ 0x824BBFE8 | size: 0x1B0
 *
 * Works out an adjustment for `x`, limits it to 27 signed bits and passes it
 * to the object at 0x8200B944. The adjustment comes from the line at +0xC8
 * when +0x08 is set, from atSingleton_BEF0_wrh when +0x24 is set, or from
 * both in turn when +0x30 is set as well.
 */
void atSingleton_BFE8_w(void* self, int32_t x) {
    const bool useLine = Field<int32_t>(self, 0x08) != 0;
    const bool useMapping = Field<int32_t>(self, 0x24) != 0;
    const auto& line = Field<ClampedLine>(self, 0xC8);

    int32_t adjustment = 0;
    if (useMapping && (!useLine || Field<uint32_t>(self, 0x30) != 0)) {
        const int32_t mapped = atSingleton_BEF0_wrh(self, x);
        adjustment = (useLine ? line.Offset(mapped) : 0) - x + mapped;
    } else if (useLine) {
        adjustment = line.Offset(x);
    }

    constexpr int32_t MINIMUM = -0x04000000;
    constexpr int32_t MAXIMUM = 0x03FFFFFF;
    if (adjustment < MINIMUM) {
        adjustment = MINIMUM;
    } else if (adjustment > MAXIMUM) {
        adjustment = MAXIMUM;
    }
    atSingleton_BA68_w(GuestPointer(0x8200B944), adjustment);
}

/**
 * atSingleton_0F80_w @ 0x824F0F80 | size: 0x68
 *
 * Frees the two blocks at +0x00 and +0x04 and then the object. Returns 0.
 */
int32_t atSingleton_0F80_w(void* self) {
    for (size_t offset = 0; offset <= 4; offset += 4) {
        if (Field<uint32_t>(self, offset) != 0) {
            rage_FreePhysicalBlock(GuestPointer(Field<uint32_t>(self, offset)));
            Field<uint32_t>(self, offset) = 0;
        }
    }
    rage_FreePhysicalBlock(self);
    return 0;
}

/**
 * gdTrainingSaveData_Destructor @ 0x821CAC78 (was atSingleton_vfn_0_AC78_1) | size: 0x60 (vtable slot 0)
 *
 * Destructor of an object with a second base class at +4. Returns `self`.
 */
void* gdTrainingSaveData_Destructor(uint8_t* self, uint32_t flag) {
    Field<uint32_t>(self, 4) = 0x8203CFF4;
    Field<uint32_t>(self, 4) = 0x82027B34;
    Field<uint32_t>(self, 0) = 0x820276C4;
    if ((flag & 1) != 0) {
        rage_free(self);
    }
    return self;
}

/**
 * atSingleton_3270_2h @ 0x82513270 | size: 0x1A8
 *
 * Writes six blocks of 8 by 8 16-bit values to three planes: four to the
 * first (a 16 by 16 square) and one each to the others. This is the layout of
 * a 4:2:0 video macroblock. Strides are in 16-bit values.
 */
void atSingleton_3270_2h(const uint8_t* blocks, uint8_t* plane0, uint8_t* plane1, uint8_t* plane2,
                         uint32_t stride0, uint32_t stride12) {
    CopyRows8(plane0, blocks, stride0 * 2);
    CopyRows8(plane0 + 16, blocks + 0x80, stride0 * 2);
    uint8_t* lowerHalf = plane0 + stride0 * 16;
    CopyRows8(lowerHalf, blocks + 0x100, stride0 * 2);
    CopyRows8(lowerHalf + 16, blocks + 0x180, stride0 * 2);
    CopyRows8(plane1, blocks + 0x200, stride12 * 2);
    CopyRows8(plane2, blocks + 0x280, stride12 * 2);
}

/**
 * atSingleton_2208_w @ 0x824B2208 | size: 0xD0
 *
 * Frees the table of rows at +0x224. Row r (from 1 to the count at +0x22) is
 * an array of r pointers, which are only freed for rows above 6.
 */
void atSingleton_2208_w(uint8_t* self) {
    const auto table = [self]() {
        return static_cast<uint32_t*>(GuestPointer(Field<uint32_t>(self, 0x224)));
    };
    const int32_t rowCount = Field<uint16_t>(self, 0x22);
    if (table() == nullptr) {
        return;
    }

    for (int32_t row = 1; row <= rowCount; ++row) {
        if (row > 6) {
            for (int32_t i = 0; i < row; ++i) {
                void* block = GuestPointer(static_cast<uint32_t*>(GuestPointer(table()[row]))[i]);
                if (block != nullptr) {
                    rage_FreePhysicalBlock(block);
                    static_cast<uint32_t*>(GuestPointer(table()[row]))[i] = 0;
                }
            }
        }
        if (table()[row] != 0) {
            rage_FreePhysicalBlock(GuestPointer(table()[row]));
            table()[row] = 0;
        }
    }

    if (table() != nullptr) {
        rage_FreePhysicalBlock(table());
        Field<uint32_t>(self, 0x224) = 0;
    }
}

namespace {

using VirtualFn = void (*)(void* self);
using VirtualWordFn = void (*)(void* self, int value);
using VirtualStatusFn = int32_t (*)(void* self);

}  // namespace

/**
 * atSingleton::SetEnabled @ 0x8244A578 | size: 0xF8 (vtable slot 17)
 *
 * Stores the enable state in bit 7 of the byte at +0x18 and passes a change
 * on to the child object at +0x24. The child is only told of a disable when
 * bit 1 is set, its slot 4 does not fail and bit 6 is set.
 *
 * The state is compared before it is reduced to 0 or 1, so a value above 1
 * always counts as a change.
 */
void atSingleton::SetEnabled(int enableFlag) {
    constexpr uint8_t STATE_ENABLED = 0x80;
    constexpr uint8_t STATE_UNK40 = 0x40;
    constexpr uint8_t STATE_UNK02 = 0x02;

    uint8_t state = Field<uint8_t>(this, 0x18);
    if (enableFlag == ((state & STATE_ENABLED) != 0 ? 1 : 0)) {
        return;
    }

    state = static_cast<uint8_t>(enableFlag != 0 ? state | STATE_ENABLED : state & ~STATE_ENABLED);
    void* child = GuestPointer(Field<uint32_t>(this, 0x24));
    Field<uint8_t>(this, 0x18) = state;
    if (child == nullptr) {
        return;
    }

    if (enableFlag != 0) {
        GuestVirtual<VirtualWordFn>(child, 5)(child, 1);
        return;
    }

    if ((state & STATE_UNK02) != 0 && GuestVirtual<VirtualStatusFn>(child, 4)(child) >= 0 &&
        (Field<uint8_t>(this, 0x18) & STATE_UNK40) != 0) {
        child = GuestPointer(Field<uint32_t>(this, 0x24));
        GuestVirtual<VirtualFn>(child, 6)(child);
    }
}

/**
 * atSingleton::OnTransition @ 0x8245C108 | size: 0xF8 (vtable slot 21)
 *
 * Starts the object. The state at +0x20 becomes 4 from state 3, or from
 * state 4 for type 0 while the counter at +0x10 is zero. State 5 is final and
 * any other state goes to it. Always returns 0.
 */
int atSingleton::OnTransition(int transitionType) {
    const int32_t state = Field<int32_t>(this, 0x20);
    if (state == 5) {
        return 0;
    }
    if (state == 4 && (Field<int32_t>(this, 0x10) != 0 || transitionType != 0)) {
        return 0;
    }
    if (state != 3 && state != 4) {
        datBase_SetState(this, 5);
        return 0;
    }

    if (transitionType == 0) {
        Field<int32_t>(this, 0x10) = 1;
        Field<uint8_t>(this, 0xD4) |= 0x80;
        datBase_SetState(this, 4);
        void* child = GuestPointer(Field<uint32_t>(this, 0x24));
        GuestVirtual<VirtualWordFn>(child, 5)(child, 1);
    } else if (transitionType == 1) {
        datBase_SetState(this, 4);
        void* child = GuestPointer(Field<uint32_t>(this, 0x24));
        Field<uint8_t>(this, 0x38) = 0;
        GuestVirtual<VirtualFn>(child, 12)(child);
    }
    return 0;
}
