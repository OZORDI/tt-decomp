/**
 * pong_player_input.cpp — Button and stick input of a player
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"
#include "pong_player_internal.hpp"
#include "game/pong_shell.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_shot_data.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/camera/replay_data.hpp"
#include "game/match/pong_message_ids.hpp"

#include <cmath>

using namespace pongGuest;

static constexpr float kStickDeadZone = 0.26f;       // @ 0x825C80FC (its negative @ 0x82079FB0)
static constexpr float kStickScale    = 1.3513514f;  // @ 0x82079FB4  1 / (1 - 0.26)
static constexpr float kNegativeScale = 3.0f;        // @ 0x825C2EA0

extern void* g_pShotDataMgr;            // @ 0x8271A314  gdShotDataMgr

/**
 * Vector2_ApplyDeadZone @ 0x82199048 | size: 0xB8
 *
 * Rescales the ring 0.75 .. 1 to 0 .. 1. Returns false, with a zero output,
 * inside the dead zone.
 */
bool Vector2_ApplyDeadZone(const float* in, float* out) {
    const float kDeadZone = 0.75f;  // @ 0x8202D124
    const float magnitude = sqrtf(in[0] * in[0] + in[1] * in[1]);
    if (magnitude <= kDeadZone) {
        out[0] = 0.0f;
        out[1] = 0.0f;
        return false;
    }
    const float scale = (magnitude - kDeadZone) * 4.0f / magnitude;
    out[0] = in[0] * scale;
    out[1] = in[1] * scale;
    return true;
}

/**
 * ControllerRecord_GetStickValue @ 0x821E0508 | size: 0xA0
 *
 * Reads one stick direction with a dead zone of 0.26; the rest of the range is
 * scaled back to [-1, 1]. The direction code goes through the record's mirror
 * settings first. NaN gives 0. Callers also pass a float, which is not read.
 */
float ControllerRecord_GetStickValue(const gdInputData* record, int button) {
    const float value = record->m_pButtons[record->RemapButton(button)].GetAxis();

    if (value > kStickDeadZone)
        return (value - kStickDeadZone) * kStickScale;
    if (value < -kStickDeadZone)
        return (value + kStickDeadZone) * kStickScale;
    return 0.0f;
}

/**
 * pongPlayer_IsInAIBattle @ 0x82195B60 | size: 0x9C
 *
 * True for a player in control mode 1 while the match byte at +0x159 is set,
 * the input poll returns zero and the match counter at +0x14 is not positive.
 */
bool pongPlayer_IsInAIBattle(const pongPlayer* player) {
    const gdGameData* slots = MatchSlots();
    if (g_pGameData->IsOnlineMatch() || slots->m_trainingType > 0)
        return false;
    return slots->m_controlModes[player->m_inputSlotIdx] == gdGameData::CONTROL_HUMAN && slots->m_bAIBattle != 0;
}

/**
 * pongPlayer::ProcessReplayInput @ 0x8218EE10 | size: 0x1BC
 *
 * Vtable slot 7. Handles one frame of button input for a player in control
 * mode 1; skipped while the game loop is in state 10.
 *
 * A fresh press of button 2 posts message 0x84D for this slot, provided that
 * the other slot is not player controlled or the replay is that of this slot.
 * Otherwise, for slot 0 with m_showsReplayBar of the replay set, stick direction
 * 30 sets the speed of the replay: 1 + v, or 1 + 3v when v is negative.
 */
void pongPlayer::ProcessReplayInput() {
    if (GameShell()->m_currentState == 10)
        return;

    const int32_t slot = m_inputSlotIdx;
    if (MatchSlots()->m_controlModes[slot] != gdGameData::CONTROL_HUMAN)
        return;

    gdInputData* record = PlayerRecord(PlayerRecordIndex(slot));
    const bool hasRecord = HasController();

    const gdGameData* slots = MatchSlots();
    gdReplayMgr* const replay = g_pReplayMgr;
    if (hasRecord && CheckButtonPressed(record->m_pButtons + 2)
        && (slots->m_controlModes[1 - slot] == gdGameData::CONTROL_CPU
            || replay->m_replayPlayer == slot)) {
        PostGameMessage(msgGame::kRequestReplayBypass, SlotMask(static_cast<uint32_t>(slot)), 0, nullptr);
        return;
    }

    if (!replay->m_showsReplayBar || slot != 0 || slots->m_controlModes[0] != gdGameData::CONTROL_HUMAN)
        return;

    const float value = ControllerRecord_GetStickValue(record, 30);
    replay->m_speed = value < g_kFloatZero
        ? value * kNegativeScale + g_kFloatOne
        : value + g_kFloatOne;
}

/**
 * pongPlayer::PrepareAIShot @ 0x821935B8 | size: 0x6C
 *
 * Vtable slot 9. Lets the computer choose a shot, for a player in control mode
 * 0 or one that pongPlayer_IsInAIBattle accepts.
 */
void pongPlayer::PrepareAIShot() {
    if (MatchSlots()->m_controlModes[m_inputSlotIdx] == gdGameData::CONTROL_CPU || pongPlayer_IsInAIBattle(this))
        m_pActionState->PrepareShot();
}

/**
 * pongPlayer_CanSwing @ 0x82195800 | size: 0x90
 *
 * Whether the player may swing: never while both bytes at +0xD4 and +0xD5 of
 * its shot entry are set, always in play modes 2, 3 and 4, otherwise while
 * the opponent has not reached the peak of its swing.
 */
extern "C" bool pongPlayer_CanSwing(pongPlayer* self) {
    const pongBallHitData* shot = ShotEntry(self->m_inputSlotIdx);
    if (shot->m_isLockingEnabled && shot->m_isLocked)
        return false;

    const int32_t mode = self->m_playMode;
    return mode == 4 || mode == 2 || mode == 3
        || self->m_creature->m_blender->IsAnticipating();
}

/** gdShotMultiSet_Cast @ 0x82101700 | size: 0x58. Null for a shot set of another type. */
void* gdShotMultiSet_Cast(void* shotSet) {
    return static_cast<const gdShotSet*>(shotSet)->IsType(gdShotMultiSet::kTypeId) ? shotSet : nullptr;
}

/** The shot set in use, one for a single player and one for two. Null when there is none of the right type. */
static const gdShotMultiSet* CurrentShotMultiSet(const ActiveCamera* camera) {
    const gdGameData* slots = MatchSlots();
    const bool hasTwoPlayers = slots->m_controlModes[0] == gdGameData::CONTROL_HUMAN
        && slots->m_controlModes[1] == gdGameData::CONTROL_HUMAN;
    const int32_t index = hasTwoPlayers ? camera->m_twoPlayerShotSet : camera->m_onePlayerShotSet;
    if (index == -1)
        return nullptr;
    gdShotSet* const shotSet = static_cast<const gdShotDataMgr*>(g_pShotDataMgr)->m_shotSets[index];
    return shotSet ? static_cast<const gdShotMultiSet*>(gdShotMultiSet_Cast(shotSet)) : nullptr;
}

/** ActiveCamera_IsFirstShotSet @ 0x821E7CC0 | size: 0xCC. Whether the first set is current; true without a shot set. */
int32_t ActiveCamera_IsFirstShotSet(void* activeCamera) {
    const gdShotMultiSet* const shotSet = CurrentShotMultiSet(static_cast<const ActiveCamera*>(activeCamera));
    return !shotSet || shotSet->m_currentSet == 0;
}

/** ActiveCamera_GetShot @ 0x821E7D90 | size: 0xC0. The current shot of the shot set in use, or -1. */
int32_t ActiveCamera_GetShot(void* activeCamera) {
    const gdShotMultiSet* const shotSet = CurrentShotMultiSet(static_cast<const ActiveCamera*>(activeCamera));
    return shotSet ? shotSet->m_current : -1;
}

/**
 * pongPlayer_SetSide @ 0x82193628 | size: 0xAC
 *
 * Stores the court side of a player in the match slots and in its shot entry,
 * and passes it to the controller record of a player in control mode 1.
 */
void pongPlayer_SetSide(pongPlayer* player, uint8_t flip) {
    gdGameData* slots = MatchSlots();
    const int32_t slot = player->m_inputSlotIdx;

    slots->m_bFarSide[slot]  = flip;
    ShotEntry(slot)->m_side = flip;

    if (slots->m_controlModes[slot] == gdGameData::CONTROL_HUMAN) {
        gdInputData* record = PlayerRecord(PlayerRecordIndex(slot));
        record->ApplyLayout(flip, ActiveCamera_IsFirstShotSet(g_pActiveCamera));
    }
}

/**
 * pongPlayer_GetStickVector @ 0x821906A0 | size: 0xDC
 *
 * Reads the stick of a player as {-direction 30, -direction 31}, and turns it
 * by 180 degrees when the player's court side equals the match setting.
 */
void pongPlayer_GetStickVector(float* outVec, pongPlayer* player) {
    const gdInputData* record = PlayerRecord(PlayerRecordIndex(player->m_inputSlotIdx));

    const float second = ControllerRecord_GetStickValue(record, 31);
    const float first = ControllerRecord_GetStickValue(record, 30);
    outVec[1] = -second;
    outVec[0] = -first;

    const uint8_t setting = static_cast<uint8_t>(ActiveCamera_IsFirstShotSet(g_pActiveCamera));
    if (MatchSlots()->m_bFarSide[player->m_inputSlotIdx] == setting) {
        outVec[0] = -outVec[0];
        outVec[1] = -outVec[1];
    }
}

/**
 * pongPlayer_GetSpinStickDirection @ 0x821921D0 | size: 0x2BC
 *
 * Which of eight directions the right stick of a person points at: 1 up, then
 * clockwise to 8; 0 inside the dead zone, which m_isSpinStickCentered remembers. With the
 * shots 3 to 5 of the camera the axes are swapped.
 */
int pongPlayer_GetSpinStickDirection(pongPlayer* player) {
    constexpr float kSlope = 0.38268f;      // sine of 22.5 degrees
    const int32_t slot = player->m_inputSlotIdx;
    if (MatchSlots()->m_controlModes[slot] != gdGameData::CONTROL_HUMAN)
        return 0;
    const gdInputData* record = PlayerRecord(PlayerRecordIndex(slot));
    const int32_t shot = ActiveCamera_GetShot(g_pActiveCamera);
    const bool isSwapped = shot == 3 || shot == 4 || shot == 5;
    const ButtonState* buttons = record->m_pButtons;
    const float first = buttons[isSwapped ? 32 : 33].GetAxis();
    const float second = buttons[isSwapped ? 33 : 32].GetAxis();
    const float raw[2] = { second, first };
    float stick[2];
    Vector2_ApplyDeadZone(raw, stick);

    const bool keepsY = static_cast<const ActiveCamera*>(g_pActiveCamera)->m_cameraHasSides
                     && (MatchSlots()->m_bFarSide[0] ^ static_cast<const ActiveCamera*>(g_pActiveCamera)->m_isCameraPosZ) == slot;
    const float y = keepsY ? stick[1] : stick[1] * -1.0f;
    const float x = stick[0];
    const float lengthSquared = x * x + y * y;
    if (!(std::sqrt(lengthSquared) > 0.0f)) {
        player->m_isSpinStickCentered = 1;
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
