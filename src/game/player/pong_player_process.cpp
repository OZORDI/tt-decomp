/**
 * pong_player_process.cpp — What a player does with its input each frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * ProcessInput moves the player and starts serves and swings, for people and
 * for the computer. The functions around it prepare a serve or a swing, aim
 * it, and change the camera.
 */

#include "ai_player.hpp"
#include "../camera/match_camera.hpp"
#include "game/camera/inline_cinematics.hpp"
#include "game/camera/pong_camera.hpp"
#include "pong_player_internal.hpp"
#include "graphics/fx_reticle.hpp"

#include "../audio/pong_audio_manager.hpp"
#include "../match/match_score.hpp"
#include "../network/pong_net_game_access.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/pong_lerp_queue.hpp"
#include "ui/hud_match.hpp"
#include "game/data/gd_game_data.hpp"
#include "rage/sys_param.hpp"
#include "game/camera/match_camera.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/singles_match.hpp"

#include <cmath>

using namespace pongGuest;

extern sysParam g_forceSpectator;  // @ 0x825D1768
extern void*       g_pAudioManager;          // @ 0x82606410
extern void*       g_pCameraMgr;             // @ 0x8260641C
extern void*       g_pInlineCinematics;      // @ 0x82606424
uint8_t            g_isSwingTimingLogged = 0;  // @ 0x8260642E  log the time from the button press to the end of the swing
extern uint8_t     g_isServeMeterRunning;    // @ 0x8260642F
extern void*       g_pMatchHud;              // @ 0x82606610
extern void*       g_pTrainingHud;           // @ 0x82606614
extern float       g_cm_frameTime;           // @ 0x825CAEC0
extern float       g_swingStick[2][2];       // @ 0x82606960  stick of each player, X and Z
extern void*       g_pPongNet;               // @ 0x8271A328

extern int32_t ActiveCamera_GetShot(void* activeCamera);                         // @ 0x821E7D90  number of the camera shot
extern bool Vector2_ApplyDeadZone(const float* in, float* out);                   // @ 0x82199048
extern bool CheckButtonReleased(void* record);                                    // @ 0x821E0068  only on the frame a button comes up
extern "C" void pongPlayer_ForgetStick(pongPlayer* self, uint8_t enable);                  // @ 0x821962C0 (was pongPlayer_SetOpponentUnk86)
extern "C" bool pongPlayer_CanSwing(pongPlayer* self);                              // @ 0x82195800  whether the player may swing
extern "C" void* pongBlender_GetPlannedContact(pongPlayer* playerState);          // @ 0x820CE000 (was pongPlayer_E000_g)  gdBallPredictSample of the hit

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
    BUTTON_SOFT_SHOT   = 54,
    BUTTON_PARTIAL_ITZ = 55,
    BUTTON_TOSS        = 56,
    BUTTON_ITZ         = 57,
    STICK_X            = 30,
    STICK_Y            = 31,
};

bool IsPerson(const pongPlayer* player) {
    return MatchSlots()->m_controlModes[player->m_inputSlotIdx] == gdGameData::CONTROL_HUMAN;
}

ControllerRecord* Controller(const pongPlayer* player) {
    return PlayerRecord(PlayerRecordIndex(player->m_inputSlotIdx));
}

bool IsSpectating() {
    return g_gameLogicType == GAME_LOGIC_SPECTATOR || g_forceSpectator.IsSet();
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
    player->m_spinChargeLeft = 0.0f;
    player->m_spinChargeRight = 0.0f;
    player->m_spinChargeUp = 0.0f;
    player->m_spinChargeDown = 0.0f;
    player->m_isSpinUpPressed = 0;
    player->m_isSpinDownPressed = 0;
    player->m_isSpinLeftPressed = 0;
    player->m_isSpinRightPressed = 0;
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
    if (!player->m_isStickSwingEnabled || direction == 0 || !player->m_isSpinStickCentered)
        return false;
    player->m_isSpinStickCentered = 0;
    return true;
}

/**
 * pongPlayer_IsSwingPressed @ 0x8218EBA8 | size: 0xF4 (was io_EBA8)
 *
 * Whether the player wants to swing or serve: the computer's decision or the
 * buttons of a person.
 */
bool pongPlayer_IsSwingPressed(pongPlayer* player) {
    const gdGameData* const slots = MatchSlots();
    const bool isBlocked = g_pGameData->IsOnlineMatch() && slots->m_bSyncRunning;
    const int32_t controlMode = slots->m_controlModes[player->m_inputSlotIdx];
    if ((controlMode == gdGameData::CONTROL_CPU || player->m_isAutoServing || pongPlayer_IsInAIBattle(player))
            && controlMode != gdGameData::CONTROL_REMOTE)
        return static_cast<const aiPlayer*>(player->m_pActionState)->m_isSwingPressed;
    if (controlMode == gdGameData::CONTROL_HUMAN && player->m_isButtonSwingEnabled && !isBlocked)
        return pongPlayer_IsSwingButtonPressed(player);
    return false;
}

// ── Camera ───────────────────────────────────────────────────────────────

/** NextCameraShot @ 0x821E7F48 | size: 0xB0 (was pg_7F48_g). The next of the six shots that can be used here. */
int32_t NextCameraShot(int32_t shot) {
    const int32_t use = g_gameLogicType == GAME_LOGIC_TRAINING ? 1 : IsSpectating() ? 2 : 0;
    do {
        if (++shot == 6)
            shot = 0;
    } while (!g_cameraShotUses[shot][use]);
    return shot;
}

/** pongPlayer_CanChangeCamera @ 0x82195A70 | size: 0xF0 (was pg_5A70_g) */
bool pongPlayer_CanChangeCamera(const pongPlayer* player) {
    const bool isSpectating = IsSpectating();
    const bool isRunning = static_cast<const pongInlineCinematics*>(g_pInlineCinematics)->IsRunning();
    const bool isOver = static_cast<const MatchScore*>(g_pMatchData)->IsMatchOver();
    return !(isOver || isRunning || isSpectating || player->m_playMode == PLAY_MODE_RESTING
             || player->m_playMode == PLAY_MODE_WAITING
             || player->m_playMode == PLAY_MODE_EMOTE);
}

/**
 * pongPlayer_IsCameraChangePressed @ 0x82195918 | size: 0x154 (was pg_5918_fw)
 *
 * With two people the camera can only be changed before a serve.
 */
bool pongPlayer_IsCameraChangePressed(const pongPlayer* player) {
    const bool isSpectating = IsSpectating();
    const gdGameData* const slots = MatchSlots();
    const int32_t people = (slots->m_controlModes[1] == gdGameData::CONTROL_HUMAN)
        + (slots->m_controlModes[0] == gdGameData::CONTROL_HUMAN);
    const bool isPressed = (people == 0 || IsPerson(player))
                        && CheckButtonPressed(&Controller(player)->m_pButtons[BUTTON_CAMERA]);
    const bool isAllowed = !isSpectating && (people <= 1 || player->m_playMode == PLAY_MODE_SERVE);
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

    const gdGameData* const slots = MatchSlots();
    const bool isOnePerson = (slots->m_controlModes[1] == gdGameData::CONTROL_HUMAN)
        + (slots->m_controlModes[0] == gdGameData::CONTROL_HUMAN) == 1;
    int32_t shot = ActiveCamera_GetShot(g_pActiveCamera);
    gdOptionsValues& options = g_pOptionsData->m_values;
    int32_t& option = isOnePerson ? options.m_singlePlayerCamera : options.m_multiPlayerCamera;
    const int32_t setting = option;

    bool isPlayerShot = IsPlayerShot(shot);
    if (shot == 2) {
        if (setting == 0)
            static_cast<const ActiveCamera*>(g_pActiveCamera)->SelectShot(0);
    } else if (shot == 0 && setting == 1) {
        static_cast<const ActiveCamera*>(g_pActiveCamera)->SelectShot(2);
    }

    if (pongPlayer_IsCameraChangePressed(player)) {
        shot = NextCameraShot(shot);
        static_cast<const ActiveCamera*>(g_pActiveCamera)->SelectShot(shot);
        static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pMatchCamera->m_swingTilt.LoadValues();
        pongAudioManager* const audio = static_cast<pongAudioManager*>(g_pAudioManager);
        audio->Play2dSound("HUD:CAMERA_CHANGE", ReadGuestPtr<rage::audControlGroup>(audio, 0x38), 0, 1.0f, 0.0f);
        isPlayerShot = IsPlayerShot(shot);
    }

    if (!isPlayerShot)
        return;
    const int32_t current = ActiveCamera_GetShot(g_pActiveCamera);
    if (current == 0 && setting == 1)
        option = 0;
    else if (current == 2 && setting == 0)
        option = 1;
}

// ── Start of a serve or a swing ──────────────────────────────────────────

/**
 * pongPlayer_SetupServe @ 0x82192F00 | size: 0x108
 *
 * Prepares the shot entry for a serve. The spin of the shot before is only
 * kept for a soft one.
 */
void pongPlayer_SetupServe(pongPlayer* player) {
    rage_DebugLog("pongPlayer::SetupServe %s", pongnet::FormatCurrentTime());
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    if (shot->m_swingType != 3)
        shot->m_spinAxis = vec3{};

    static_cast<pongSwingTracker*>(player->m_pSwingTracker)->FinalizeServeSetup();
    player->m_pServeMeter->m_isWaitingForRelease = 0;
    CallVirtual<void>(player, 9);

    plrSwingLogic* const logic = SwingLogic(player);
    logic->m_isItzActivated = 0;
    logic->m_isSoftShot = 0;
    shot->m_swingType = logic->TakeSwingType(player->m_inputSlotIdx);
    shot->UpdateGravity(MatchSlots()->m_gamePace[player->m_inputSlotIdx]);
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
    player->m_pServeMeter->m_isWaitingForRelease = 0;
    player->m_swingFlags = 0;
    pongPlayer_ReadSpinButtons(player, (shot->m_flags & pongBallHitData::kFlagServe) != 0);

    pongServeMeter* const meter = player->m_pServeMeter;
    meter->m_isIdle = 1;
    meter->m_isUpdated = 0;
    ClearSpinButtons(player);
    const float force = meter->m_stoppedValue;
    shot->m_serveMeterValue = force;
    shot->m_swingType = 1;
    shot->m_flags = 0;
    shot->m_hitForce = ClampToRange(force, 0.2f, 1.0f);  // @ 0x825C8084
    StampShot(shot);

    ClearSpinPush(player);
    player->m_isSpinBlocked = 0;
    player->m_isOTTZone = 0;
    shot->m_isAimPushed = 0;
    player->m_serveDelay = 0.0f;
    player->m_serveSpinFactor = 0.0f;
    pongPlayer_SetupServe(player);
}

/** pongPlayer_InitSwing @ 0x82190780 | size: 0x208 (was pongPlayer_0780_g) */
void pongPlayer_InitSwing(pongPlayer* player) {
    rage_DebugLog("Called Init Swing for Player %d", player->m_inputSlotIdx);
    alignas(16) vec3 noKick;  // the fourth component is not set
    noKick.x = 0.0f;
    noKick.y = 0.0f;
    noKick.z = 0.0f;
    player->m_swingFlags = 0;

    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    shot->Unlock();
    static_cast<pongSwingTracker*>(player->m_pSwingTracker)->FinalizeServeSetup();
    player->m_pServeMeter->m_isWaitingForRelease = 0;

    shot->m_flags &= 0xFF;
    shot->m_tableTargetKick = noKick;
    shot->m_rallyCount = static_cast<uint16_t>(static_cast<const MatchScore*>(g_pMatchData)->m_rallyCount);
    StampShot(shot);
    player->m_firstTargetX = shot->m_tableTargetPos[0];
    player->m_firstTargetY = shot->m_tableTargetPos[1];

    pongSwingTracker* const tracker = static_cast<pongSwingTracker*>(player->m_pSwingTracker);
    tracker->m_gridB.m_column = 1;
    tracker->m_gridB.m_row = 1;
    tracker->m_gridA.m_column = 1;
    tracker->m_gridA.m_row = 1;

    ClearSpinPush(player);
    ClearSpinButtons(player);
    player->m_isSpinBlocked = 0;
    player->m_isAimingSwing = 0;
    player->m_isOTTZone = 0;
    shot->m_isAimPushed = 0;
    CallVirtual<void>(player, 9);
    shot->m_swingType = SwingLogic(player)->TakeSwingType(player->m_inputSlotIdx);
    shot->UpdateGravity(MatchSlots()->m_gamePace[player->m_inputSlotIdx]);

    // How far the ball flies: 0 up to a squared distance of 7, 1 at 22.
    const float x = shot->m_worldTargetPos.x - shot->m_ballPos.x;
    const float y = shot->m_worldTargetPos.y - shot->m_ballPos.y;
    const float z = shot->m_worldTargetPos.z - shot->m_ballPos.z;
    float beyond = x * x + y * y + z * z - 7.0f;  // @ 0x825C7598
    if (beyond < 0.0f)
        beyond = 0.0f;
    shot->m_distanceFactor = beyond * 0.06666667f;  // @ 0x82079E7C

    pongPlayer_ReadSpinButtons(player, false);
    player->m_isSwingInputLocked = 1;
    player->m_isChoosingSwingType = 1;
    rage_DebugLog("Locked Out swing Input for player %d.", player->m_inputSlotIdx);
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
void pongPlayer_SetSwingFlags(uint32_t* flags, bool isTracked, bool isSoft, uint8_t isUpPressed, uint8_t isDownPressed,
                              uint8_t isLeftPressed, uint8_t isRightPressed) {
    *flags = 0x01;
    if (isTracked)
        *flags |= 0x02;
    if (isSoft)
        *flags |= 0x04;
    if (isUpPressed)
        *flags |= 0x08;
    if (isDownPressed)
        *flags |= 0x10;
    if (isLeftPressed)
        *flags |= 0x20;
    if (isRightPressed)
        *flags |= 0x40;
}

/**
 * pongPlayer_SetupSwing @ 0x82190D38 | size: 0x1A0 (was game_0D38)
 *
 * The kind of swing is known: the swing itself can start in the next update.
 * Without meter the strong kinds become the ordinary ones.
 */
void pongPlayer_SetupSwing(pongPlayer* player) {
    rage_DebugLog("Called Setup Swing for Player %d", player->m_inputSlotIdx);
    player->m_isChoosingSwingType = 0;
    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    if (shot->m_swingType != 3)
        shot->m_spinAxis = vec3{};

    plrSwingLogic* const logic = SwingLogic(player);
    const bool isTracked = MatchSlots()->m_onFire[player->m_inputSlotIdx][player->m_focusLevel].m_isSet
                        && shot->m_swingType != 3;
    if (isTracked) {
        shot->m_swingType = 9;
        logic->m_isItzActivated = 1;
    } else if (shot->m_swingType >= 8 && player->m_focusMeter * 0.001f <= 0.0f) {
        logic->m_isItzActivated = 0;
        shot->m_swingType = shot->m_swingType == 11 ? 6 : 5;
    }
    pongPlayer_SetSwingFlags(&player->m_swingFlags, isTracked, shot->m_swingType == 3, player->m_isSpinUpPressed,
                             player->m_isSpinDownPressed, player->m_isSpinLeftPressed, player->m_isSpinRightPressed);
    player->m_isSwingPending = 1;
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

    const int32_t controlMode = MatchSlots()->m_controlModes[player->m_inputSlotIdx];
    if (controlMode == gdGameData::CONTROL_HUMAN && !pongPlayer_IsInAIBattle(player)) {
        const float strength = pongPlayer_GetSpinStickStrength(player);
        const ControllerRecord* const controller = Controller(player);
        const float now = FieldAt<float>(g_pongMatchTiming, 0x30);
        if (player->m_swingTypeStartTime <= 0.0f) {
            if (strength <= 0.0f && !controller->IsButtonDown(BUTTON_SOFT_SHOT) && !controller->IsButtonDown(BUTTON_PARTIAL_ITZ)) {
                shot->m_swingType = 5;
                pongPlayer_SetupSwing(player);
                return;
            }
            if (controller->IsButtonDown(BUTTON_SOFT_SHOT)) {
                player->m_swingTypeStartTime = now;
                shot->m_swingType = 3;
            } else if (controller->IsButtonDown(BUTTON_PARTIAL_ITZ)) {
                player->m_swingTypeStartTime = now;
                shot->m_swingType = 9;
                shot->m_isFocusShot = 1;
                SwingLogic(player)->m_isItzActivated = 1;
                pongPlayer_SetupSwing(player);
                return;
            } else if (strength > 0.0f) {
                player->m_isSpinStickUsed = 1;
                player->m_swingTypeStartTime = now;
            }
        }
        if (strength > player->m_maxSpinStick)
            player->m_maxSpinStick = strength;

        if (now - player->m_swingTypeStartTime > g_cm_frameTime * kWait) {
            player->m_swingTypeStartTime = 0.0f;
            if (ShotHeader(player->m_inputSlotIdx)->m_allowsSoftShot) {
                if (!player->m_isSpinStickUsed) {
                    shot->m_swingType = 3;
                    shot->m_hitForce = ClampToRange(shot->m_hitForce + kForceUp, 0.0f, kMaxForce);
                } else if (strength >= 0.0f && strength < 0.5f) {
                    shot->m_swingType = 3;
                    shot->m_hitForce = ClampToRange(player->m_maxSpinStick * 0.5f, 0.5f, kMaxForce);
                }
            }
            pongPlayer_SetupSwing(player);
        } else if (!player->m_isSpinStickUsed) {
            shot->m_hitForce = ClampToRange(shot->m_hitForce + kForceUp, 0.0f, kMaxForce);
        }
        return;
    }

    if (controlMode != gdGameData::CONTROL_CPU && !pongPlayer_IsInAIBattle(player))
        return;
    if (type == 3) {
        const float now = FieldAt<float>(g_pongMatchTiming, 0x30);
        if (player->m_swingTypeStartTime == 0.0f) {
            player->m_swingTypeStartTime = now;
            return;
        }
        if (!(now - player->m_swingTypeStartTime > g_cm_frameTime * kWait))
            return;
        player->m_swingTypeStartTime = 0.0f;
        shot->m_hitForce = static_cast<const aiPlayer*>(player->m_pActionState)->m_softShotForce;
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
        const gdBallPredictSample* const hit = static_cast<const gdBallPredictSample*>(
            pongBlender_GetPlannedContact(player->m_creature->m_blender));
        if (hit) {
            const bool isValid = FieldAt<uint8_t>(hit, 0x0A) && !FieldAt<uint8_t>(hit, 0x08);
            if (isValid && player->CanHitBall()) {
                shot->m_hitElapsedTime = hit->m_time;
                shot->m_ballPos = hit->m_position;
            }
            shot->m_flags |= 0x4000;
        }
    }

    const bool isSoft = shot->m_swingType == 3;
    if (player->m_pReticle)
        player->m_pReticle->m_usesGridA = isSoft ? 1 : 0;
    pongPlayer_ReadSpinButtons(player, (shot->m_flags & pongBallHitData::kFlagServe) != 0);

    pongSwingTracker* const tracker = static_cast<pongSwingTracker*>(player->m_pSwingTracker);
    const gdGameData* const slots = MatchSlots();
    tracker->UpdateAim(player->m_swingStrengthX, player->m_swingStrengthY, GuestPtr<void>(player->m_pBall),
                       FieldAt<float>(stats, 0x9C), player->m_playMode == PLAY_MODE_WAITING, slots->m_bFarSide[player->m_inputSlotIdx], isSoft);
    tracker->ApplyAim(&FieldAt<float>(MatchSlots()->GetPlayerMatrix(player->m_inputSlotIdx), 0x30));

    if (FieldAt<int32_t>(player->m_pMessageHandler, 0x60) == 1 || !player->CanHitBall()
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
    PostGameMessage(msgNet::kSwingCharged, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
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
    const pongBlender* const blender = player->m_creature->m_blender;
    const bool isSwinging = isServe ? blender->IsServing() : blender->IsSwinging();
    if (!player->m_isStickRemembered)
        return;

    if (isServe ? !player->m_pServeMeter->m_isStopped
                : player->m_playMode == PLAY_MODE_RALLY || player->m_playMode == 6) {
        player->m_rememberedStickX = direction(STICK_X);
        player->m_rememberedStickY = direction(STICK_Y);
        player->m_isStickReleasable = 1;
        return;
    }
    if (!player->m_isStickReleasable)
        return;

    float standingTime = 0.0f;
    if (!IsInServeMode(player) && !isSwinging) {
        player->m_creature->m_mover->m_flags |= 1;
        if (player->m_standingStartTime == 0.0f)
            player->m_standingStartTime = FieldAt<float>(g_pongMatchTiming, 0x30);
        else
            standingTime = FieldAt<float>(g_pongMatchTiming, 0x30) - player->m_standingStartTime;
    }
    const float x = direction(STICK_X);
    const float y = direction(STICK_Y);
    if (player->m_rememberedStickX != x || player->m_rememberedStickY != y || standingTime > player->m_stickHoldTime)
        pongPlayer_ForgetStick(player, 1);
}

// ── Every frame ──────────────────────────────────────────────────────────

namespace {

/** Keeps the speed limits of a player of another machine, who is moved by the network code. */
void UpdateRemoteMover(pongPlayer* player) {
    pongMover* const mover = player->m_creature->m_mover;
    player->m_swingStrengthX = 0.0f;
    player->m_swingStrengthY = 0.0f;
    const float topSpeed = pongPlayer_GetTopSpeed(player);
    mover->m_topSpeed = topSpeed;
    mover->m_topSpeedSquared = topSpeed * topSpeed;
    const void* const settings = ReadGuestPtr<void>(g_pPongNet, 0x04);
    const float limit = FieldAt<float>(settings, IsInServeMode(player) ? 0x15C : 0x158);
    mover->m_arrivalRadius = limit;
    mover->m_arrivalRadiusSquared = limit * limit;
}

/** The swing button was pressed. Returns true when the meter for a serve is to start. */
bool HandleSwingButton(pongPlayer* player) {
    if (g_isSwingTimingLogged) {
        player->m_buttonPressTime = FieldAt<float>(g_pongMatchTiming, 0x30);
        rage_DebugLog("Player ID %d just pressed the swing button at time %f sec", player->m_inputSlotIdx,
                      static_cast<double>(FieldAt<float>(g_pongMatchTiming, 0x30)));
    }

    switch (player->m_playMode) {
    case 2:
        if (player->m_pServeMeter->m_isWaitingForRelease)
            return false;
        player->m_pServeMeter->Clear();
        return true;

    case 3: {
        if (!player->m_isServeReady || player->m_pServeMeter->m_isWaitingForRelease || player->m_isServeCharging || player->m_isServeSpinReleased
            || player->m_isServeButtonUsed)
            return false;
        PostGameMessage(msgPlyr::kServeChargeStart, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
        player->m_isServeButtonUsed = 1;
        g_isServeMeterRunning = 1;
        pongPlayer_ReadSpinButtons(player, true);
        const uint8_t isPending = 1;
        pongSync_SetByte(reinterpret_cast<gdGameData::NotifiedFlag*>(&player->m_isServeStarted), &isPending);
        player->m_isServeCharging = 1;
        player->m_isServeMeterWanted = 1;
        if (IsPerson(player))
            pongPlayer_RememberStick(player);
        return false;
    }

    case 1:
    case 5:
    case 6: {
        if (player->m_isSwingInputLocked) {
            rage_DebugLog("Player %d tried to swing, but swing input was locked out.\n", player->m_inputSlotIdx);
            return false;
        }
        const int32_t slot = player->m_inputSlotIdx;
        const int32_t controlMode = MatchSlots()->m_controlModes[slot];
        if (controlMode != gdGameData::CONTROL_CPU && !pongPlayer_IsInAIBattle(player)) {
            if (controlMode != gdGameData::CONTROL_HUMAN)
                return false;
            if (!player->m_ignoresItzButtons)
                SwingLogic(player)->CheckItzButtons(PlayerRecord(PlayerRecordIndex(slot)));
            if (SwingLogic(player)->m_isItzActivated)
                rage_DebugLog("player %d: activated ITZ", player->m_inputSlotIdx);
        }
        pongPlayer_InitSwing(player);
        return false;
    }

    default:
        if (IsPerson(player) && !player->m_hasQueuedSwing && !player->m_creature->m_isSwingQueued) {
            if (player->m_creature->StartJunkSwing(0.0f)) {
                PostGameMessage(msgNet::kJunkSwingStarted, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
                rage_DebugLog("\nPlayer %d started a junk swing\n", player->m_inputSlotIdx);
            }
        } else {
            rage_DebugLog("Player %d tried to swing,  but the move mode was invalid.\n", player->m_inputSlotIdx);
            rage_DebugLog("Move mode is %d.\n", player->m_playMode);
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
    if (player->m_playMode == PLAY_MODE_RESTING) {
        if (!IsTossPressed(player) || !player->m_isServeReady)
            return;
        PostGameMessage(msgGame::kStopServeMeter, 0x40, 0, nullptr);
        PostGameMessage(msgNet::kServeAbort, PlayerMessageFlags(player->m_inputSlotIdx), 0, nullptr);
        pongPlayer_SetPlayMode(player, PLAY_MODE_SERVE);
        player->m_pServeMeter->Clear();
        player->m_isServeReady = 0;
    } else if (player->m_playMode == PLAY_MODE_SERVE) {
        if (g_gameLogicType == GAME_LOGIC_MATCH && g_pGameLogic->m_currentState != gmLogicSinglesMatch::kPreServe)
            return;
        if (!startsMeter && !IsTossPressed(player))
            return;
        pongPlayer_SetPlayMode(player, PLAY_MODE_RESTING);
        player->m_pServeMeter->Clear();
        if (g_gameLogicType == GAME_LOGIC_TRAINING)
            pongTrainingHud_SetServeMeter(g_pTrainingHud, 0.0f);
        else
            static_cast<hudHUD*>(g_pMatchHud)->SetServe(0.0f);
        pongPlayer_InitServe(player);
        player->UpdateSwingTracker();
    }
}

/** Moves the player and takes over the stick. */
void UpdateStick(pongPlayer* player) {
    pongCreature* const creature = player->m_creature;
    if (IsPerson(player)) {
        const ControllerRecord* const controller = Controller(player);
        const float x = ControllerRecord_GetStickValue(controller, STICK_X);
        player->m_swingStrengthX = x;
        const float y = ControllerRecord_GetStickValue(controller, STICK_Y);
        player->m_swingStrengthY = y;
        if (!static_cast<const ActiveCamera*>(g_pActiveCamera)->m_isCameraPosZ) {
            player->m_swingStrengthX = -x;
            player->m_swingStrengthY = -y;
        }
    }

    if (player->CanWalk()) {
        player->SetMoveInput(player->m_swingStrengthX, player->m_swingStrengthY);
    } else {
        player->SetMoveInput(0.0f, 0.0f);
        // Seen from the other side of the table the stick is the other way round.
        if (IsPerson(player)
            && MatchSlots()->m_bFarSide[player->m_inputSlotIdx] == static_cast<uint8_t>(ActiveCamera_IsFirstShotSet(g_pActiveCamera))) {
            player->m_swingStrengthX = -player->m_swingStrengthX;
            player->m_swingStrengthY = -player->m_swingStrengthY;
        }
    }

    if (IsPerson(player) && !creature->m_blender->IsSwinging()) {
        float stick[2];
        pongPlayer_GetStickVector(stick, player);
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
    const gdGameData* const slots = MatchSlots();
    const bool isPolled = g_pGameData->IsOnlineMatch();
    const int32_t shellState = FieldAt<int32_t>(g_pShell, 0x0C);
    if (shellState == kStatePaused
        && !(isPolled && (slots->m_controlModes[player->m_inputSlotIdx] == gdGameData::CONTROL_REMOTE
                          || player->m_isAutoServing)))
        return;

    const bool isReady = static_cast<const ActiveCamera*>(g_pActiveCamera)->m_isValid && !(shellState == 9 ? player->m_isInSwPInit : 1);
    const bool isActive = isReady || player->m_isAutoServing;
    const bool canSwing = pongPlayer_CanSwing(player) || player->CanWalk();
    pongPlayer_UpdateCameraShot(player);

    if (MatchSlots()->m_controlModes[player->m_inputSlotIdx] == gdGameData::CONTROL_REMOTE) {
        UpdateRemoteMover(player);
        return;
    }
    if (!canSwing && player->m_playMode != PLAY_MODE_WAITING)
        player->SetMoveInput(0.0f, 0.0f);
    if (!isActive)
        return;

    // The full meter is used by a button, or when the computer decides so.
    const int32_t controlMode = MatchSlots()->m_controlModes[player->m_inputSlotIdx];
    if (controlMode == gdGameData::CONTROL_HUMAN) {
        if (Controller(player)->IsButtonDown(BUTTON_ITZ))
            SwingLogic(player)->m_isOnFireWanted = 1;
    } else if (controlMode == gdGameData::CONTROL_CPU || pongPlayer_IsInAIBattle(player)) {
        aiPlayer* const ai = static_cast<aiPlayer*>(player->m_pActionState);
        if (ai->m_wantsOnFire)
            SwingLogic(player)->m_isOnFireWanted = 1;
        ai->m_wantsOnFire = 0;
    }

    if (player->m_isServeMeterWanted && !player->m_pServeMeter->m_isStarted)
        player->m_pServeMeter->Start();
    if (player->m_isServeCharging && player->m_isServeSpinReleased) {
        const uint8_t isPending = 0;
        player->m_isServeCharging = 0;
        pongSync_SetByte(reinterpret_cast<gdGameData::NotifiedFlag*>(&player->m_isServeStarted), &isPending);
        player->m_pServeMeter->Stop();
        player->m_pServeMeter->m_isWaitingForRelease = 1;
    }

    const bool isPressed = pongPlayer_IsSwingPressed(player);
    bool startsMeter = false;
    if (isPressed) {
        startsMeter = HandleSwingButton(player);
    } else if ((player->m_playMode == PLAY_MODE_RALLY || player->m_playMode == 6) && IsPerson(player)
               && player->m_creature->m_isInRally && player->m_creature->m_blender->IsSwingSystemIdle()) {
        ControllerRecord* const controller = Controller(player);
        if (controller->IsButtonDown(BUTTON_SOFT_SHOT))
            player->m_isSoftShotPressed = 1;
        else if (CheckButtonReleased(&controller->m_pButtons[BUTTON_SOFT_SHOT]))
            player->m_isSoftShotReleased = 1;
    }

    pongServeMeter* const meter = player->m_pServeMeter;
    if (meter->m_isUpdated && !meter->m_isStopped && !isPressed)
        meter->m_isWaitingForRelease = 0;

    UpdateStick(player);
    if (!player->m_pServeMeter->m_isStarted && !player->m_isServeCharging)
        UpdateServeState(player, startsMeter);

    if (!pongPlayer_CanSwing(player))
        return;
    if (!IsInServeMode(player) && player->m_creature->m_blender->IsSwinging()) {
        if (player->m_isAimingSwing)
            pongPlayer_AimSwing(player);
        return;
    }
    if (player->m_playMode != PLAY_MODE_WAITING && !(ShotEntry(player->m_inputSlotIdx)->m_flags & 0x8000))
        player->UpdateSwingTracker();
}
