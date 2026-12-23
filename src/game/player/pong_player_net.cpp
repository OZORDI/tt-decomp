/**
 * pong_player_net.cpp — The meter of a player, synced values and network dirty flags
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A synced value keeps a callback that runs before the value changes; the
 * network code uses it to mark the field for replication.
 */

#include "pong_player_internal.hpp"

#include "game/creature/pong_mover.hpp"
#include "game/network/pong_net_message_data.hpp"

#include <cmath>

using namespace pongGuest;

extern int32_t g_gameLogicType;        // @ 0x825C9A2C
extern void* g_pPongNet;               // @ 0x8271A328
extern void* g_pOptionsData;           // @ 0x8271A364
extern float g_gameTime;               // @ 0x825CAECC  seconds
extern "C" float g_audRealFrameTime;   // @ 0x825CAF0C  1/60
extern const float g_columnSpeeds[];  // @ 0x825C76DC  {5, 10, 15}

extern void PostGameMessagef(int messageId, int flags, const char* format, ...);  // @ 0x8225E480 (was pg_E480)

namespace {

constexpr float kValueLimit = 1000.0f;  // @ 0x82079D00
constexpr float kMeterScale = 0.001f;   // @ 0x8202D168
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

// ── plrSwingLogic ────────────────────────────────────────────────────────

/** plrSwingLogic::Construct @ 0x821991F8 | size: 0xA4. +0x2A is not set, as in the original. */
plrSwingLogic* plrSwingLogic::Construct() {
    m_vtable         = 0x8203A48C;
    m_isItzActivated = 0;
    m_unk05          = 0;
    m_isSoftShot     = 0;
    m_unk07          = 0;
    m_valueA         = {g_kFloatZero, nullptr, nullptr};
    m_valueB         = {g_kFloatZero, nullptr, nullptr};
    m_limitA         = g_kFloatZero;
    m_bLocked        = 0;
    m_bCommitA       = 0;
    m_bCommitB       = 0;
    m_word           = {0, nullptr, nullptr};
    m_unk38          = 0;
    m_unk3C          = g_kFloatZero;
    m_accumulated    = g_kFloatZero;
    m_unk44          = 0;
    m_unk45          = 0;
    m_unk48          = 0;
    m_wasFullSent    = 0;
    m_hasTrackedColumn = 0;
    return this;
}

/**
 * plrSwingLogic::Update @ 0x82199390 | size: 0x510 (was pongPlayer_9390_g)
 *
 * One frame of the meter. When it is full the player can turn it into the
 * tracked column that m_word selects; while that column lasts the meter runs
 * down over g_columnSpeeds seconds, and an empty meter ends the column. For a
 * player of another machine only the message about the full meter is sent.
 *
 * isRunning and unk1960 are not read.
 */
void plrSwingLogic::Update(bool /*isRunning*/, float /*unk1960*/, int32_t slot, bool isDraining) {
    if (!FieldAt<uint8_t>(g_pShell, 0x242))
        return;

    const auto isFull = [this] { return m_valueA.m_value * kMeterScale == 1.0f && m_valueB.m_value * kMeterScale == 1.0f; };
    const auto isEmpty = [this] { return m_valueA.m_value * kMeterScale <= 0.0f && m_valueB.m_value * kMeterScale <= 0.0f; };
    const auto sendFull = [this, slot] {
        if (m_wasFullSent)
            return;
        PostGameMessagef(0x1020, SlotMask(static_cast<uint32_t>(slot)) | 0x40, "i", m_word.m_value);
        m_wasFullSent = 1;
    };

    if (MatchSlots()->m_controlMode[slot] == 2) {
        if (isFull())
            sendFull();
        else if (isEmpty())
            m_wasFullSent = 0;
        return;
    }

    m_hasTrackedColumn = HasTrackedColumn(slot) ? 1 : 0;
    if (m_bCommitting)
        StepCommit();

    const uint32_t column = m_word.m_value;
    if (isFull()) {
        if (!m_bCommitting) {
            const int32_t record = PlayerRecordIndex(slot);
            const bool isAutomatic = record >= 0 && FieldAt<uint8_t>(g_pOptionsData, 0x51 + 12 * record) != 0;
            if ((m_unk45 || isAutomatic) && column < 3 && !MatchSlots()->TrackedColumns(slot)[column].m_value)
                pongMatchSlots_SetTrackedColumn(MatchSlots(), slot, static_cast<int>(column));
            sendFull();
        }
    } else if (isEmpty()) {
        // The next column is one further, up to the last.
        if (column < 3 && MatchSlots()->TrackedColumns(slot)[column].m_value) {
            pongMatchSlots_ResetTrackedColumns(MatchSlots(), slot);
            ResetValues(g_kFloatZero, column == 0 ? 1 : 2);
        }
        MatchSlots()->m_bColumnNotified[slot] = 0;
        m_wasFullSent = 0;
    } else {
        m_wasFullSent = 0;
    }

    if (m_accumulated > 0.0f) {
        if (m_unk44)
            m_unk44 = 0;
        else
            m_accumulated = 0.0f;
    }

    if (isDraining && !ShotEntry(g_currentInputSlot)->m_unk160
        && MatchSlots()->TrackedColumns(slot)[m_word.m_value].m_value) {
        pongMatchSlots* const slots = MatchSlots();
        const float duration = g_columnSpeeds[m_word.m_value];
        const float left = m_valueA.m_value * kMeterScale * duration;
        if (slots->m_unk0FC[slot] <= 0.0f)
            slots->m_unk0FC[slot] = g_gameTime;
        // Four times slower while both players have the third column.
        const float time = slots->TrackedColumns(0)[2].m_value && slots->TrackedColumns(1)[2].m_value
                         ? __builtin_fmaf(-g_audRealFrameTime, 0.25f, left)  // @ 0x825C8080
                         : left - g_audRealFrameTime;
        const float share = ClampToRange(time / duration, 0.0f, 1.0f);
        float value = 0.0f;
        if (time > 0.0f) {
            value = share * kValueLimit;
            slots->m_trackedSpeed[slot] = time;
        }
        pongSync_SetFloat(&m_valueA, &value);
        pongSync_SetFloat(&m_valueB, &value);
    }
    m_unk45 = 0;
}

/**
 * plrSwingLogic::CheckItzButtons @ 0x821998A0 | size: 0x1D0 (was pongPlayer_98A0_wrh)
 *
 * Notes whether any of the eight sequences for the zone was entered on a controller in this frame.
 */
plrSwingLogic* plrSwingLogic::CheckItzButtons(const ControllerRecord* record) {
    const ControllerSequences* const buttons = record->m_pSequences;
    bool isAny = false;
    for (int i = 0; buttons && i < 8 && !isAny; ++i)
        isAny = (buttons->m_entries[i].m_flags & ControllerSequences::Entry::ENTERED) != 0;
    m_isItzActivated = isAny ? 1 : 0;
    return this;
}

/**
 * plrSwingLogic::TakeSwingType @ 0x82199A70 | size: 0x70 (was pg_9A70)
 *
 * Swing type of a new swing: 3 for a soft shot, 9 in the zone, else 5.
 */
int32_t plrSwingLogic::TakeSwingType(int32_t slot) const {
    int32_t type = 5;
    if (m_isItzActivated) {
        PostGameMessage(0x101A, SlotMask(static_cast<uint32_t>(slot)) | 0x40, 0, nullptr);
        type = 9;
    }
    return m_isSoftShot ? 3 : type;
}

/**
 * plrSwingLogic::ResetValues @ 0x82199310 | size: 0x7C
 *
 * Zeroes both values and the limit, unlocks the record and sets its word. The
 * float is not read; Reset passes 0.
 */
void plrSwingLogic::ResetValues(float /*unused*/, uint32_t word) {
    const float zero = g_kFloatZero;
    pongSync_SetFloat(&m_valueA, &zero);
    pongSync_SetFloat(&m_valueB, &zero);
    m_limitA  = g_kFloatZero;
    m_bLocked = 0;
    pongSync_SetWord(&m_word, &word);
}

/**
 * plrSwingLogic::Reset @ 0x821992A0 | size: 0x70
 *
 * Resets the record and the tracked columns of both match slots.
 */
void plrSwingLogic::Reset() {
    ResetValues(g_kFloatZero, 0);
    pongMatchSlots_ResetTrackedColumns(MatchSlots(), 0);
    pongMatchSlots_ResetTrackedColumns(MatchSlots(), 1);
    m_unk48 = 0;
    m_unk45 = 0;
    m_wasFullSent = 0;
    m_hasTrackedColumn = 0;
}

/**
 * plrSwingLogic::LowerValueA @ 0x82199C08 | size: 0x88
 *
 * Lowers value A by |delta|, kept within [0, 1000]. A locked record is left
 * unchanged.
 */
void plrSwingLogic::LowerValueA(float delta) {
    if (m_bLocked)
        return;
    const float lowered = ClampToRange(m_valueA.m_value - LimitedMagnitude(delta),
                                       0.0f, kValueLimit);
    pongSync_SetFloat(&m_valueA, &lowered);
}

/**
 * plrSwingLogic::RaiseValueB @ 0x82199AE0 | size: 0x124
 *
 * Raises value B by |delta|, kept within [0, 1000]. While value B is already
 * full it also adds delta to the running total at +0x40, and posts message
 * 0x1021 for `playerBit` when that total starts from zero. The lock only stops
 * the change of value B.
 */
void plrSwingLogic::RaiseValueB(float delta, uint32_t playerBit) {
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
 * plrSwingLogic::StepCommit @ 0x82199C90 | size: 0x1B4
 *
 * Advances the pending commit by one step of 30, in whole numbers:
 *   +0x28 set  value A rises to the limit at +0x20
 *   +0x29 set  value B falls to value A
 *   +0x38 set  clears +0x38 and +0x3C
 * All commit flags are cleared once a step reaches its goal. The exception is
 * value B reaching A with +0x3C above zero: that goes on to the +0x38 step.
 */
void plrSwingLogic::StepCommit() {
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
 * plrSwingLogic::RequestCommit @ 0x82199E48 | size: 0x5C
 *
 * Asks for the value B commit step. Without `restart` a commit that is
 * already pending is left alone.
 */
void plrSwingLogic::RequestCommit(bool restart) {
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

// ── State that is sent ──────────────────────────────────────────────────────

/**
 * pongPlayer_WriteSyncedValues @ 0x82195010 | size: 0x2AC (was SinglesNetworkClient_5010_wrh)
 *
 * The changed values for a PlayerUpdateMessage. The tag has one bit for each
 * value that follows; 0x821952C0 reads them.
 */
void pongPlayer_WriteSyncedValues(const pongPlayer* player, netDataBlock* block) {
    const plrSwingLogic* const logic = SwingLogic(const_cast<pongPlayer*>(player));
    const uint32_t changed = player->m_netDirtyFlags;
    block->m_tag = static_cast<int16_t>(changed);
    block->m_byteCount = 0;
    if (changed & 0x01)
        block->Append(logic->m_valueA.m_value);
    if (changed & 0x02)
        block->Append(logic->m_valueB.m_value);
    if (changed & 0x04)
        block->Append(static_cast<int8_t>(player->m_unk1888));
    const pongSyncByte* const columns = MatchSlots()->TrackedColumns(player->m_inputSlotIdx);
    for (int column = 0; column < 3; ++column) {
        if (changed & (0x08u << column))
            block->Append(columns[column].m_value);
    }
    if (changed & 0x40)
        block->Append(reinterpret_cast<const pongSyncByte*>(&player->m_deferredCall)->m_value);
}

/**
 * pongPlayer_SendMovement @ 0x82194DC0 | size: 0x24C (was phBoundOTGrid_4DC0_g)
 *
 * Only for the player of this machine in a network match and outside of
 * swings: posts 0x384A again and again while the player walks, 0x384B once
 * when it stands, and 0x3813 when a synced value has changed.
 */
void pongPlayer_SendMovement(pongPlayer* player) {
    if (player->m_unk1D4 != 0 || !static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)))
        return;
    const pongPlayerState* const blender = player->m_pOpponent->m_pPlayerState;
    const bool isBusy = blender->IsRecovering() || blender->IsSwingTimerActive() || blender->IsSwingPhaseBlocked()
                     || blender->IsCreatureStateReady() || player->m_playMode == 3 || player->m_playMode == 4;
    if (g_gameLogicType != 0 || isBusy)
        return;

    const int32_t slot = player->m_inputSlotIdx;
    if (player->m_unk19F2) {
        const pongMover* const mover = static_cast<const pongMover*>(player->m_pOpponent->m_pPhysicsBound);
        const void* const instance = ReadGuestPtr<void>(mover->m_creature, 0xA4);
        const float x = mover->m_unk60[0] - FieldAt<float>(instance, 0x40);
        const float z = mover->m_unk60[2] - FieldAt<float>(instance, 0x48);
        if (z * z + x * x > 1e-06f) {
            if (player->m_unk19F8 != -1) {
                player->m_unk19F8 = -1;
                player->m_unk19FC = 0.0f;
                PostGameMessage(0x384A, LocalPlayerMessageFlags(slot), 0, nullptr);
            } else {
                // +0x150 of the settings is a rate for each second.
                const float rate = FieldAt<float>(ReadGuestPtr<void>(g_pPongNet, 0x04), 0x150);
                player->m_unk19FC = __builtin_fmaf(rate, FieldAt<float>(ReadGuestPtr<void>(g_pPongNet, 0x14), 0x54),
                                                   player->m_unk19FC);
                if (player->m_unk19FC >= 1.0f) {
                    player->m_unk19FC -= static_cast<float>(std::floor(static_cast<double>(player->m_unk19FC)));
                    PostGameMessage(0x384A, LocalPlayerMessageFlags(slot), 0, nullptr);
                }
            }
        } else if (++player->m_unk19F8 == 1) {
            PostGameMessage(0x384B, LocalPlayerMessageFlags(slot), 0, nullptr);
        }
    }
    if (player->m_netDirtyFlags) {
        PostGameMessage(0x3813, PlayerMessageFlags(slot), 0, nullptr);
        player->m_netDirtyFlags = 0;
    }
}
