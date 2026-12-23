/**
 * pong_player_input.cpp — Button and stick input of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"
#include "pong_player_internal.hpp"

#include <cmath>

using namespace pongGuest;

extern bool Vector2_ApplyDeadZone(const float* in, float* out);     // @ 0x82199048

static constexpr float kStickDeadZone = 0.26f;       // @ 0x825C80FC (its negative @ 0x82079FB0)
static constexpr float kStickScale    = 1.3513514f;  // @ 0x82079FB4  1 / (1 - 0.26)
static constexpr float kNegativeScale = 3.0f;        // @ 0x825C2EA0

extern void* g_pOptionsData;            // @ 0x8271A364  from +0x50 on 12 bytes for every controller
extern "C" bool ValidateControllerVibration(void* controller);      // @ 0x8220F820
extern void* g_pShotDataMgr;            // @ 0x8271A314  gdShotListsView

/**
 * ControllerRecord_GetStickValue @ 0x821E0508 (was pongPlayer_0508_g) | size: 0xA0
 *
 * Reads one stick direction with a dead zone of 0.26; the rest of the range is
 * scaled back to [-1, 1]. The direction code goes through the record's mirror
 * settings first. NaN gives 0. Callers also pass a float, which is not read.
 */
float ControllerRecord_GetStickValue(const ControllerRecord* record, int button) {
    const float value = record->m_pButtons[record->RemapButton(button)].GetAxis();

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

/** gdShotMultiSet_Cast @ 0x82101700 | size: 0x58 (was game_1700). Null for a shot set of another type. */
void* gdShotMultiSet_Cast(void* shotSet) {
    constexpr uint32_t kType = 0x825C7520;      // the address of the type number is the number
    return CallVirtual<uint8_t>(shotSet, 20, kType) ? shotSet : nullptr;
}

/** The shot set in use, one for a single player and one for two. Null when there is none of the right type. */
static void* CurrentShotMultiSet(const void* activeCamera) {
    const pongMatchSlots* slots = MatchSlots();
    const bool hasTwoPlayers = slots->m_controlMode[0] == 1 && slots->m_controlMode[1] == 1;
    const int32_t index = FieldAt<int32_t>(activeCamera, hasTwoPlayers ? 0x0C : 0x08);
    if (index == -1)
        return nullptr;
    void* shotSet = GuestPtr<void>(ReadGuestPtr<uint32_t>(g_pShotDataMgr, 0x2C)[index]);
    return shotSet ? gdShotMultiSet_Cast(shotSet) : nullptr;
}

/** pongPlayer_7CC0_g @ 0x821E7CC0 | size: 0xCC. Whether +0x30 of the shot set in use is 0, true without one. */
int32_t pongPlayer_7CC0_g(void* activeCamera) {
    const void* shotSet = CurrentShotMultiSet(activeCamera);
    return !shotSet || FieldAt<int32_t>(shotSet, 0x30) == 0;
}

/** phBoundCapsule_7D90_g @ 0x821E7D90 | size: 0xC0. +0x28 of the shot set in use, the number of its current shot. */
int32_t phBoundCapsule_7D90_g(void* activeCamera) {
    const void* shotSet = CurrentShotMultiSet(activeCamera);
    return shotSet ? FieldAt<int32_t>(shotSet, 0x28) : -1;
}

/**
 * pongPlayer_SetSide @ 0x82193628 (was pongPlayer_3628_g) | size: 0xAC
 *
 * Stores the court side of a player in the match slots and in its shot entry,
 * and passes it to the controller record of a player in control mode 1.
 */
void pongPlayer_SetSide(pongPlayer* player, uint8_t flip) {
    pongMatchSlots* slots = MatchSlots();
    const int32_t slot = player->m_inputSlotIdx;

    slots->m_side[slot]     = flip;
    ShotEntry(slot)->m_side = flip;

    if (slots->m_controlMode[slot] == 1) {
        ControllerRecord* record = PlayerRecord(PlayerRecordIndex(slot));
        record->ApplyLayout(flip, pongPlayer_7CC0_g(g_pMatchConfig));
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
    record->m_layout = value;
    record->ApplyLayout(static_cast<pongMatchSlots*>(slots)->m_side[slot], setting);
}

/**
 * pongPlayer_GetStickVector @ 0x821906A0 (was pongPlayer_06A0_g) | size: 0xDC
 *
 * Reads the stick of a player as {-direction 30, -direction 31}, and turns it
 * by 180 degrees when the player's court side equals the match setting.
 */
void pongPlayer_GetStickVector(float* outVec, pongPlayer* player) {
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

/**
 * pongPlayer_GetSpinStickDirection @ 0x821921D0 | size: 0x2BC (was phBoundCapsule_21D0_g)
 *
 * Which of eight directions the right stick of a person points at: 1 up, then
 * clockwise to 8; 0 inside the dead zone, which m_unk17F8 remembers. With the
 * shots 3 to 5 of the camera the axes are swapped.
 */
int pongPlayer_GetSpinStickDirection(pongPlayer* player) {
    constexpr float kSlope = 0.38268f;      // sine of 22.5 degrees
    const int32_t slot = player->m_inputSlotIdx;
    if (MatchSlots()->m_controlMode[slot] != 1)
        return 0;
    const ControllerRecord* record = PlayerRecord(PlayerRecordIndex(slot));
    const int32_t shot = phBoundCapsule_7D90_g(g_pMatchConfig);
    const bool isSwapped = shot == 3 || shot == 4 || shot == 5;
    const ButtonState* buttons = record->m_pButtons;
    const float first = buttons[isSwapped ? 32 : 33].GetAxis();
    const float second = buttons[isSwapped ? 33 : 32].GetAxis();
    const float raw[2] = { second, first };
    float stick[2];
    Vector2_ApplyDeadZone(raw, stick);

    const bool keepsY = FieldAt<uint8_t>(g_pMatchConfig, 6)
                     && (MatchSlots()->m_side[0] ^ FieldAt<uint8_t>(g_pMatchConfig, 5)) == slot;
    const float y = keepsY ? stick[1] : stick[1] * -1.0f;
    const float x = stick[0];
    const float lengthSquared = __builtin_fmaf(x, x, y * y);
    if (!(std::sqrt(lengthSquared) > 0.0f)) {
        player->m_unk17F8 = 1;
        return 0;
    }
    const float scale = lengthSquared == 0.0f ? 0.0f : 1.0f / __builtin_sqrtf(lengthSquared);
    const float down = scale * y;
    const float right = scale * x;
    if (right > kSlope)
        return down > kSlope ? 4 : down < -kSlope ? 2 : 3;
    if (right < -kSlope)
        return down > kSlope ? 6 : down < -kSlope ? 8 : 7;
    return down < 0.0f ? 1 : 5;
}

/**
 * VibrateController @ 0x8220F3A0 | size: 0xDC (was game_F3A0)
 *
 * Asks for a vibration of the controller of a person, unless it is switched
 * off for that controller or a stronger one is going on.
 */
void VibrateController(void* controllers, int32_t slot, int /*unused*/, float strength) {
    if (MatchSlots()->m_controlMode[slot] != 1)
        return;
    void* const vibration = ReadGuestPtr<void>(controllers, 0x1C + 4 * PlayerRecordIndex(slot));
    const int32_t user = FieldAt<int32_t>(vibration, 0x18);
    if (!FieldAt<uint8_t>(g_pOptionsData, 0x50 + 12 * user) || FieldAt<uint8_t>(g_pShell, 0x1EE))
        return;
    if (ValidateControllerVibration(vibration)) {
        FieldAt<float>(vibration, 0x0C) = strength;
        FieldAt<uint8_t>(vibration, 0x04) = 1;
    }
}
