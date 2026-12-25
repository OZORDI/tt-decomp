/**
 * pong_player_net.cpp — The meter of a player, synced values and network dirty flags
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A synced value keeps a callback that runs before the value changes; the
 * network code uses it to mark the field for replication.
 */

#include "pong_player_internal.hpp"

#include "game/network/pong_net_tuning.hpp"
#include "game/network/pong_net_clock.hpp"
#include "game/network/pong_net.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/match/gm_logic.hpp"

#include <cmath>

using namespace pongGuest;

extern float g_gameTime;               // @ 0x825CAECC  seconds
extern "C" float g_audRealFrameTime;   // @ 0x825CAF0C  1/60
extern const float g_onFireTimes[];   // @ 0x825C76DC  {5, 10, 15}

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

/** pongSync_SetByte @ 0x82199108 | size: 0x7C, gdGameData::NotifiedFlag::Set */
void pongSync_SetByte(gdGameData::NotifiedFlag* target, const uint8_t* value) {
    target->Set(*value != 0);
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

/** plrSwingLogic::plrSwingLogic @ 0x821991F8 | size: 0xA4. +0x2A is not set, as in the original. */
plrSwingLogic::plrSwingLogic() {
    m_isItzActivated = 0;
    m_reservedAfterItzActivated = 0;
    m_isSoftShot     = 0;
    m_reservedAfterSoftShot = 0;
    m_focusMeter     = {g_kFloatZero, nullptr, nullptr};
    m_focusMeterGhost = {g_kFloatZero, nullptr, nullptr};
    m_focusMeterTarget = g_kFloatZero;
    m_bLocked        = 0;
    m_isMeterRising  = 0;
    m_isGhostFalling = 0;
    m_focusLevel     = {0, nullptr, nullptr};
    m_isClearingMissingFocus = 0;
    m_missingFocus          = g_kFloatZero;
    m_ghostOverflow  = g_kFloatZero;
    m_keepsAccumulated = 0;
    m_isOnFireWanted = 0;
    m_reservedAfterOnFireWanted = 0;
    m_wasFullSent    = 0;
    m_isOnFire = 0;
}

/**
 * plrSwingLogic::Update @ 0x82199390 | size: 0x510 (was pongPlayer_9390_g)
 *
 * One frame of the meter. When it is full the player can go on fire at the
 * level of m_focusLevel; while that lasts the meter runs down over
 * g_onFireTimes seconds, and an empty meter ends it. For a
 * player of another machine only the message about the full meter is sent.
 *
 * isRunning and targetIntensity are not read.
 */
void plrSwingLogic::Update(bool /*isRunning*/, float /*targetIntensity*/, int32_t slot, bool isDraining) {
    if (!GameShell()->m_bClearStencil)
        return;

    const auto isFull = [this] { return m_focusMeter.m_value * kMeterScale == 1.0f && m_focusMeterGhost.m_value * kMeterScale == 1.0f; };
    const auto isEmpty = [this] { return m_focusMeter.m_value * kMeterScale <= 0.0f && m_focusMeterGhost.m_value * kMeterScale <= 0.0f; };
    const auto sendFull = [this, slot] {
        if (m_wasFullSent)
            return;
        PostGameMessagef(msgPlyr::kFocusMeterCharged, SlotMask(static_cast<uint32_t>(slot)) | 0x40, "i", m_focusLevel.m_value);
        m_wasFullSent = 1;
    };

    if (MatchSlots()->m_controlModes[slot] == gdGameData::CONTROL_REMOTE) {
        if (isFull())
            sendFull();
        else if (isEmpty())
            m_wasFullSent = 0;
        return;
    }

    m_isOnFire = IsOnFire(slot) ? 1 : 0;
    if (m_isSettling)
        StepSettling();

    const uint32_t column = m_focusLevel.m_value;
    if (isFull()) {
        if (!m_isSettling) {
            const int32_t record = PlayerRecordIndex(slot);
            const bool isAutomatic = record >= 0 && g_pOptionsData->m_profiles[record].m_bAutoFocus;
            if ((m_isOnFireWanted || isAutomatic) && column < 3 && !MatchSlots()->m_onFire[slot][column].m_isSet)
                g_pGameData->SetOnFire(slot, static_cast<int>(column));
            sendFull();
        }
    } else if (isEmpty()) {
        // The next level is one higher, up to the last.
        if (column < 3 && MatchSlots()->m_onFire[slot][column].m_isSet) {
            g_pGameData->ResetOnFire(slot);
            ResetValues(g_kFloatZero, column == 0 ? 1 : 2);
        }
        MatchSlots()->m_bGotOnFire[slot] = 0;
        m_wasFullSent = 0;
    } else {
        m_wasFullSent = 0;
    }

    if (m_ghostOverflow > 0.0f) {
        if (m_keepsAccumulated)
            m_keepsAccumulated = 0;
        else
            m_ghostOverflow = 0.0f;
    }

    if (isDraining && !ShotEntry(g_currentInputSlot)->m_isNetHit
        && MatchSlots()->m_onFire[slot][m_focusLevel.m_value].m_isSet) {
        gdGameData* const slots = MatchSlots();
        const float duration = g_onFireTimes[m_focusLevel.m_value];
        const float left = m_focusMeter.m_value * kMeterScale * duration;
        if (slots->m_onFireStartTime[slot] <= 0.0f)
            slots->m_onFireStartTime[slot] = g_gameTime;
        // Four times slower while both players are on fire at the third level.
        const float time = slots->m_onFire[0][2].m_isSet && slots->m_onFire[1][2].m_isSet
                         ? __builtin_fmaf(-g_audRealFrameTime, 0.25f, left)  // @ 0x825C8080
                         : left - g_audRealFrameTime;
        const float share = ClampToRange(time / duration, 0.0f, 1.0f);
        float value = 0.0f;
        if (time > 0.0f) {
            value = share * kValueLimit;
            slots->m_onFireTimeLeft[slot] = time;
        }
        pongSync_SetFloat(&m_focusMeter, &value);
        pongSync_SetFloat(&m_focusMeterGhost, &value);
    }
    m_isOnFireWanted = 0;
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
        PostGameMessage(msgPlyr::kDoITZ, SlotMask(static_cast<uint32_t>(slot)) | 0x40, 0, nullptr);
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
    pongSync_SetFloat(&m_focusMeter, &zero);
    pongSync_SetFloat(&m_focusMeterGhost, &zero);
    m_focusMeterTarget = g_kFloatZero;
    m_bLocked = 0;
    pongSync_SetWord(&m_focusLevel, &word);
}

/**
 * plrSwingLogic::Reset @ 0x821992A0 | size: 0x70
 *
 * Resets the record and puts out the fire of both match slots.
 */
void plrSwingLogic::Reset() {
    ResetValues(g_kFloatZero, 0);
    g_pGameData->ResetOnFire(0);
    g_pGameData->ResetOnFire(1);
    m_reservedAfterOnFireWanted = 0;
    m_isOnFireWanted = 0;
    m_wasFullSent = 0;
    m_isOnFire = 0;
}

/**
 * plrSwingLogic::LowerFocusMeter @ 0x82199C08 | size: 0x88 (was LowerValueA)
 *
 * Lowers the meter by |delta|, kept within [0, 1000]. A locked record is left
 * unchanged.
 */
void plrSwingLogic::LowerFocusMeter(float delta) {
    if (m_bLocked)
        return;
    const float lowered = ClampToRange(m_focusMeter.m_value - LimitedMagnitude(delta),
                                       0.0f, kValueLimit);
    pongSync_SetFloat(&m_focusMeter, &lowered);
}

/**
 * plrSwingLogic::RaiseFocusMeterGhost @ 0x82199AE0 | size: 0x124 (was RaiseValueB)
 *
 * Raises the ghost by |delta|, kept within [0, 1000]. While the ghost is already
 * full it also adds delta to the running total at +0x40, and posts message
 * 0x1021 for `playerBit` when that total starts from zero. The lock only stops
 * the change of the ghost.
 */
void plrSwingLogic::RaiseFocusMeterGhost(float delta, uint32_t playerBit) {
    if (static_cast<float>(TruncateToInt(m_focusMeterGhost.m_value)) >= kValueLimit) {
        if (m_ghostOverflow == g_kFloatZero)
            PostGameMessagef(msgPlyr::kFocusMeterFilled, SlotMask(playerBit) | 0x40, "i", m_focusLevel.m_value);
        m_ghostOverflow += delta;
    }

    if (m_bLocked)
        return;
    const float raised = ClampToRange(m_focusMeterGhost.m_value + LimitedMagnitude(delta),
                                      0.0f, kValueLimit);
    pongSync_SetFloat(&m_focusMeterGhost, &raised);
}

/**
 * plrSwingLogic::StepSettling @ 0x82199C90 | size: 0x1B4 (was StepCommit)
 *
 * Advances the pending commit by one step of 30, in whole numbers:
 *   +0x28 set  the meter rises to the target at +0x20
 *   +0x29 set  the ghost falls to the meter
 *   +0x38 set  clears +0x38 and +0x3C
 * All commit flags are cleared once a step reaches its goal. The exception is
 * the ghost reaching the meter with +0x3C above zero: that goes on to the +0x38 step.
 */
void plrSwingLogic::StepSettling() {
    m_isSettling = 1;

    bool finished = true;
    if (m_isMeterRising) {
        const int32_t stepped = static_cast<int32_t>(
            static_cast<uint32_t>(TruncateToInt(m_focusMeter.m_value)) + kCommitStep);
        const int32_t limit = TruncateToInt(m_focusMeterTarget);
        finished = stepped >= limit;
        const float value = static_cast<float>(finished ? limit : stepped);
        pongSync_SetFloat(&m_focusMeter, &value);
    } else if (m_isGhostFalling) {
        const int32_t goal = TruncateToInt(m_focusMeter.m_value);
        m_ghostOverflow = g_kFloatZero;
        const int32_t stepped = static_cast<int32_t>(
            static_cast<uint32_t>(TruncateToInt(m_focusMeterGhost.m_value)) - kCommitStep);
        finished = stepped <= goal;
        const float value = static_cast<float>(finished ? goal : stepped);
        pongSync_SetFloat(&m_focusMeterGhost, &value);
        if (finished && m_missingFocus > g_kFloatZero) {
            m_isClearingMissingFocus = 1;
            m_isGhostFalling = 0;
            finished   = false;
        }
    } else if (m_isClearingMissingFocus) {
        m_missingFocus  = g_kFloatZero;
        m_isClearingMissingFocus = 0;
        finished = false;
    }

    if (finished) {
        m_isMeterRising = 0;
        m_isGhostFalling = 0;
        m_isSettling = 0;
    }
}

/**
 * plrSwingLogic::SettleGhost @ 0x82199E48 | size: 0x5C (was RequestCommit)
 *
 * Asks for the step in which the ghost falls to the meter. Without `restart` one that is
 * already pending is left alone.
 */
void plrSwingLogic::SettleGhost(bool restart) {
    if (restart) {
        m_isMeterRising = 0;
        m_isSettling = 0;
        m_isGhostFalling = 1;
    } else if (!m_isMeterRising && !m_isGhostFalling) {
        m_isGhostFalling = 1;
    }
}

// ── Network dirty flags ─────────────────────────────────────────────────
// Each sets one bit of m_netDirtyFlags while dirty tracking is enabled.

void pongPlayer::MarkFocusMeterChanged() {  // @ 0x82198AC0 (was MarkNetDirtyPosition)
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x1;
}
void pongPlayer::MarkFocusMeterGhostChanged() {  // @ 0x82198AE0 (was MarkNetDirtyRotation)
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x2;
}
void pongPlayer::MarkFocusLevelChanged() {  // @ 0x82198B00 (was MarkNetDirtyVelocity)
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x4;
}
void pongPlayer::MarkOnFire0Changed() {     // @ 0x82198B20 (was MarkNetDirtyAnimation)
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x8;
}
void pongPlayer::MarkOnFire1Changed() {     // @ 0x82198B40 (was MarkNetDirtyShotState)
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x10;
}
void pongPlayer::MarkOnFire2Changed() {   // @ 0x82198B60 (was MarkNetDirtyStamina)
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x20;
}
void pongPlayer::MarkServeStartedChanged() {  // @ 0x82198B80 (was MarkNetDirtyScore)
    if (m_bNetDirtyEnabled)
        m_netDirtyFlags |= 0x40;
}

// Thunks to the functions above.
void pongPlayer::VtMarkFocusMeterChanged() { MarkFocusMeterChanged(); }  // @ 0x82199188 (was VtMarkNetDirtyPosition)
void pongPlayer::VtMarkFocusMeterGhostChanged() { MarkFocusMeterGhostChanged(); }  // @ 0x82199198 (was VtMarkNetDirtyRotation)
void pongPlayer::VtMarkFocusLevelChanged() { MarkFocusLevelChanged(); }  // @ 0x821991A8 (was VtMarkNetDirtyVelocity)
void pongPlayer::VtMarkOnFire0Changed() { MarkOnFire0Changed(); }        // @ 0x821991B8 (was VtMarkNetDirtyAnimation)
void pongPlayer::VtMarkOnFire1Changed() { MarkOnFire1Changed(); }        // @ 0x821991C8 (was VtMarkNetDirtyShotState)
void pongPlayer::VtMarkOnFire2Changed() { MarkOnFire2Changed(); }    // @ 0x821991D8 (was VtMarkNetDirtyStamina)
void pongPlayer::VtMarkServeStartedChanged() { MarkServeStartedChanged(); }  // @ 0x821991E8 (was VtMarkNetDirtyScore)

// ── State that is sent ──────────────────────────────────────────────────────

/**
 * pongPlayer_WriteSyncedValues @ 0x82195010 | size: 0x2AC (was SinglesNetworkClient_5010_wrh)
 *
 * The changed values for a PlayerUpdateMessage. The tag has one bit for each
 * value that follows; 0x821952C0 reads them.
 */
void pongPlayer_WriteSyncedValues(const pongPlayer* player, netDataBlock* block) {
    const plrSwingLogic* const logic = &player->m_swingLogic;
    const uint32_t changed = player->m_netDirtyFlags;
    block->m_tag = static_cast<int16_t>(changed);
    block->m_byteCount = 0;
    if (changed & 0x01)
        block->Append(logic->m_focusMeter.m_value);
    if (changed & 0x02)
        block->Append(logic->m_focusMeterGhost.m_value);
    if (changed & 0x04)
        block->Append(static_cast<int8_t>(player->m_swingLogic.m_focusLevel.m_value));
    const gdGameData::NotifiedFlag* const columns = MatchSlots()->m_onFire[player->m_inputSlotIdx];
    for (int column = 0; column < 3; ++column) {
        if (changed & (0x08u << column))
            block->Append(columns[column].m_isSet);
    }
    if (changed & 0x40)
        block->Append(reinterpret_cast<const gdGameData::NotifiedFlag*>(&player->m_isServeStarted)->m_isSet);
}

/**
 * pongPlayer_SendMovement @ 0x82194DC0 | size: 0x24C (was phBoundOTGrid_4DC0_g)
 *
 * Only for the player of this machine in a network match and outside of
 * swings: posts 0x384A again and again while the player walks, 0x384B once
 * when it stands, and 0x3813 when a synced value has changed.
 */
void pongPlayer_SendMovement(pongPlayer* player) {
    if (player->m_isRemote != 0 || !g_pGameData->IsOnlineMatch())
        return;
    const pongBlender* const blender = player->m_creature->m_blender;
    const bool isBusy = blender->IsServing() || blender->IsSwinging() || blender->IsJunkSwinging()
                     || blender->IsEmoting() || player->m_playMode == PLAY_MODE_RESTING
                     || player->m_playMode == PLAY_MODE_WAITING;
    if (g_gameLogicType != GAME_LOGIC_MATCH || isBusy)
        return;

    const int32_t slot = player->m_inputSlotIdx;
    if (player->m_isRemotePosUpdateEnabled) {
        const pongMover* const mover = player->m_creature->m_mover;
        const float* const position = mover->m_creature->m_instance->Position();
        const float x = mover->m_previousPosition[0] - position[0];
        const float z = mover->m_previousPosition[2] - position[2];
        if (z * z + x * x > 1e-06f) {
            if (player->m_standingFrames != -1) {
                player->m_standingFrames = -1;
                player->m_movedMessageAmount = 0.0f;
                PostGameMessage(msgNet::kLocalPlayerMoved, LocalPlayerMessageFlags(slot), 0, nullptr);
            } else {
                const float rate = pongnet::PongNet::Get()->m_pTuning->m_playerMovementSamplesPerSecond;
                player->m_movedMessageAmount = __builtin_fmaf(rate, pongnet::PongNet::Get()->m_pMainClock->m_frameLength,
                                                              player->m_movedMessageAmount);
                if (player->m_movedMessageAmount >= 1.0f) {
                    player->m_movedMessageAmount -= static_cast<float>(std::floor(static_cast<double>(player->m_movedMessageAmount)));
                    PostGameMessage(msgNet::kLocalPlayerMoved, LocalPlayerMessageFlags(slot), 0, nullptr);
                }
            }
        } else if (++player->m_standingFrames == 1) {
            PostGameMessage(msgNet::kLocalPlayerStopped, LocalPlayerMessageFlags(slot), 0, nullptr);
        }
    }
    if (player->m_netDirtyFlags) {
        PostGameMessage(msgNet::kSendPlayerData, PlayerMessageFlags(slot), 0, nullptr);
        player->m_netDirtyFlags = 0;
    }
}
