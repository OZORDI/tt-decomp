/**
 * pong_player_input.cpp — Button and stick input of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"
#include "pong_player_internal.hpp"

using namespace pongGuest;

static constexpr float kStickDeadZone = 0.26f;       // @ 0x825C80FC (its negative @ 0x82079FB0)
static constexpr float kStickScale    = 1.3513514f;  // @ 0x82079FB4  1 / (1 - 0.26)
static constexpr float kNegativeScale = 3.0f;        // @ 0x825C2EA0

extern float game_00D8(const ButtonState* input);    // @ 0x821E00D8

/**
 * ControllerRecord_GetStickValue @ 0x821E0508 (was pongPlayer_0508_g) | size: 0xA0
 *
 * Reads one stick direction with a dead zone of 0.26; the rest of the range is
 * scaled back to [-1, 1]. The direction code goes through the record's mirror
 * settings first. NaN gives 0. Callers also pass a float, which is not read.
 */
float ControllerRecord_GetStickValue(const ControllerRecord* record, int button) {
    const float value = game_00D8(record->m_pButtons + record->RemapButton(button));

    if (value > kStickDeadZone)
        return (value - kStickDeadZone) * kStickScale;
    if (value < -kStickDeadZone)
        return (value + kStickDeadZone) * kStickScale;
    return 0.0f;
}

/**
 * pongPlayer_5B60_gen @ 0x82195B60 | size: 0x9C
 *
 * True for a player in control mode 1 while the match byte at +0x159 is set,
 * the input poll returns zero and the match counter at +0x14 is not positive.
 */
bool pongPlayer_5B60_gen(const pongPlayer* player) {
    const pongMatchSlots* slots = MatchSlots();
    if (static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)) != 0 || slots->m_unk014 > 0)
        return false;
    return slots->m_controlMode[player->m_inputSlotIdx] == 1 && slots->m_unk159 != 0;
}

/**
 * pongPlayer::CheckButtonInput @ 0x8218EE10 | size: 0x1BC
 *
 * Vtable slot 7. Handles one frame of button input for a player in control
 * mode 1; skipped while the game loop is in state 10.
 *
 * A fresh press of button 2 posts message 0x84D for this slot, provided that
 * the other slot is not player controlled or this slot owns the camera data.
 * Otherwise, for slot 0 with the camera byte at +0x68CFA set, stick direction
 * 30 sets the camera factor at +0x68CEC: 1 + v, or 1 + 3v when v is negative.
 */
void pongPlayer::CheckButtonInput() {
    if (FieldAt<int32_t>(g_pShell, 0x0C) == 10)
        return;

    const int32_t slot = m_inputSlotIdx;
    if (MatchSlots()->m_controlMode[slot] != 1)
        return;

    ControllerRecord* record = PlayerRecord(PlayerRecordIndex(slot));
    const bool hasRecord = CallVirtual<bool>(this, 1);

    const pongMatchSlots* slots = MatchSlots();
    uint8_t* cameraData = GuestPtr<uint8_t>(g_pReplayMgr);
    if (hasRecord && CheckButtonPressed(record->m_pButtons + 2)
        && (slots->m_controlMode[1 - slot] == 0
            || FieldAt<int32_t>(cameraData, 0x68D00) == slot)) {
        PostGameMessage(0x84D, SlotMask(static_cast<uint32_t>(slot)), 0, nullptr);
        return;
    }

    if (!FieldAt<uint8_t>(cameraData, 0x68CFA) || slot != 0 || slots->m_controlMode[0] != 1)
        return;

    const float value = ControllerRecord_GetStickValue(record, 30);
    FieldAt<float>(cameraData, 0x68CEC) = value < g_kFloatZero
        ? __builtin_fmaf(value, kNegativeScale, g_kFloatOne)
        : value + g_kFloatOne;
}

/**
 * pongPlayer::OnButtonReleased @ 0x821935B8 | size: 0x6C
 *
 * Vtable slot 9. Lets the computer choose a shot, for a player in control mode
 * 0 or one that pongPlayer_5B60_gen accepts.
 */
void pongPlayer::OnButtonReleased() {
    if (MatchSlots()->m_controlMode[m_inputSlotIdx] == 0 || pongPlayer_5B60_gen(this))
        static_cast<aiPlayer*>(m_pActionState)->PrepareShot();
}

/**
 * pongPlayer_5800_h @ 0x82195800 | size: 0x90
 *
 * Whether the player may swing: never while both bytes at +0xD4 and +0xD5 of
 * its shot entry are set, always in play modes 2, 3 and 4, otherwise while
 * the opponent has not reached the peak of its swing.
 */
extern "C" bool pongPlayer_5800_h(pongPlayer* self) {
    const pongBallHitData* shot = ShotEntry(self->m_inputSlotIdx);
    if (shot->m_isLockingEnabled && shot->m_isLocked)
        return false;

    const int32_t mode = self->m_playMode;
    return mode == 4 || mode == 2 || mode == 3
        || self->m_pOpponent->m_pPlayerState->IsBeforeSwingPeak();
}

/**
 * pongPlayer_3628_g @ 0x82193628 | size: 0xAC
 *
 * Stores the court side of a player in the match slots and in its shot entry,
 * and passes it to the controller record of a player in control mode 1.
 */
void pongPlayer_3628_g(pongPlayer* player, uint8_t flip) {
    pongMatchSlots* slots = MatchSlots();
    const int32_t slot = player->m_inputSlotIdx;

    slots->m_side[slot]     = flip;
    ShotEntry(slot)->m_side = flip;

    if (slots->m_controlMode[slot] == 1) {
        ControllerRecord* record = PlayerRecord(PlayerRecordIndex(slot));
        pongPlayer_05A8_g(record, flip, pongPlayer_7CC0_g(g_pMatchConfig));
    }
}

/**
 * pongPlayer_9C60_g @ 0x821C9C60 | size: 0x70
 *
 * Stores a value at +0x08 of a slot's controller record and applies the
 * slot's court side to it. Does nothing for a slot without a record.
 */
void pongPlayer_9C60_g(void* slots, int slot, uint32_t value) {
    const int32_t setting     = pongPlayer_7CC0_g(g_pMatchConfig);
    const int32_t recordIndex = PlayerRecordIndex(slot);
    if (recordIndex < 0 || recordIndex >= 4)
        return;

    ControllerRecord* record = PlayerRecord(recordIndex);
    FieldAt<uint32_t>(record, 0x08) = value;
    pongPlayer_05A8_g(record, static_cast<pongMatchSlots*>(slots)->m_side[slot], setting);
}

/**
 * pongPlayer_06A0_g @ 0x821906A0 | size: 0xDC
 *
 * Reads the stick of a player as {-direction 30, -direction 31}, and turns it
 * by 180 degrees when the player's court side equals the match setting.
 */
void pongPlayer_06A0_g(float* outVec, pongPlayer* player) {
    const int32_t slot = player->m_inputSlotIdx;
    const ControllerRecord* record = PlayerRecord(PlayerRecordIndex(slot));

    outVec[1] = -ControllerRecord_GetStickValue(record, 31);
    outVec[0] = -ControllerRecord_GetStickValue(record, 30);

    const uint8_t setting = static_cast<uint8_t>(pongPlayer_7CC0_g(g_pMatchConfig));
    if (MatchSlots()->m_side[slot] == setting) {
        outVec[0] = -outVec[0];
        outVec[1] = -outVec[1];
    }
}
