/**
 * pong_player_helpers.cpp — Small functions on other objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The symbol map files these functions under pongPlayer, but the object each
 * works on is some other type, described in its comment where it is known.
 */

#include "pong_player_internal.hpp"

#include "game/pong_lerp_queue.hpp"

using namespace pongGuest;

extern uint8_t g_replayStateData[];                          // @ 0x825CB3C0
extern const float g_kFloatConst_5C5938;                     // @ 0x825C5938  -1.0

namespace pongnet { void FormatTime(char* text, float seconds); }        // @ 0x8239BE30
extern void pongPlayer_Deactivate(void* entry);                          // @ 0x8218BDC0
extern int  fxBallSplash2D_5998_g(void* shotEntry);                      // @ 0x821D5998
extern void pongPlayer_4EA0_g(void* vector, float x, float y);           // @ 0x821D4EA0
extern void pongPlayer_5010_g(void* vector, void* output, void* object,
                              int mode);                                 // @ 0x821D5010

namespace {

void* BallObject() {
    return ReadGuestPtr<void>(GuestPtr<void>(g_gameBallStatePtr), 0);
}

// Object of the two functions at 0x82384438 and 0x82384510.
struct TransitionBlend {
    uint8_t  _pad00[4];      // +0x00
    uint32_t m_pObjects;     // +0x04  guest array of guest pointers
    uint16_t m_objectCount;  // +0x08
    uint8_t  _pad0A[38];     // +0x0A
    float    m_value;        // +0x30  0 to 1
    uint8_t  m_section;      // +0x34  non-zero moves the value to 1, zero to 0
    uint8_t  _pad35[3];      // +0x35
    float    m_duration;     // +0x38  seconds
    uint8_t  m_reached;      // +0x3C  section whose goal has been reached
    uint8_t  m_disabled;     // +0x3D
    uint8_t  m_unk3E;        // +0x3E
};

}  // namespace

/**
 * pongPlayer_1510_g @ 0x82391510 | size: 0x5C
 *
 * Stores the float returned by virtual function 2 of the object at +0x0C in
 * that object, passes its member at +0x10 on with the count 50 and returns
 * the member.
 */
void* pongPlayer_1510_g(void* self) {
    uint8_t* inner = ReadGuestPtr<uint8_t>(self, 0x0C);
    const float seconds = CallVirtual<float>(inner, 2);
    FieldAt<float>(inner, 0x0C) = seconds;
    pongnet::FormatTime(reinterpret_cast<char*>(inner + 0x10), seconds);
    return inner + 0x10;
}

/**
 * pongPlayer_5170_w @ 0x82285170 | size: 0x5C
 *
 * True when +0x24 lies in [0.8, 0.89) and +0x20 in [0.99, 1.25).
 */
int pongPlayer_5170_w(void* object) {
    const float first  = FieldAt<float>(object, 0x24);
    const float second = FieldAt<float>(object, 0x20);
    return first >= 0.8f     // @ 0x8202C4E4
        && first < 0.89f     // @ 0x82079B24
        && second >= 0.99f   // @ 0x82079B20
        && second < 1.25f;   // @ 0x8202CFF4
}

/**
 * pongPlayer_AED0_p39 @ 0x8218AED0 | size: 0x6C
 *
 * Reports whether `sequence` is among the sequences of a controller (count at
 * +0x90, pointers at +0x98). Only the log line depends on the outcome.
 */
void pongPlayer_AED0_p39(const void* controller, uint32_t controllerIndex,
                         const void* sequence) {
    const int32_t   count     = FieldAt<int32_t>(controller, 0x90);
    const uint32_t* sequences = ReadGuestPtr<uint32_t>(controller, 0x98);
    const char*     name      = ReadGuestPtr<char>(sequence, 0x04);

    for (int32_t i = 0; i < count; ++i) {
        if (GuestPtr<void>(sequences[i]) == sequence) {
            nop_8240E6D0("controller %d: sequence %s entered", controllerIndex, name);
            return;
        }
    }
    nop_8240E6D0("controller %d: got callback for unknown sequence %s", controllerIndex, name);
}

/**
 * pongPlayer_8E88_g @ 0x821C8E88 | size: 0x78
 *
 * Picks between two floats of the match slots: +0x10C when the byte at +0x14E,
 * the word at +0x154 or the replay word at 0x825CB3C4 is set, else +0x108.
 */
extern "C" float pongPlayer_8E88_g(void* self) {
    const pongMatchSlots* slots = static_cast<const pongMatchSlots*>(self);
    const bool useSecond = slots->m_unk14E || slots->m_unk154
                        || FieldAt<uint32_t>(g_replayStateData, 4);
    return useSecond ? slots->m_unk10C : slots->m_unk108;
}

/**
 * pongPlayer_4510_wrh @ 0x82384510 | size: 0x78
 *
 * Resets a transition (see TransitionBlend) and calls virtual function 1 of
 * each object in its list.
 */
extern "C" void pongPlayer_4510_wrh(void* self) {
    TransitionBlend* blend = static_cast<TransitionBlend*>(self);
    blend->m_duration = g_kFloatConst_D110;
    blend->m_value    = g_kFloatConst_D110;
    blend->m_reached  = 0;
    blend->m_section  = 0;

    // The count is read again after every call.
    for (int32_t i = 0; i < blend->m_objectCount; ++i)
        CallVirtual(GuestPtr<void>(GuestPtr<uint32_t>(blend->m_pObjects)[i]), 1);

    blend->m_unk3E = 0;
}

/**
 * pongPlayer_4438_fw @ 0x82384438 | size: 0xD8
 *
 * Moves a transition towards 1 (section set) or 0 (section clear) over its
 * duration, or at once when the duration is not positive.
 */
void pongPlayer_4438_fw(void* transition) {
    TransitionBlend* blend = static_cast<TransitionBlend*>(transition);
    if (blend->m_disabled)
        return;

    if (blend->m_section == blend->m_reached
        && !(blend->m_value > g_kFloatConst_D110 && blend->m_value < g_kFloatConst_D108))
        return;

    const float goal = blend->m_section ? g_kFloatConst_D108 : g_kFloatConst_D110;
    if (blend->m_duration > g_kFloatConst_D110) {
        if (pongPlayer_99B0_g(&blend->m_value, goal,
                              g_kFloatConst_D108 / blend->m_duration, g_cm_frameTime))
            blend->m_reached = blend->m_section;
    } else {
        blend->m_reached = blend->m_section;
        blend->m_value   = goal;
    }
}

/**
 * pongPlayer_7F98_g @ 0x821A7F98 | size: 0x84
 *
 * Percentage of a timer. With the byte at +0x1C set it is the part of the
 * first timer (+0x04 of +0x08) that is left; if that timer is invalid the
 * result is 0. Otherwise it is the part of the second (+0x0C of +0x10) that
 * has passed. Values that are not positive give 0.
 */
extern "C" float pongPlayer_7F98_g(void* self) {
    if (FieldAt<uint8_t>(self, 0x1C)) {
        const float current = FieldAt<float>(self, 0x04);
        const float total   = FieldAt<float>(self, 0x08);
        if (!(current > 0.0f) || !(total > 0.0f))
            return 0.0f;
        return (total - current) / total * 100.0f;  // @ 0x8202D118
    }

    const float current = FieldAt<float>(self, 0x0C);
    const float total   = FieldAt<float>(self, 0x10);
    if (!(current > 0.0f) || !(total > 0.0f))
        return 0.0f;
    return (1.0f - (total - current) / total) * 100.0f;
}

/**
 * pongPlayer_6360_g @ 0x821D6360 | size: 0x84
 *
 * Sets the vector at +0x40 to {bounds[3] - bounds[2], bounds[0] - bounds[1], 0}
 * and updates the data at +0x50 that is derived from it.
 */
extern "C" void pongPlayer_6360_g(void* self, void* bounds) {
    const float* rect = static_cast<const float*>(bounds);
    float* vector = &FieldAt<float>(self, 0x40);

    vector[0] = rect[3] - rect[2];
    vector[2] = g_kFloatConst_D110;
    vector[1] = rect[0] - rect[1];
    pongPlayer_4EA0_g(vector, g_kFloatConst_D110, g_kFloatConst_D108);
    pongPlayer_5010_g(vector, vector + 4, self, 1);
}

/**
 * pongPlayer_63E8_g @ 0x821D63E8 | size: 0x88
 *
 * Like pongPlayer_6360_g, but adds to the vector.
 */
extern "C" void pongPlayer_63E8_g(void* self, void* bounds) {
    const float* rect = static_cast<const float*>(bounds);
    float* vector = &FieldAt<float>(self, 0x40);

    vector[1] += rect[0] - rect[1];
    vector[0] += rect[3] - rect[2];
    // TODO 0x821D63E8: 0x821D4EA0 also reads a second float, which the original
    // leaves unset here. The value 1 is what pongPlayer_6360_g passes.
    pongPlayer_4EA0_g(vector, g_kFloatConst_D110, g_kFloatConst_D108);
    pongPlayer_5010_g(vector, vector + 4, self, 1);
}

/**
 * pongPlayer_6050_p46 @ 0x821D6050 | size: 0xB0
 *
 * True for the shot types 2, 3, 5, 7, 8 and the same types plus 8.
 */
bool pongPlayer_6050_p46(int32_t shotType) {
    switch (shotType) {
    case 2: case 3: case 5: case 7: case 8:
    case 10: case 11: case 13: case 15: case 16:
        return true;
    default:
        return false;
    }
}

/**
 * pongPlayer_0F10_g @ 0x821A0F10 | size: 0xB8
 *
 * Writes -1 or 1 according to the X position of the other player: -1 when it
 * is at or above zero. Leaves the output alone inside the dead zone.
 */
void pongPlayer_0F10_g(void* tracker, float* outSign, float deadZone) {
    const pongPlayer* player = ReadGuestPtr<pongPlayer>(tracker, 0x30);
    const int other = player->m_inputSlotIdx == 0 ? 1 : 0;
    const float x = FieldAt<float>(MatchSlots()->m_pTransform[other], 0x30);

    if (!(__builtin_fabsf(x) >= deadZone))
        return;
    *outSign = x >= g_kFloatConst_D110 ? g_kFloatConst_5C5938 : g_kFloatConst_D108;
}

/**
 * pongPlayer_76E8_g @ 0x821A76E8 | size: 0xBC
 *
 * Clears a ring of 20 samples: both indices to -1, count and sums to 0, the
 * first sample array to 0 and the second to the value stored at +0xC0.
 */
void pongPlayer_76E8_g(void* history) {
    const float fill = FieldAt<float>(history, 0xC0);

    FieldAt<int16_t>(history, 0x04) = -1;
    FieldAt<int16_t>(history, 0x06) = -1;
    FieldAt<int16_t>(history, 0x08) = 0;
    FieldAt<float>(history, 0x0C) = g_kFloatConst_D110;
    FieldAt<float>(history, 0x10) = g_kFloatConst_D110;
    FieldAt<float>(history, 0x14) = g_kFloatConst_D110;

    float* first  = &FieldAt<float>(history, 0x18);
    float* second = &FieldAt<float>(history, 0x6C);
    for (int i = 0; i < 20; ++i) {
        first[i]  = g_kFloatConst_D110;
        second[i] = fill;
    }
}

/**
 * pongPlayer_7A48_g @ 0x821A7A48 | size: 0x58
 *
 * Number of samples in the ring that pongPlayer_76E8_g clears, from its last
 * (+0x04) and first (+0x06) index.
 */
int pongPlayer_7A48_g(const void* history) {
    const int32_t last  = FieldAt<int16_t>(history, 0x04);
    const int32_t first = FieldAt<int16_t>(history, 0x06);
    if (last == -1 && first == -1)
        return 0;
    return last - first + (last >= first ? 1 : 21);
}

/**
 * pongPlayer_7038 @ 0x821A7038 | size: 0x54
 *
 * Clears the history at +0x151C of its object and resets the largest and
 * smallest value seen (+0x15E0, +0x15E4) and the float at +0x15E8.
 */
void pongPlayer_7038(void* object) {
    pongPlayer_76E8_g(static_cast<uint8_t*>(object) + 0x151C);
    FieldAt<float>(object, 0x15E0) = -3.40282347e+38f;  // @ 0x82079AD4
    FieldAt<float>(object, 0x15E4) = 3.40282347e+38f;   // @ 0x82079AD8
    FieldAt<float>(object, 0x15E8) = g_kFloatConst_5C5938;
}

/**
 * pongPlayer_AE10_g @ 0x8218AE10 | size: 0xBC
 *
 * Destroys one level of detail of a player. The table has two cells of 24 bytes
 * per row; the row is the id stored at +0x84 for the slot.
 */
void pongPlayer_AE10_g(void* slotsBase, int32_t slotId, int32_t column) {
    uint8_t* base = static_cast<uint8_t*>(slotsBase);
    const uint32_t id   = FieldAt<uint32_t>(base, (slotId + 33) * 4);
    uint8_t*       cell = base + (id * 2 + column) * 24;
    pongPlayer*    player = ReadGuestPtr<pongPlayer>(cell, 0x28);

    nop_8240E6D0("unloading player[%d] lod[%d]", slotId, column);
    if (player->m_bActivated)
        pongPlayer_Deactivate(player);
    CallVirtual(player, 0, 0);
    nop_8240E6D0("unload complete");

    uint32_t& current = FieldAt<uint32_t>(base, (id + 29) * 4);
    if (current == FieldAt<uint32_t>(cell, 0x28))
        current = 0;

    FieldAt<uint8_t>(cell, 0x20)  = 0;
    FieldAt<uint8_t>(cell, 0x21)  = 0;
    FieldAt<int32_t>(cell, 0x18)  = -1;
    FieldAt<int32_t>(cell, 0x1C)  = -1;
    FieldAt<uint32_t>(cell, 0x28) = 0;
}

/**
 * pongPlayer_D6C8_fw @ 0x8239D6C8 | size: 0xDC
 *
 * Clears two 80-byte blocks, three vectors and a byte. If the byte at +0x160
 * is set it also puts the player at +0x04 in play mode 3 and clears bit 5 of
 * the flags of the opponent's bound.
 */
void pongPlayer_D6C8_fw(void* object) {
    uint32_t* firstBlock  = &FieldAt<uint32_t>(object, 0x70);
    uint32_t* secondBlock = &FieldAt<uint32_t>(object, 0xC4);
    for (int i = 0; i < 20; ++i) {
        firstBlock[i]  = 0;
        secondBlock[i] = 0;
    }
    vec3* vectors = &FieldAt<vec3>(object, 0x120);
    for (int i = 0; i < 3; ++i)
        vectors[i] = {};
    FieldAt<uint8_t>(object, 0x150) = 0;

    if (FieldAt<uint8_t>(object, 0x160)) {
        pongPlayer* player = ReadGuestPtr<pongPlayer>(object, 0x04);
        pongPlayer_5C00_g(player, 3);
        FieldAt<uint8_t>(player->m_pOpponent->m_pPhysicsBound, 0x40) &= 0xDF;
        FieldAt<uint8_t>(object, 0x160) = 0;
    }
}

/**
 * pongPlayer_0C58_g @ 0x821A0C58 | size: 0x50
 *
 * Whether 0x821D5998 returns 1 for the current input slot's shot entry.
 */
uint8_t pongPlayer_0C58_g() {
    return fxBallSplash2D_5998_g(ShotEntry(g_currentInputSlot)) == 1;
}

/**
 * pongPlayer_6080_p33 @ 0x821A6080 | size: 0x8C
 *
 * Resets ten entries of 80 bytes, starting at +0x04, and the two words that
 * follow them.
 */
void pongPlayer_6080_p33(void* object) {
    struct Entry {
        uint32_t m_unk00;      // +0x00
        uint8_t  _pad04[68];   // +0x04
        uint8_t  m_unk48;      // +0x48
        uint8_t  m_unk49;      // +0x49
        uint8_t  _pad4A[6];    // +0x4A
    };
    static_assert(sizeof(Entry) == 80, "entry stride");

    Entry* entries = &FieldAt<Entry>(object, 0x04);
    for (int i = 0; i < 10; ++i) {
        entries[i].m_unk00 = 0;
        entries[i].m_unk48 = 0;
        entries[i].m_unk49 = 1;
    }
    FieldAt<uint32_t>(object, 0x320) = 0;
    FieldAt<uint32_t>(object, 0x324) = 0;
}

/**
 * pongPlayer_F0B8_p46 @ 0x820CF0B8 | size: 0x38
 *
 * qsort-style comparison of two objects by name; the string pointer is the
 * first word of the object. Same result as strcmp on unsigned bytes.
 */
int pongPlayer_F0B8_p46(const void* a, const void* b) {
    const uint8_t* nameA = ReadGuestPtr<uint8_t>(ReadGuestPtr<void>(a, 0), 0);
    const uint8_t* nameB = ReadGuestPtr<uint8_t>(ReadGuestPtr<void>(b, 0), 0);
    for (;; ++nameA, ++nameB) {
        const int difference = *nameA - *nameB;
        if (*nameA == 0 || difference != 0)
            return difference;
    }
}

/**
 * pongPlayer_B1E0_g @ 0x821EB1E0 | size: 0x90
 *
 * Element of a table (pointers at +0x18, count at +0x1C) for a float index.
 * The index is truncated after a limit of 15. Without room for it, or when it
 * is negative or NaN, the first element is returned.
 */
void* pongPlayer_B1E0_g(const void* table, float index) {
    const uint32_t* elements = ReadGuestPtr<uint32_t>(table, 0x18);
    const float     count    = static_cast<float>(FieldAt<uint16_t>(table, 0x1C));

    int32_t element = 0;
    if (index + g_kFloatConst_D108 <= count && index >= g_kFloatConst_D110)
        element = static_cast<int32_t>(ClampToRange(index, 0.0f, 15.0f));  // @ 0x82079C90
    return GuestPtr<void>(elements[element]);
}

/**
 * pongPlayer_9420_wrh @ 0x820D9420 | size: 0xD4
 *
 * Fills a snapshot of the ball: the match clock, its position and its velocity
 * (slot 4), with no angular velocity. The rotation is left alone.
 */
bool pongPlayer_9420_wrh(void* /*unused*/, void* outSnapshot) {
    vec3 velocity = {};
    CallVirtual(BallObject(), 4, &velocity);

    pongLerpEntry* snapshot = static_cast<pongLerpEntry*>(outSnapshot);
    snapshot->m_time            = FieldAt<float>(g_pongMatchTiming, 0x30);
    snapshot->m_position        = static_cast<const pongBallInstance*>(BallObject())->m_position;
    snapshot->m_velocity        = velocity;
    snapshot->m_angularVelocity = {};
    snapshot->m_unk08 = 0;
    snapshot->m_unk09 = 0;
    snapshot->m_unk0A = 0;
    return true;
}

/**
 * pongPlayer_6D90_p46 @ 0x821D6D90 | size: 0x88
 *
 * Copies the bits of one bit set to another (words at +0x00, bit count of the
 * destination at +0x06) and the float at +0x08.
 */
void pongPlayer_6D90_p46(void* destination, const void* source) {
    const int bitCount = FieldAt<uint16_t>(destination, 0x06);
    uint32_t*       to   = ReadGuestPtr<uint32_t>(destination, 0x00);
    const uint32_t* from = ReadGuestPtr<uint32_t>(source, 0x00);

    for (int bit = 0; bit < bitCount; ++bit) {
        const uint32_t mask = 1u << (bit & 31);
        const int      word = bit >> 5;
        to[word] = (to[word] & ~mask) | (from[word] & mask);
    }
    FieldAt<float>(destination, 0x08) = FieldAt<float>(source, 0x08);
}
