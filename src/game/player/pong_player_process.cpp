/**
 * pong_player_process.cpp — What a player does with its input each frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * ProcessInput moves the player and starts serves and swings, for people and
 * for the computer. The functions around it prepare a serve or a swing, aim
 * it, and change the camera.
 */

#include "ai_player.hpp"
#include "pong_player_internal.hpp"

#include "../audio/pong_audio_manager.hpp"
#include "../match/match_score.hpp"
#include "game/pong_lerp_queue.hpp"

#include <cmath>

using namespace pongGuest;

extern int32_t     lbl_825C9A2C;             // @ 0x825C9A2C  1 in training, 2 for a spectator
extern const char* g_optionForceSpectator[]; // @ 0x825D1768
extern void*       lbl_8260639C;             // @ 0x8260639C  network coordinator
extern void*       g_pAudioManager;          // @ 0x82606410
extern void*       g_pCameraMgr;             // @ 0x8260641C
extern void*       g_pInlineCinematics;      // @ 0x82606424
extern uint8_t     g_unk8260642E;            // @ 0x8260642E  log the time from the button press to the end of the swing
extern uint8_t     g_unk8260642F;            // @ 0x8260642F
extern void*       g_pMatchHud;              // @ 0x82606610
extern void*       g_pTrainingHud;           // @ 0x82606614
extern float       g_cm_frameTime;           // @ 0x825CAEC0
extern float       g_swingStick[2][2];       // @ 0x82606960  stick of each player, X and Z
extern void*       g_pOptionsData;           // @ 0x8271A364
extern void*       g_pPongNet;               // @ 0x8271A328

extern bool pongInlineCinematics_IsRunning(const void* cinematics);               // @ 0x8216EA00
extern void Camera_LoadPlayerTableValues(void* object);                           // @ 0x8216CF48
extern int32_t phBoundCapsule_7D90_g(void* activeCamera);                         // @ 0x821E7D90  number of the camera shot
extern void pg_7BD0_g(void* activeCamera, int32_t shot);                          // @ 0x821E7BD0  changes to a camera shot
extern bool Vector2_ApplyDeadZone(const float* in, float* out);                   // @ 0x82199048
extern bool CheckButtonReleased(void* record);                                    // @ 0x821E0068  only on the frame a button comes up
namespace pongnet { const char* FormatCurrentTime(); }                            // @ 0x82391480
extern "C" void pongPlayer_62C0_g(pongPlayer* self, uint8_t enable);             // @ 0x821962C0
extern "C" bool pongPlayer_5800_h(pongPlayer* self);                              // @ 0x82195800  whether the player may swing
extern "C" void* pongPlayer_E000_g(pongPlayer* playerState);                      // @ 0x820CE000  pongLerpEntry of the hit
extern void SinglesNetworkClient_SetFloatContextProperty(void* hud, float value);  // @ 0x822F1408

/** Camera shots that the button goes through, by shot number: in a match, in training, for a spectator. */
extern const uint8_t g_cameraShotUses[6][3];
const uint8_t g_cameraShotUses[6][3] = {  // @ 0x825D81CC
    {1, 1, 1}, {0, 0, 0}, {1, 1, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1},
};

namespace {

/** Indices into ControllerRecord::m_pButtons, and codes for IsButtonDown. */
enum PlayerButton : int {
    BUTTON_CAMERA      = 1,
    BUTTON_SWING_FIRST = 50,  // four of them
    BUTTON_UNK54       = 54,
    BUTTON_UNK55       = 55,
    BUTTON_TOSS        = 56,
    BUTTON_ITZ         = 57,
    STICK_X            = 30,
    STICK_Y            = 31,
};

bool IsPerson(const pongPlayer* player) {
    return MatchSlots()->m_controlMode[player->m_inputSlotIdx] == 1;
}

ControllerRecord* Controller(const pongPlayer* player) {
    return PlayerRecord(PlayerRecordIndex(player->m_inputSlotIdx));
}

bool IsSpectating() {
    return lbl_825C9A2C == 2 || g_optionForceSpectator[1] != nullptr;
}

/** The three shots from behind a player, or what else they have in common. */
bool IsPlayerShot(int32_t shot) {
    return shot == 0 || shot == 1 || shot == 2;
}

/** Notes the state of the match in the shot entry. */
void StampShot(pongBallHitData* shot) {
    const MatchScore* const score = static_cast<const MatchScore*>(g_pMatchData);
    shot->m_gameNumber  = static_cast<uint8_t>(score->m_games[1] + score->m_games[0]);
    shot->m_serveNumber = static_cast<uint16_t>(score->m_servesThisGame);
}

void ClearSpinButtons(pongPlayer* player) {
    player->m_unk1908 = 0.0f;
    player->m_unk190C = 0.0f;
    player->m_unk1910 = 0.0f;
    player->m_unk1914 = 0.0f;
    player->m_unk19C0 = 0;
    player->m_unk19C1 = 0;
    player->m_unk19C2 = 0;
    player->m_unk19C3 = 0;
}

void ClearSpinPush(pongPlayer* player) {
    FieldAt<vec3>(player, 0x19B0) = vec3{};
}

}  // namespace

// ── Buttons ──────────────────────────────────────────────────────────────

/**
 * pongPlayer_IsSwingButtonPressed @ 0x8218ECA0 | size: 0x110 (was game_ECA0)
 *
 * One of the four swing buttons, or the right stick once it has been in the
 * middle.
 */
bool pongPlayer_IsSwingButtonPressed(pongPlayer* player) {
    if (!IsPerson(player))
        return false;

    ButtonState* const buttons = Controller(player)->m_pButtons;
    for (int i = 0; i < 4; ++i) {
        if (CheckButtonPressed(&buttons[BUTTON_SWING_FIRST + i]))
            return true;
    }
    const int direction = pongPlayer_GetSpinStickDirection(player);
    if (!player->m_unk1DD || direction == 0 || !player->m_unk17F8)
        return false;
    player->m_unk17F8 = 0;
    return true;
}

/**
 * pongPlayer_IsSwingPressed @ 0x8218EBA8 | size: 0xF4 (was io_EBA8)
 *
 * Whether the player wants to swing or serve: the computer's decision or the
 * buttons of a person.
 */
bool pongPlayer_IsSwingPressed(pongPlayer* player) {
    const pongMatchSlots* const slots = MatchSlots();
    const bool isBlocked = static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)) != 0 && slots->m_unk14F;
    const int32_t controlMode = slots->m_controlMode[player->m_inputSlotIdx];
    if ((controlMode == 0 || player->m_unk1988 || pongPlayer_5B60_gen(player)) && controlMode != 2)
        return static_cast<const aiPlayer*>(player->m_pActionState)->m_isSwingPressed;
    if (controlMode == 1 && player->m_unk18CB && !isBlocked)
        return pongPlayer_IsSwingButtonPressed(player);
    return false;
}

// ── Camera ───────────────────────────────────────────────────────────────

/** NextCameraShot @ 0x821E7F48 | size: 0xB0 (was pg_7F48_g). The next of the six shots that can be used here. */
int32_t NextCameraShot(int32_t shot) {
    const int32_t use = lbl_825C9A2C == 1 ? 1 : IsSpectating() ? 2 : 0;
    do {
        if (++shot == 6)
            shot = 0;
    } while (!g_cameraShotUses[shot][use]);
    return shot;
}

/** pongPlayer_CanChangeCamera @ 0x82195A70 | size: 0xF0 (was pg_5A70_g) */
bool pongPlayer_CanChangeCamera(const pongPlayer* player) {
    const bool isSpectating = IsSpectating();
    const bool isRunning = pongInlineCinematics_IsRunning(g_pInlineCinematics);
    const bool isOver = static_cast<const MatchScore*>(g_pMatchData)->IsMatchOver();
    return !(isOver || isRunning || isSpectating || player->m_playMode == 3 || player->m_playMode == 4
             || player->m_playMode == 7);
}

/**
 * pongPlayer_IsCameraChangePressed @ 0x82195918 | size: 0x154 (was pg_5918_fw)
 *
 * With two people the camera can only be changed before a serve.
 */
bool pongPlayer_IsCameraChangePressed(const pongPlayer* player) {
    const bool isSpectating = IsSpectating();
    const pongMatchSlots* const slots = MatchSlots();
    const int32_t people = (slots->m_controlMode[1] == 1) + (slots->m_controlMode[0] == 1);
    const bool isPressed = (people == 0 || IsPerson(player))
                        && CheckButtonPressed(&Controller(player)->m_pButtons[BUTTON_CAMERA]);
    const bool isAllowed = !isSpectating && (people <= 1 || player->m_playMode == 2);
    return isPressed && isAllowed;
}

/**
 * pongPlayer_UpdateCameraShot @ 0x82198840 | size: 0x208 (was pg_8840_g)
 *
 * Follows the camera button and the camera chosen in the options, which has
 * one setting for a single person and one for two. The setting follows a
 * change with the button.
 */
void pongPlayer_UpdateCameraShot(pongPlayer* player) {
    if (!pongPlayer_CanChangeCamera(player))
        return;

    const pongMatchSlots* const slots = MatchSlots();
    const bool isOnePerson = (slots->m_controlMode[1] == 1) + (slots->m_controlMode[0] == 1) == 1;
    int32_t shot = phBoundCapsule_7D90_g(g_pMatchConfig);
    const uint32_t settingOffset = isOnePerson ? 0x40 : 0x44;
    const int32_t setting = FieldAt<int32_t>(g_pOptionsData, settingOffset);

    bool isPlayerShot = IsPlayerShot(shot);
    if (shot == 2) {
        if (setting == 0)
            pg_7BD0_g(g_pMatchConfig, 0);
    } else if (shot == 0 && setting == 1) {
        pg_7BD0_g(g_pMatchConfig, 2);
    }

    if (pongPlayer_IsCameraChangePressed(player)) {
        shot = NextCameraShot(shot);
        pg_7BD0_g(g_pMatchConfig, shot);
        Camera_LoadPlayerTableValues(static_cast<uint8_t*>(ReadGuestPtr<void>(g_pCameraMgr, 0x30)) + 0x1190);
        pongAudioManager* const audio = static_cast<pongAudioManager*>(g_pAudioManager);
        audio->Play2dSound("HUD:CAMERA_CHANGE", ReadGuestPtr<rage::audControlGroup>(audio, 0x38), 0, 1.0f, 0.0f);
        isPlayerShot = IsPlayerShot(shot);
    }

    if (!isPlayerShot)
        return;
    const int32_t current = phBoundCapsule_7D90_g(g_pMatchConfig);
    if (current == 0 && setting == 1)
        FieldAt<int32_t>(g_pOptionsData, settingOffset) = 0;
    else if (current == 2 && setting == 0)
        FieldAt<int32_t>(g_pOptionsData, settingOffset) = 1;
}

// ── Start of a serve or a swing ──────────────────────────────────────────

/**
 * pongPlayer_SetupServe @ 0x82192F00 | size: 0x108
 *
 * Prepares the shot entry for a serve. The spin of the shot before is only
 * kept for a soft one.
 */
void pongPlayer_SetupServe(pongPlayer* player) {
    nop_8240E6D0("pongPlayer::SetupServe %s", pongnet::FormatCurrentTime());
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    if (shot->m_swingType != 3)
        shot->m_spinAxis = vec3{};

    static_cast<pongSwingTracker*>(player->m_pSwingTracker)->FinalizeServeSetup();
    player->m_pServeMeter->m_unk22 = 0;
    CallVirtual<void>(player, 9);

    plrSwingLogic* const logic = SwingLogic(player);
    logic->m_isItzActivated = 0;
    logic->m_isSoftShot = 0;
    shot->m_swingType = logic->TakeSwingType(player->m_inputSlotIdx);
    shot->UpdateGravity(MatchSlots()->m_unk09C[player->m_inputSlotIdx]);
    shot->m_flags = static_cast<uint16_t>((shot->m_flags & 0xFF) | pongBallHitData::kFlagServe);

    player->m_unk18C8 = 1;
    ShotHeader(player->m_inputSlotIdx)->m_isServeWanted = 0;
    ShotHeader(player->m_inputSlotIdx)->m_isServeReady = 0;
}

/**
 * pongPlayer_InitServe @ 0x82192D88 | size: 0x178 (was pongPlayer_2D88_g)
 *
 * The ball is thrown up: clears what is left of the last shot and takes the
 * force from the serve meter.
 */
void pongPlayer_InitServe(pongPlayer* player) {
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    pongSwingTracker* const tracker = static_cast<pongSwingTracker*>(player->m_pSwingTracker);
    shot->Unlock();
    shot->m_flags &= static_cast<uint16_t>(~pongBallHitData::kCountMask);
    shot->Reset();
    tracker->FinalizeServeSetup();  // twice in the original
    tracker->FinalizeServeSetup();
    player->m_pServeMeter->m_unk22 = 0;
    player->m_swingFlags = 0;
    pongPlayer_ReadSpinButtons(player, (shot->m_flags & pongBallHitData::kFlagServe) != 0);

    pongServeMeter* const meter = player->m_pServeMeter;
    meter->m_isIdle = 1;
    meter->m_unk20 = 0;
    ClearSpinButtons(player);
    const float force = meter->m_stoppedValue;
    shot->m_serveMeterValue = force;
    shot->m_swingType = 1;
    shot->m_flags = 0;
    shot->m_hitForce = ClampToRange(force, 0.2f, 1.0f);  // @ 0x825C8084
    StampShot(shot);

    ClearSpinPush(player);
    player->m_unk19D6 = 0;
    player->m_unk19E2 = 0;
    shot->m_unk150[0] = 0;
    player->m_unk19CC = 0.0f;
    player->m_unk19A8 = 0.0f;
    pongPlayer_SetupServe(player);
}

/** pongPlayer_InitSwing @ 0x82190780 | size: 0x208 (was pongPlayer_0780_g) */
void pongPlayer_InitSwing(pongPlayer* player) {
    nop_8240E6D0("Called Init Swing for Player %d", player->m_inputSlotIdx);
    alignas(16) vec3 noKick;  // the fourth component is not set
    noKick.x = 0.0f;
    noKick.y = 0.0f;
    noKick.z = 0.0f;
    player->m_swingFlags = 0;

    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    shot->Unlock();
    static_cast<pongSwingTracker*>(player->m_pSwingTracker)->FinalizeServeSetup();
    player->m_pServeMeter->m_unk22 = 0;

    shot->m_flags &= 0xFF;
    shot->m_tableTargetKick = noKick;
    shot->m_unk0C0 = static_cast<uint16_t>(static_cast<const MatchScore*>(g_pMatchData)->m_unk18);
    StampShot(shot);
    player->m_unk1E4 = shot->m_tableTargetPos[0];
    player->m_unk1E8 = shot->m_tableTargetPos[1];

    pongSwingTracker* const tracker = static_cast<pongSwingTracker*>(player->m_pSwingTracker);
    tracker->m_gridB.m_column = 1;
    tracker->m_gridB.m_row = 1;
    tracker->m_gridA.m_column = 1;
    tracker->m_gridA.m_row = 1;

    ClearSpinPush(player);
    ClearSpinButtons(player);
    player->m_unk19D6 = 0;
    player->m_unk19E1 = 0;
    player->m_unk19E2 = 0;
    shot->m_unk150[0] = 0;
    CallVirtual<void>(player, 9);
    shot->m_swingType = SwingLogic(player)->TakeSwingType(player->m_inputSlotIdx);
    shot->UpdateGravity(MatchSlots()->m_unk09C[player->m_inputSlotIdx]);

    // How far the ball flies: 0 up to a squared distance of 7, 1 at 22.
    const float x = shot->m_worldTargetPos.x - shot->m_ballPos.x;
    const float y = shot->m_worldTargetPos.y - shot->m_ballPos.y;
    const float z = shot->m_worldTargetPos.z - shot->m_ballPos.z;
    float beyond = x * x + y * y + z * z - 7.0f;  // @ 0x825C7598
    if (beyond < 0.0f)
        beyond = 0.0f;
    shot->m_unk154 = beyond * 0.06666667f;        // @ 0x82079E7C

    pongPlayer_ReadSpinButtons(player, false);
    player->m_unk19D8 = 1;
    player->m_unk19D7 = 1;
    nop_8240E6D0("Locked Out swing Input for player %d.", player->m_inputSlotIdx);
}

/**
 * pongPlayer_GetSpinStickStrength @ 0x82192490 | size: 0xE4 (was game_2490)
 *
 * How far the right stick of a person is pushed, along the stronger axis.
 */
float pongPlayer_GetSpinStickStrength(const pongPlayer* player) {
    if (!IsPerson(player))
        return 0.0f;
    const ButtonState* const buttons = Controller(player)->m_pButtons;
    const float y = buttons[33].GetAxis();
    const float x = buttons[32].GetAxis();
    const float stick[2] = {x, y};
    float moved[2];
    Vector2_ApplyDeadZone(stick, moved);
    return std::fabs(moved[0]) > std::fabs(moved[1]) ? std::fabs(moved[0]) : std::fabs(moved[1]);
}

/**
 * pongPlayer_SetSwingFlags @ 0x821D6C70 | size: 0x98 (was pongPlayer_6C70_p46)
 *
 * The conditions for the selection of a swing animation.
 */
void pongPlayer_SetSwingFlags(uint32_t* flags, bool isTracked, bool isSoft, uint8_t unk19C0, uint8_t unk19C1,
                              uint8_t unk19C2, uint8_t unk19C3) {
    *flags = 0x01;
    if (isTracked)
        *flags |= 0x02;
    if (isSoft)
        *flags |= 0x04;
    if (unk19C0)
        *flags |= 0x08;
    if (unk19C1)
        *flags |= 0x10;
    if (unk19C2)
        *flags |= 0x20;
    if (unk19C3)
        *flags |= 0x40;
}

/**
 * pongPlayer_SetupSwing @ 0x82190D38 | size: 0x1A0 (was game_0D38)
 *
 * The kind of swing is known: the swing itself can start in the next update.
 * Without meter the strong kinds become the ordinary ones.
 */
void pongPlayer_SetupSwing(pongPlayer* player) {
    nop_8240E6D0("Called Setup Swing for Player %d", player->m_inputSlotIdx);
    player->m_unk19D7 = 0;
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    if (shot->m_swingType != 3)
        shot->m_spinAxis = vec3{};

    plrSwingLogic* const logic = SwingLogic(player);
    const bool isTracked = MatchSlots()->TrackedColumns(player->m_inputSlotIdx)[player->m_unk1888].m_value
                        && shot->m_swingType != 3;
    if (isTracked) {
        shot->m_swingType = 9;
        logic->m_isItzActivated = 1;
    } else if (shot->m_swingType >= 8 && player->m_focusMeter * 0.001f <= 0.0f) {
        logic->m_isItzActivated = 0;
        shot->m_swingType = shot->m_swingType == 11 ? 6 : 5;
    }
    pongPlayer_SetSwingFlags(&player->m_swingFlags, isTracked, shot->m_swingType == 3, player->m_unk19C0,
                             player->m_unk19C1, player->m_unk19C2, player->m_unk19C3);
    player->m_unk18B9 = 1;
}

/**
 * pongPlayer_ChooseSwingType @ 0x82190988 | size: 0x3B0 (was pongPlayer_0988_g)
 *
 * After the swing button a person still has three frames: with button 55 the
 * swing becomes a strong one, with button 54 or the right stick a soft one,
 * whose force grows while the button is held.
 */
void pongPlayer_ChooseSwingType(pongPlayer* player) {
    constexpr float kWait     = 3.0f;         // frames, @ 0x825C2EA0
    constexpr float kForceUp  = 0.33333334f;  // each frame, @ 0x825C806C
    constexpr float kMaxForce = 0.6f;         // @ 0x82079CA0
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    const int32_t type = shot->m_swingType;
    if (type >= 8) {
        pongPlayer_SetupSwing(player);
        return;
    }

    const int32_t controlMode = MatchSlots()->m_controlMode[player->m_inputSlotIdx];
    if (controlMode == 1 && !pongPlayer_5B60_gen(player)) {
        const float strength = pongPlayer_GetSpinStickStrength(player);
        const ControllerRecord* const controller = Controller(player);
        const float now = FieldAt<float>(g_pongMatchTiming, 0x30);
        if (player->m_unk18E0 <= 0.0f) {
            if (strength <= 0.0f && !controller->IsButtonDown(BUTTON_UNK54) && !controller->IsButtonDown(BUTTON_UNK55)) {
                shot->m_swingType = 5;
                pongPlayer_SetupSwing(player);
                return;
            }
            if (controller->IsButtonDown(BUTTON_UNK54)) {
                player->m_unk18E0 = now;
                shot->m_swingType = 3;
            } else if (controller->IsButtonDown(BUTTON_UNK55)) {
                player->m_unk18E0 = now;
                shot->m_swingType = 9;
                shot->m_unk150[2] = 1;
                SwingLogic(player)->m_isItzActivated = 1;
                pongPlayer_SetupSwing(player);
                return;
            } else if (strength > 0.0f) {
                player->m_unk18E4 = 1;
                player->m_unk18E0 = now;
            }
        }
        if (strength > player->m_unk18E8)
            player->m_unk18E8 = strength;

        if (now - player->m_unk18E0 > g_cm_frameTime * kWait) {
            player->m_unk18E0 = 0.0f;
            if (ShotHeader(player->m_inputSlotIdx)->m_unk25) {
                if (!player->m_unk18E4) {
                    shot->m_swingType = 3;
                    shot->m_hitForce = ClampToRange(shot->m_hitForce + kForceUp, 0.0f, kMaxForce);
                } else if (strength >= 0.0f && strength < 0.5f) {
                    shot->m_swingType = 3;
                    shot->m_hitForce = ClampToRange(player->m_unk18E8 * 0.5f, 0.5f, kMaxForce);
                }
            }
            pongPlayer_SetupSwing(player);
        } else if (!player->m_unk18E4) {
            shot->m_hitForce = ClampToRange(shot->m_hitForce + kForceUp, 0.0f, kMaxForce);
        }
        return;
    }

    if (controlMode != 0 && !pongPlayer_5B60_gen(player))
        return;
    if (type == 3) {
        const float now = FieldAt<float>(g_pongMatchTiming, 0x30);
        if (player->m_unk18E0 == 0.0f) {
            player->m_unk18E0 = now;
            return;
        }
        if (!(now - player->m_unk18E0 > g_cm_frameTime * kWait))
            return;
        player->m_unk18E0 = 0.0f;
        shot->m_hitForce = static_cast<const aiPlayer*>(player->m_pActionState)->m_unk4F4;
    }
    pongPlayer_SetupSwing(player);
}

// ── A running swing ──────────────────────────────────────────────────────

/**
 * pongPlayer_AimSwing @ 0x8218EFD0 | size: 0x290 (was ref_fi_EFD0)
 *
 * Takes the time and place of the hit from the swing once they are known, and
 * lets the stick and the buttons change the shot. In a network game it asks for
 * more time when the ball is not there yet.
 */
void pongPlayer_AimSwing(pongPlayer* player) {
    const int32_t slot = player->m_inputSlotIdx;
    const void* stats = ReadGuestPtr<void>(plrPlayerMgr_GetCharData(g_pGameData, static_cast<uint32_t>(slot)), 0x28);
    pongBallHitData* const shot = ShotEntry(slot);

    if (!(shot->m_flags & 0x4000)) {
        const pongLerpEntry* const hit = static_cast<const pongLerpEntry*>(
            pongPlayer_E000_g(player->m_pOpponent->m_pPlayerState));
        if (hit) {
            const bool isValid = FieldAt<uint8_t>(hit, 0x0A) && !FieldAt<uint8_t>(hit, 0x08);
            if (isValid && player->IsLocomotionReady()) {
                shot->m_hitElapsedTime = hit->m_time;
                shot->m_ballPos = hit->m_position;
            }
            shot->m_flags |= 0x4000;
        }
    }

    const bool isSoft = shot->m_swingType == 3;
    if (player->m_unk1840)
        FieldAt<uint32_t>(player->m_unk1840, 0x20) = isSoft ? 1 : 0;
    pongPlayer_ReadSpinButtons(player, (shot->m_flags & pongBallHitData::kFlagServe) != 0);

    pongSwingTracker* const tracker = static_cast<pongSwingTracker*>(player->m_pSwingTracker);
    const pongMatchSlots* const slots = MatchSlots();
    tracker->UpdateAim(player->m_swingStrengthX, player->m_swingStrengthY, GuestPtr<void>(player->m_unk1C0),
                       FieldAt<float>(stats, 0x9C), player->m_playMode == 4, slots->m_side[player->m_inputSlotIdx], isSoft);
    tracker->ApplyAim(&FieldAt<float>(MatchSlots()->m_pTransform[player->m_inputSlotIdx], 0x30));

    if (FieldAt<int32_t>(player->m_pMessageHandler, 0x60) == 1 || !player->IsLocomotionReady()
        || !(shot->m_hitElapsedTime > 0.0f))
        return;
    const void* const client = ReadGuestPtr<void>(g_pPongNet, 0x18);
    if (!client || !FieldAt<uint8_t>(client, 0xAA0))
        return;

    const uint16_t flags = shot->m_flags;
    if (flags & pongBallHitData::kFlagCounts) {
        shot->m_flags = static_cast<uint16_t>((flags & ~pongBallHitData::kCountMask)
                                            | ((flags + 1) & pongBallHitData::kCountMask));
    } else {
        shot->m_flags = static_cast<uint16_t>((flags & 0xF000) | pongBallHitData::kFlagCounts);
    }
    PostGameMessage(0x3810, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
}

/**
 * pongPlayer_ReleaseStick @ 0x82195ED8 | size: 0x2A4 (was pongPlayer_5ED8_g)
 *
 * After pongPlayer_RememberStick a person does not walk before the stick has
 * been moved, or before the player has stood for a while. In a rally and with
 * a stopped serve meter the direction is noted again until the swing starts.
 */
void pongPlayer_ReleaseStick(pongPlayer* player) {
    if (!IsPerson(player))
        return;
    const ControllerRecord* const controller = Controller(player);
    const auto direction = [controller](int stick) {
        return static_cast<float>(std::floor(static_cast<double>(ControllerRecord_GetStickValue(controller, stick) * 10.0f)));
    };

    const bool isServe = (ShotEntry(player->m_inputSlotIdx)->m_flags & pongBallHitData::kFlagServe) != 0;
    const pongPlayerState* const blender = player->m_pOpponent->m_pPlayerState;
    const bool isSwinging = isServe ? blender->IsRecovering() : blender->IsSwingTimerActive();
    if (!player->m_unk1989)
        return;

    if (isServe ? !player->m_pServeMeter->m_isStopped : player->m_playMode == 1 || player->m_playMode == 6) {
        player->m_unk1970 = direction(STICK_X);
        player->m_unk1974 = direction(STICK_Y);
        player->m_unk19ED = 1;
        return;
    }
    if (!player->m_unk19ED)
        return;

    float standingTime = 0.0f;
    if (!IsInServeMode(player) && !isSwinging) {
        FieldAt<uint8_t>(player->m_pOpponent->m_pPhysicsBound, 0x40) |= 1;
        if (player->m_unk19A4 == 0.0f)
            player->m_unk19A4 = FieldAt<float>(g_pongMatchTiming, 0x30);
        else
            standingTime = FieldAt<float>(g_pongMatchTiming, 0x30) - player->m_unk19A4;
    }
    const float x = direction(STICK_X);
    const float y = direction(STICK_Y);
    if (player->m_unk1970 != x || player->m_unk1974 != y || standingTime > player->m_unk19AC)
        pongPlayer_62C0_g(player, 1);
}

// ── Every frame ──────────────────────────────────────────────────────────

namespace {

/** Keeps the speed limits of a player of another machine, who is moved by the network code. */
void UpdateRemoteMover(pongPlayer* player) {
    void* const mover = player->m_pOpponent->m_pPhysicsBound;
    player->m_swingStrengthX = 0.0f;
    player->m_swingStrengthY = 0.0f;
    const float topSpeed = pongPlayer_GetTopSpeed(player);
    FieldAt<float>(mover, 0x48) = topSpeed;
    FieldAt<float>(mover, 0x4C) = topSpeed * topSpeed;
    const void* const settings = ReadGuestPtr<void>(g_pPongNet, 0x04);
    const float limit = FieldAt<float>(settings, IsInServeMode(player) ? 0x15C : 0x158);
    FieldAt<float>(mover, 0x50) = limit;
    FieldAt<float>(mover, 0x54) = limit * limit;
}

/** The swing button was pressed. Returns true when the meter for a serve is to start. */
bool HandleSwingButton(pongPlayer* player) {
    if (g_unk8260642E) {
        player->m_buttonPressTime = FieldAt<float>(g_pongMatchTiming, 0x30);
        nop_8240E6D0("Player ID %d just pressed the swing button at time %f sec", player->m_inputSlotIdx,
                     static_cast<double>(FieldAt<float>(g_pongMatchTiming, 0x30)));
    }

    switch (player->m_playMode) {
    case 2:
        if (player->m_pServeMeter->m_unk22)
            return false;
        player->m_pServeMeter->Clear();
        return true;

    case 3: {
        if (!player->m_unk196D || player->m_pServeMeter->m_unk22 || player->m_unk19C4 || player->m_unk19C5
            || player->m_unk19D5)
            return false;
        PostGameMessage(0x1003, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
        player->m_unk19D5 = 1;
        g_unk8260642F = 1;
        pongPlayer_ReadSpinButtons(player, true);
        const uint8_t isPending = 1;
        pongSync_SetByte(reinterpret_cast<pongSyncByte*>(&player->m_deferredCall), &isPending);
        player->m_unk19C4 = 1;
        player->m_unk19D4 = 1;
        if (IsPerson(player))
            pongPlayer_RememberStick(player);
        return false;
    }

    case 1:
    case 5:
    case 6: {
        if (player->m_unk19D8) {
            nop_8240E6D0("Player %d tried to swing, but swing input was locked out.\n", player->m_inputSlotIdx);
            return false;
        }
        const int32_t slot = player->m_inputSlotIdx;
        const int32_t controlMode = MatchSlots()->m_controlMode[slot];
        if (controlMode != 0 && !pongPlayer_5B60_gen(player)) {
            if (controlMode != 1)
                return false;
            if (!player->m_unk1950)
                SwingLogic(player)->CheckItzButtons(PlayerRecord(PlayerRecordIndex(slot)));
            if (SwingLogic(player)->m_isItzActivated)
                nop_8240E6D0("player %d: activated ITZ", player->m_inputSlotIdx);
        }
        pongPlayer_InitSwing(player);
        return false;
    }

    default:
        if (IsPerson(player) && !player->m_unk18B8 && !player->m_pOpponent->m_bSwingActive) {
            if (pongPlayer_ProcessSwingInput(player->m_pOpponent, 0.0f)) {
                PostGameMessage(0x380E, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
                nop_8240E6D0("\nPlayer %d started a junk swing\n", player->m_inputSlotIdx);
            }
        } else {
            nop_8240E6D0("Player %d tried to swing,  but the move mode was invalid.\n", player->m_inputSlotIdx);
            nop_8240E6D0("Move mode is %d.\n", player->m_playMode);
        }
        return false;
    }
}

/** The button to throw the ball up, for a person only. */
bool IsTossPressed(const pongPlayer* player) {
    return IsPerson(player) && CheckButtonPressed(&Controller(player)->m_pButtons[BUTTON_TOSS]);
}

/** The steps of a serve: from waiting (play mode 2) to the running meter (3), and back with the same button. */
void UpdateServeState(pongPlayer* player, bool startsMeter) {
    if (player->m_playMode == 3) {
        if (!IsTossPressed(player) || !player->m_unk196D)
            return;
        PostGameMessage(0x863, 0x40, 0, nullptr);
        PostGameMessage(0x380A, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
        pongPlayer_SetPlayMode(player, 2);
        player->m_pServeMeter->Clear();
        player->m_unk196D = 0;
    } else if (player->m_playMode == 2) {
        if (lbl_825C9A2C == 0 && FieldAt<int32_t>(lbl_8260639C, 0x0C) != 8)
            return;
        if (!startsMeter && !IsTossPressed(player))
            return;
        pongPlayer_SetPlayMode(player, 3);
        player->m_pServeMeter->Clear();
        if (lbl_825C9A2C == 1)
            pongTrainingHud_SetServeMeter(g_pTrainingHud, 0.0f);
        else
            SinglesNetworkClient_SetFloatContextProperty(g_pMatchHud, 0.0f);
        pongPlayer_InitServe(player);
        player->UpdateSwingTrajectory();
    }
}

/** Moves the player and takes over the stick. */
void UpdateStick(pongPlayer* player) {
    pongPlayer* const opponent = player->m_pOpponent;
    if (IsPerson(player)) {
        const ControllerRecord* const controller = Controller(player);
        const float x = ControllerRecord_GetStickValue(controller, STICK_X);
        player->m_swingStrengthX = x;
        const float y = ControllerRecord_GetStickValue(controller, STICK_Y);
        player->m_swingStrengthY = y;
        if (!FieldAt<uint8_t>(g_pMatchConfig, 5)) {
            player->m_swingStrengthX = -x;
            player->m_swingStrengthY = -y;
        }
    }

    if (player->CheckOpponentSwingApex()) {
        player->UpdateOpponentSwingTiming(player->m_swingStrengthX, player->m_swingStrengthY);
    } else {
        player->UpdateOpponentSwingTiming(0.0f, 0.0f);
        // Seen from the other side of the table the stick is the other way round.
        if (IsPerson(player)
            && MatchSlots()->m_side[player->m_inputSlotIdx] == static_cast<uint8_t>(pongPlayer_7CC0_g(g_pMatchConfig))) {
            player->m_swingStrengthX = -player->m_swingStrengthX;
            player->m_swingStrengthY = -player->m_swingStrengthY;
        }
    }

    if (IsPerson(player) && !opponent->m_pPlayerState->IsSwingTimerActive()) {
        float stick[2];
        pongPlayer_06A0_g(stick, player);
        g_swingStick[player->m_inputSlotIdx][0] = stick[0];
        g_swingStick[player->m_inputSlotIdx][1] = stick[1];
    }
}

}  // namespace

/**
 * pongPlayer_ProcessInput [2] @ 0x8218F958 | size: 0xD48 (was pongPlayer_vfn_2)
 *
 * One frame of input: moves the player, starts the serve meter, a serve or a
 * swing, and aims a running swing. A player of another machine only gets its
 * speed limits here. The play modes are 2 before a serve, 3 with the meter of
 * a serve, 4 in a serve, and 1, 5 and 6 in a rally.
 */
void pongPlayer_ProcessInput(pongPlayer* player) {
    constexpr int32_t kStatePaused = 10;  // the name is a guess from what is skipped
    const pongMatchSlots* const slots = MatchSlots();
    const bool isPolled = static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)) != 0;
    const int32_t shellState = FieldAt<int32_t>(g_pShell, 0x0C);
    if (shellState == kStatePaused
        && !(isPolled && (slots->m_controlMode[player->m_inputSlotIdx] == 2 || player->m_unk1988)))
        return;

    const bool isReady = FieldAt<uint8_t>(g_pMatchConfig, 4) && !(shellState == 9 ? player->m_unk1DE : 1);
    const bool isActive = isReady || player->m_unk1988;
    const bool canSwing = pongPlayer_5800_h(player) || player->CheckOpponentSwingApex();
    pongPlayer_UpdateCameraShot(player);

    if (MatchSlots()->m_controlMode[player->m_inputSlotIdx] == 2) {
        UpdateRemoteMover(player);
        return;
    }
    if (!canSwing && player->m_playMode != 4)
        player->UpdateOpponentSwingTiming(0.0f, 0.0f);
    if (!isActive)
        return;

    // The full meter is used by a button, or when the computer decides so.
    const int32_t controlMode = MatchSlots()->m_controlMode[player->m_inputSlotIdx];
    if (controlMode == 1) {
        if (Controller(player)->IsButtonDown(BUTTON_ITZ))
            SwingLogic(player)->m_unk45 = 1;
    } else if (controlMode == 0 || pongPlayer_5B60_gen(player)) {
        aiPlayer* const ai = static_cast<aiPlayer*>(player->m_pActionState);
        if (ai->m_unk710)
            SwingLogic(player)->m_unk45 = 1;
        ai->m_unk710 = 0;
    }

    if (player->m_unk19D4 && !player->m_pServeMeter->m_unk21)
        player->m_pServeMeter->Start();
    if (player->m_unk19C4 && player->m_unk19C5) {
        const uint8_t isPending = 0;
        player->m_unk19C4 = 0;
        pongSync_SetByte(reinterpret_cast<pongSyncByte*>(&player->m_deferredCall), &isPending);
        player->m_pServeMeter->Stop();
        player->m_pServeMeter->m_unk22 = 1;
    }

    const bool isPressed = pongPlayer_IsSwingPressed(player);
    bool startsMeter = false;
    if (isPressed) {
        startsMeter = HandleSwingButton(player);
    } else if ((player->m_playMode == 1 || player->m_playMode == 6) && IsPerson(player)
               && player->m_pOpponent->m_unk0C4 && player->m_pOpponent->m_pPlayerState->IsSwingSystemIdle()) {
        ControllerRecord* const controller = Controller(player);
        if (controller->IsButtonDown(BUTTON_UNK54))
            player->m_unk1DF = 1;
        else if (CheckButtonReleased(&controller->m_pButtons[BUTTON_UNK54]))
            player->m_unk1E0 = 1;
    }

    pongServeMeter* const meter = player->m_pServeMeter;
    if (meter->m_unk20 && !meter->m_isStopped && !isPressed)
        meter->m_unk22 = 0;

    UpdateStick(player);
    if (!player->m_pServeMeter->m_unk21 && !player->m_unk19C4)
        UpdateServeState(player, startsMeter);

    if (!pongPlayer_5800_h(player))
        return;
    if (!IsInServeMode(player) && player->m_pOpponent->m_pPlayerState->IsSwingTimerActive()) {
        if (player->m_unk19E1)
            pongPlayer_AimSwing(player);
        return;
    }
    if (player->m_playMode != 4 && !(ShotEntry(player->m_inputSlotIdx)->m_flags & 0x8000))
        player->UpdateSwingTrajectory();
}
