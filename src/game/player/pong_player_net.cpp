/**
 * pong_player_net.cpp — Synced values and network dirty flags
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A synced value keeps a callback that runs before the value changes; the
 * network code uses it to mark the field for replication.
 */

#include "pong_player_internal.hpp"

using namespace pongGuest;

extern const float g_columnSpeeds[];  // @ 0x825C76DC  {5, 10, 15}

extern void PostGameMessagef(int messageId, int flags, const char* format, ...);  // @ 0x8225E480 (was pg_E480)

namespace {

constexpr float kValueLimit = 1000.0f;  // @ 0x82079D00
constexpr int   kCommitStep = 30;

template <typename Value, typename Synced>
void SetSynced(Synced* target, Value value) {
    if (target->m_value == value)
        return;
    if (target->m_pOnChange)
        reinterpret_cast<void (*)(void*)>(target->m_pOnChange)(target->m_pCallbackArg);
    target->m_value = value;
}

// |delta| limited to 1000. A NaN becomes -1000, as in the original.
float LimitedMagnitude(float delta) {
    return ClampToRange(__builtin_fabsf(delta), -kValueLimit, kValueLimit);
}

// fctiwz: truncates, saturates, and turns NaN into the lowest integer.
int32_t TruncateToInt(float value) {
    if (!(value > -2147483648.0f))
        return INT32_MIN;
    if (value >= 2147483648.0f)
        return INT32_MAX;
    return static_cast<int32_t>(value);
}

}  // namespace

/** pongSync_SetByte @ 0x82199108 | size: 0x7C */
void pongSync_SetByte(pongSyncByte* target, const uint8_t* value) {
    SetSynced(target, *value);
}

/** pongSync_SetFloat @ 0x8219CF10 | size: 0x7C. A NaN always counts as a change. */
void pongSync_SetFloat(pongSyncFloat* target, const float* value) {
    SetSynced(target, *value);
}

/** pongSync_SetWord @ 0x82199EA8 | size: 0x7C */
void pongSync_SetWord(pongSyncWord* target, const uint32_t* value) {
    SetSynced(target, *value);
}

/**
 * pongSyncRecord::ResetValues @ 0x82199310 | size: 0x7C
 *
 * Zeroes both values and the limit, unlocks the record and sets its word. The
 * float is not read; Reset passes 0.
 */
void pongSyncRecord::ResetValues(float /*unused*/, uint32_t word) {
    const float zero = g_kFloatZero;
    pongSync_SetFloat(&m_valueA, &zero);
    pongSync_SetFloat(&m_valueB, &zero);
    m_limitA  = g_kFloatZero;
    m_bLocked = 0;
    pongSync_SetWord(&m_word, &word);
}

/**
 * pongSyncRecord::Reset @ 0x821992A0 | size: 0x70
 *
 * Resets the record and the tracked columns of both match slots.
 */
void pongSyncRecord::Reset() {
    ResetValues(g_kFloatZero, 0);
    pongMatchSlots_ResetTrackedColumns(MatchSlots(), 0);
    pongMatchSlots_ResetTrackedColumns(MatchSlots(), 1);
    m_unk48 = 0;
    m_unk45 = 0;
    m_unk4C = 0;
    m_unk4D = 0;
}

/**
 * pongSyncRecord::LowerValueA @ 0x82199C08 | size: 0x88
 *
 * Lowers value A by |delta|, kept within [0, 1000]. A locked record is left
 * unchanged.
 */
void pongSyncRecord::LowerValueA(float delta) {
    if (m_bLocked)
        return;
    const float lowered = ClampToRange(m_valueA.m_value - LimitedMagnitude(delta),
                                       0.0f, kValueLimit);
    pongSync_SetFloat(&m_valueA, &lowered);
}

/**
 * pongSyncRecord::RaiseValueB @ 0x82199AE0 | size: 0x124
 *
 * Raises value B by |delta|, kept within [0, 1000]. While value B is already
 * full it also adds delta to the running total at +0x40, and posts message
 * 0x1021 for `playerBit` when that total starts from zero. The lock only stops
 * the change of value B.
 */
void pongSyncRecord::RaiseValueB(float delta, uint32_t playerBit) {
    if (static_cast<float>(TruncateToInt(m_valueB.m_value)) >= kValueLimit) {
        if (m_accumulated == g_kFloatZero)
            PostGameMessagef(0x1021, SlotMask(playerBit) | 0x40, "i", m_word.m_value);
        m_accumulated += delta;
    }

    if (m_bLocked)
        return;
    const float raised = ClampToRange(m_valueB.m_value + LimitedMagnitude(delta),
                                      0.0f, kValueLimit);
    pongSync_SetFloat(&m_valueB, &raised);
}

/**
 * pongSyncRecord::StepCommit @ 0x82199C90 | size: 0x1B4
 *
 * Advances the pending commit by one step of 30, in whole numbers:
 *   +0x28 set  value A rises to the limit at +0x20
 *   +0x29 set  value B falls to value A
 *   +0x38 set  clears +0x38 and +0x3C
 * All commit flags are cleared once a step reaches its goal. The exception is
 * value B reaching A with +0x3C above zero: that goes on to the +0x38 step.
 */
void pongSyncRecord::StepCommit() {
    m_bCommitting = 1;

    bool finished = true;
    if (m_bCommitA) {
        const int32_t stepped = static_cast<int32_t>(
            static_cast<uint32_t>(TruncateToInt(m_valueA.m_value)) + kCommitStep);
        const int32_t limit = TruncateToInt(m_limitA);
        finished = stepped >= limit;
        const float value = static_cast<float>(finished ? limit : stepped);
        pongSync_SetFloat(&m_valueA, &value);
    } else if (m_bCommitB) {
        const int32_t goal = TruncateToInt(m_valueA.m_value);
        m_accumulated = g_kFloatZero;
        const int32_t stepped = static_cast<int32_t>(
            static_cast<uint32_t>(TruncateToInt(m_valueB.m_value)) - kCommitStep);
        finished = stepped <= goal;
        const float value = static_cast<float>(finished ? goal : stepped);
        pongSync_SetFloat(&m_valueB, &value);
        if (finished && m_unk3C > g_kFloatZero) {
            m_unk38    = 1;
            m_bCommitB = 0;
            finished   = false;
        }
    } else if (m_unk38) {
        m_unk3C  = g_kFloatZero;
        m_unk38  = 0;
        finished = false;
    }

    if (finished) {
        m_bCommitA    = 0;
        m_bCommitB    = 0;
        m_bCommitting = 0;
    }
}

/**
 * pongSyncRecord::RequestCommit @ 0x82199E48 | size: 0x5C
 *
 * Asks for the value B commit step. Without `restart` a commit that is
 * already pending is left alone.
 */
void pongSyncRecord::RequestCommit(bool restart) {
    if (restart) {
        m_bCommitA    = 0;
        m_bCommitting = 0;
        m_bCommitB    = 1;
    } else if (!m_bCommitA && !m_bCommitB) {
        m_bCommitB = 1;
    }
}

/**
 * pongMatchSlots_SetTrackedColumn @ 0x821C9870 | size: 0xA4
 *
 * Marks one of the three tracked columns of a slot and stores the speed that
 * belongs to it. Posts message 0x1022 when the column was not marked yet.
 */
void pongMatchSlots_SetTrackedColumn(pongMatchSlots* slots, int slot, int column) {
    slots->m_trackedSpeed[slot] = g_columnSpeeds[column];

    pongSyncByte* tracked = slots->TrackedColumns(slot) + column;
    if (!tracked->m_value) {
        PostGameMessage(0x1022, SlotMask(static_cast<uint32_t>(slot)) | 0x40, 1, &column);
        slots->m_bColumnNotified[slot] = 1;
    }
    const uint8_t marked = 1;
    pongSync_SetByte(tracked, &marked);
}

/**
 * pongMatchSlots_ResetTrackedColumns @ 0x821C9918 | size: 0xF8
 *
 * Clears the tracked columns of a slot and its two floats. Posts message
 * 0x1023 with the first marked column when there was one.
 */
void pongMatchSlots_ResetTrackedColumns(pongMatchSlots* slots, int slot) {
    pongSyncByte* tracked = slots->TrackedColumns(slot);
    for (int column = 0; column < 3; ++column) {
        if (tracked[column].m_value) {
            PostGameMessage(0x1023, SlotMask(static_cast<uint32_t>(slot)) | 0x40, 1, &column);
            break;
        }
    }

    slots->m_trackedSpeed[slot] = g_kFloatZero;
    const uint8_t cleared = 0;
    for (int column = 0; column < 3; ++column)
        pongSync_SetByte(&tracked[column], &cleared);
    slots->m_unk0FC[slot] = g_kFloatZero;
}

// ── Network dirty flags ─────────────────────────────────────────────────
// Each sets one bit of m_netDirtyFlags while dirty tracking is enabled.

void pongPlayer::MarkNetDirtyPosition() {  // @ 0x82198AC0
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x1;
}
void pongPlayer::MarkNetDirtyRotation() {  // @ 0x82198AE0
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x2;
}
void pongPlayer::MarkNetDirtyVelocity() {  // @ 0x82198B00
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x4;
}
void pongPlayer::MarkNetDirtyAnimation() {  // @ 0x82198B20
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x8;
}
void pongPlayer::MarkNetDirtyShotState() {  // @ 0x82198B40
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x10;
}
void pongPlayer::MarkNetDirtyStamina() {  // @ 0x82198B60
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x20;
}
void pongPlayer::MarkNetDirtyScore() {  // @ 0x82198B80
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x40;
}

// Thunks to the functions above.
void pongPlayer::VtMarkNetDirtyPosition() { MarkNetDirtyPosition(); }  // @ 0x82199188
void pongPlayer::VtMarkNetDirtyRotation() { MarkNetDirtyRotation(); }  // @ 0x82199198
void pongPlayer::VtMarkNetDirtyVelocity() { MarkNetDirtyVelocity(); }  // @ 0x821991A8
void pongPlayer::VtMarkNetDirtyAnimation() { MarkNetDirtyAnimation(); }  // @ 0x821991B8
void pongPlayer::VtMarkNetDirtyShotState() { MarkNetDirtyShotState(); }  // @ 0x821991C8
void pongPlayer::VtMarkNetDirtyStamina() { MarkNetDirtyStamina(); }  // @ 0x821991D8
void pongPlayer::VtMarkNetDirtyScore() { MarkNetDirtyScore(); }  // @ 0x821991E8
