/**
 * pong_player_messages.cpp — How a player reacts to the messages of the match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ai_player.hpp"
#include "anim/clip_player.hpp"
#include "anim/pcr_swing.hpp"
#include "game/ball/pong_paddle.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/data/gd_unlock_mgr.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_remote_player.hpp"
#include "pong_hit_timing.hpp"
#include "pong_player_internal.hpp"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/fx_reticle.hpp"

#include "anim/pcr_face_anim_blender.hpp"
#include "game/camera/replay_data.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/match/match_score.hpp"
#include "game/match/pong_context.hpp"
#include "game/pong_lerp_queue.hpp"
#include "game/data/gd_char_emotion.hpp"
#include "game/data/gd_game_data.hpp"
#include "rage/sys_param.hpp"
#include "game/data/player_slots.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/camera/match_camera.hpp"
#include "game/creature/pong_creature.hpp"

#include <cmath>

using namespace pongGuest;

extern int32_t g_currentInputSlot;            // @ 0x82606578  slot of the player who hit the ball last
extern uint8_t g_useDebugRestMatrix;          // @ 0x82606327
extern void*   g_pCameraMgr;                  // @ 0x8260641C
extern float   g_gameTime;                    // @ 0x825CAECC  seconds
extern sysParam g_optionNoPlayerDraw;  // @ 0x825C9F28
static sysParam g_optionServeMeter("servemeter");  // @ 0x825CAF54

extern "C" int Message_GetPlayerID(void* message, uint32_t reportError);                    // @ 0x8225E408 (was SinglesNetworkClient_GetPlayerID_E408)
extern "C" void pongPlayer_ForgetStick(pongPlayer* self, uint8_t enable);              // @ 0x821962C0 (was pongPlayer_SetOpponentUnk86)
extern bool  pcrFaceAnimBlender_StartPostPoint(void* playerState);           // @ 0x820CC490
extern void  pongPlayer_EnterServeMode(pongPlayer* player);                  // @ 0x82192668
extern void  pongCreature_RequestTeleport(pongCreature* creature, const char* caller, const float* matrix, bool resetSimulated,
                                          bool immediate, bool skipInstance);         // @ 0x820C7CE8

namespace {

constexpr float kPriceOf824       = 180.0f;  // @ 0x825C8130
constexpr float kPriceOfLostPoint = 170.0f;  // @ 0x825C8134

/** Whether the player belongs to another machine. */
bool IsRemote(const pongPlayer* player) {
    return player->m_pMessageHandler->IsActive();
}

bool IsServe(int32_t slot) {
    return (ShotEntry(slot)->m_flags & pongBallHitData::kFlagServe) != 0;
}

bool IsAbout(const pongMessage* message, const pongPlayer* player) {
    return Message_GetPlayerID(const_cast<pongMessage*>(message), 1) == player->m_inputSlotIdx;
}

int32_t IntArgument(const pongMessage* message) {
    int32_t value = 0;
    Message_ReadArguments(message, "i", &value);
    return value;
}

/** Shows or hides the body and its shadow. */
void SetVisible(pongPlayer* player, bool isVisible) {
    pongCreature* const creature = player->m_creature;
    creature->m_isVisible = isVisible;
    if (g_optionNoPlayerDraw.IsSet())
        creature->m_isVisible = 0;
    static_cast<pongPaddle*>(player->m_pPaddle)->m_isVisible = isVisible;
}

/** Puts the body to where its physics instance is. */
void PlaceAtInstance(pongPlayer* player) {
    pongCreature* const creature = player->m_creature;
    pongCreature_RequestTeleport(creature, "pongPlayer::Process", creature->m_instance->Matrix(), true,
                                 true, false);
}

// ── Start of a match, a game or a point ─────────────────────────────────────

/** `server` is the slot of the player who serves. */
void HandleNewPoint(pongPlayer* player, int32_t server) {
    pongPlayer_Reset(player, false);
    if (player->m_inputSlotIdx == server)
        pongPlayer_EnterServeMode(player);
    else
        player->WalkToRestPosition();
    if (IsRemote(player)) {
        player->m_pMessageHandler->m_isMoveEnabled = true;
        player->m_pMessageHandler->RemoveMarker();
    }
    PlaceAtInstance(player);
}

/** The meter and the intensities start again. */
void HandleMeterReset(pongPlayer* player) {
    const uint8_t wasTracking = player->m_bNetDirtyEnabled;
    player->m_bNetDirtyEnabled = 0;
    SwingLogic(player)->Reset();
    player->m_bNetDirtyEnabled = wasTracking;

    player->m_intensity = 0.0f;
    player->m_settledIntensity = 0.0f;
    player->m_isIntensityRising = 0;
    player->m_isIntensityFalling = 0;
    player->m_intensityGhost = 0.33f;  // @ 0x825C76F4
    player->m_targetIntensity = 0.33f;
    g_pGameData->ResetOnFire(player->m_inputSlotIdx);
    g_useDebugRestMatrix = 0;
}

void HandleMatchStart(pongPlayer* player) {
    pongPlayer_Reset(player, false);
    if (IsRemote(player))
        player->m_pMessageHandler->m_isMoveEnabled = false;

    gdGameData* const slots = MatchSlots();
    if (!g_pGameData->IsOnlineMatch() && slots->m_trainingType <= 0
        && slots->m_gameType == 1 && g_cheatStates[CHEAT_AI_BATTLE].m_bEntered) {
        if (slots->m_controlModes[player->m_inputSlotIdx] == gdGameData::CONTROL_HUMAN)
            slots->m_bAIBattle = 1;
    } else {
        slots->m_bAIBattle = 0;
    }
}

void HandleTimingReset(pongPlayer* player) {
    pongPlayer_Reset(player, false);
    if (!g_pGameData->IsOnlineMatch())
        return;
    pongHitTiming* const timing = HitTiming(player);
    if (IsRemote(player)) {
        timing->ResetReceived();
    } else if (timing->m_estimates.m_average.GetCount() != 0) {
        timing->m_estimates.Reset();
        timing->m_correctedEstimates.Reset();
    }
}

/** Only the first player is shown at first. */
void HandleEntrance(pongPlayer* player) {
    player->m_isPointOver = 0;
    if (player->m_inputSlotIdx == 0) {
        pongPlayer_Reset(player, false);
        player->WalkToRestPosition();
        SetVisible(player, true);
        PlaceAtInstance(player);
        if (!MatchSlots()->m_bFarSide[player->m_inputSlotIdx])
            player->ResetServePosition();
    } else {
        SetVisible(player, false);
        if (MatchSlots()->m_bFarSide[player->m_inputSlotIdx])
            player->ResetServePosition();
    }
    player->m_isInSwPInit = 1;
}

/** The replay goes to the time of its last entry. */
void HandleReplayStart(pongPlayer* player) {
    gdReplayMgr* const replay = g_pReplayMgr;
    if (replay->m_state != gdReplayMgr::kPlaying)
        return;
    const int segmentCount = replay->GetSegmentCount();
    if (replay->m_ball.m_ring.m_count >= 2) {
        // As in the original, there has to be a segment.
        const float last = (*replay->m_pSegments)[segmentCount - 1].m_start;
        const float first = replay->GetStartTime();
        const float time = last - first >= 0.0f ? last : first;
        replay->m_time = time;
        replay->m_previousTime = time;
    }
    player->m_creature->ReplayStarting(true);
}

// ── A rally ─────────────────────────────────────────────────────────────────

void HandleOwnHit(pongPlayer* player) {
    pongPlayer_HitBall(player);
    pongPlayer_SetPlayMode(player, PLAY_MODE_AFTER_HIT);
    player->m_pSwingTracker->StopVibration();
    player->m_isPointOver = 0;
    player->m_isSwingInputLocked = 0;
    player->m_isChoosingSwingType = 0;
    rage_DebugLog("Unlocked swing Input for player %d because he hit the ball", player->m_inputSlotIdx);
    player->m_hasHitInSwing = 1;

    const int32_t slot = g_currentInputSlot;
    if (!IsServe(slot))
        return;
    if (g_pBallPredictManager->GetCorrectedPath()->FindFirstNetHit(0) >= 0)
        ShotEntry(slot)->m_isNetHit = 1;
    player->m_isAutoServing = 0;
}

float Above(float value) { return value > 0.0f ? value : 0.0f; }
float Below(float value) { return value < 0.0f ? -value : 0.0f; }

/** The ball comes: the computer looks at its spin, and the next swing may be made. */
void HandleOpponentHit(pongPlayer* player) {
    if (IsComputerControlled(player)) {
        aiPlayer* const ai = player->m_pActionState;
        if (!IsServe(player->m_inputSlotIdx))
            ai->m_hasOpponentHit = 1;
        const pongPlayer* const opponent = reinterpret_cast<pongPlayer*>(plrPlayerMgr::GetPlayer(player->m_inputSlotIdx == 0 ? 1 : 0));
        const vec3& spin = ShotEntry(opponent->m_inputSlotIdx)->m_spinAxis;
        const float right = Above(spin.x), left = Below(spin.x);
        const float up = Above(spin.y), down = Below(spin.y);
        ai->m_incomingSpin[0] = std::fabs(left) > std::fabs(right) ? left * -1.0f : right;
        ai->m_incomingSpin[1] = std::fabs(up) > std::fabs(down) ? up : down * -1.0f;
        ai->m_incomingSpin[2] = 0.0f;
    }
    pongPlayer_SetPlayMode(player, PLAY_MODE_RALLY);
    if (MatchSlots()->m_controlModes[player->m_inputSlotIdx] == gdGameData::CONTROL_HUMAN)
        pongPlayer_ForgetStick(player, 0);
    player->m_isPointOver = 0;
}

/** Bright trails behind the racket for the strong swings. */
void HandleSwingStart(pongPlayer* player) {
    const int32_t type = ShotEntry(player->m_inputSlotIdx)->m_swingType;
    player->m_trailSwingType = static_cast<uint32_t>(type);
    float lengthScale = 1.0f;
    float alpha = 1.0f;
    if (type == 8) {
        lengthScale = 0.8f;
        alpha = 0.4f;  // @ 0x825C9A40
    } else if (type != 9 && type != 10) {
        return;
    }
    for (fxTrail* trail : player->m_pTrails) {
        if (!trail)
            continue;
        trail->Reset();
        trail->m_lengthScale = lengthScale;
        trail->m_alpha       = alpha;
    }
}

/** The clip of the serve started: tells when it meets the ball. */
void HandleServeClip(pongPlayer* player) {
    const pongBlender* const blender = player->m_creature->m_blender;
    const pcrServeBlenderLayout* const serve = blender->m_pServeBlender;
    const void* const action = serve->m_pServe;
    const float contactTime = static_cast<float>(static_cast<double>(FieldAt<int32_t>(action, 0x1C))) * 0.033333335f;
    ShotEntry(player->m_inputSlotIdx)->m_hitElapsedTime = serve->m_startTime + contactTime;

    if (blender->m_faceBlender) {
        const uint32_t* const stacks = ReadGuestPtr<uint32_t>(action, 0x2C);
        const AnimClip* const clip = GuestPtr<pcrSwingBlend>(stacks[serve->m_blend])->GetHeaviestClip();
        GuestPtr<pcrFaceAnimBlender>(blender->m_faceBlender)->StartServe(ReadGuestPtr<char>(clip, 0x20));
    }
}

void HandleSwingAnimDone(pongPlayer* player) {
    ShotEntry(player->m_inputSlotIdx)->m_swingState = 0;
    player->m_pSwingTracker->StopVibration();
    player->EndTrails(1);
    if (!player->m_hasHitInSwing) {
        player->m_isSwingInputLocked = 0;
        player->m_isChoosingSwingType = 0;
        rage_DebugLog("Unlocked swing Input for player %d because of message kSwingAnimDone", player->m_inputSlotIdx);
    }
    player->m_hasHitInSwing = 0;
}

// ── End of a point ──────────────────────────────────────────────────────────

/** `isLost`: this player lost the point. */
void HandlePointEnd(pongPlayer* player, bool isMessage823, bool isLost) {
    if (isMessage823)
        g_useDebugRestMatrix = 1;
    if (IsComputerControlled(player)) {
        aiPlayer* const ai = player->m_pActionState;
        ai->m_serveLetCount = isMessage823 ? ai->m_serveLetCount + 1 : 0;
    }

    pcrFaceAnimBlender_StartPostPoint(player->m_creature->m_blender);
    player->m_creature->m_isPointOver = 1;
    player->EndTrails(1);
    player->m_pSwingTracker->StopVibration();
    pongPlayer_SetPlayMode(player, PLAY_MODE_NONE);
    pongPlayer_ShowAccessories(player, 0);

    plrSwingLogic* const logic = SwingLogic(player);
    if (isLost) {
        if (IsComputerControlled(player) && static_cast<const MatchScore*>(g_pMatchData)->m_rallyCount > 1) {
            aiShotMemory& memory = player->m_pActionState->m_memory;
            const aiShotMemory::Entry* const entry = memory.AddPosition(player->m_inputSlotIdx);
            if (!entry->m_isEmpty) {
                if (entry->m_kind == aiShotMemory::KIND_POSITION)
                    memory.LearnFromPosition(entry);
                else if (entry->m_kind == aiShotMemory::KIND_SHOT)
                    memory.LearnFromShot(entry);
            }
        }
        const gdGameData::NotifiedFlag* const columns = MatchSlots()->m_onFire[player->m_inputSlotIdx];
        if (columns[0].m_isSet || columns[1].m_isSet || columns[2].m_isSet) {
            logic->LowerFocusMeter(kPriceOfLostPoint);
            logic->SettleGhost(true);
        }
        player->m_targetIntensity = player->m_settledIntensity;
    }
    logic->SettleGhost(true);
    if (player->m_isRemote == 0)
        logic->StepSettling();
    player->m_isPointOver = 1;
}

// ── Others ──────────────────────────────────────────────────────────────────

/** Puts the player somewhere on the floor, turned as at the start of a point. */
void HandlePlace(pongPlayer* player, const pongMessage* message) {
    float x = 0.0f, y = 0.0f, z = 0.0f;
    Message_ReadArguments(message, "fff", &x, &y, &z);
    alignas(16) float matrix[16];
    const float* const start = MatchSlots()->GetPlayerMatrix(player->m_inputSlotIdx);
    for (int i = 0; i < 16; ++i)
        matrix[i] = start[i];
    matrix[12] = x;
    matrix[14] = z;
    pongCreature_RequestTeleport(player->m_creature, "pongPlayer::Process", matrix, true, true,
                                 false);
}

void HandleServeMeterSide(pongPlayer* player, const pongMessage* message) {
    const int32_t slot = player->m_inputSlotIdx;
    ShotEntry(slot)->m_isServeMeterLeft = IntArgument(message) == 1;
    player->m_isServeMeterSideKnown = 1;
    if ((MatchSlots()->m_controlModes[slot] == gdGameData::CONTROL_HUMAN || g_optionServeMeter.IsSet())
            && IsAbout(message, player)
        && !IsRemote(player))
        PostGameMessage(msgGame::kStartServeMeter, 0x40, 0, nullptr);
}

/** The player of another machine has left: a person here takes over. */
void HandlePlayerLeft(pongPlayer* player, const pongMessage* message) {
    if (IsAbout(message, player)) {
        MatchSlots()->m_controlModes[player->m_inputSlotIdx] = gdGameData::CONTROL_HUMAN;
        player->m_isRemote = 0;
        player->m_pMessageHandler->SetActive(false);
    }
    SetVisible(player, false);
}

}  // namespace

/**
 * pongPlayer_Process @ 0x82196348 | size: 0x1E84
 *
 * OnMessage of the message sink at +4 of a player. The names of the messages
 * are not known, except for kSwingAnimDone (0x100B); the comments tell what a
 * message is where another function shows it.
 */
void pongPlayer_Process(void* sink, const pongMessage* message) {
    pongPlayer* const player = reinterpret_cast<pongPlayer*>(static_cast<uint8_t*>(sink) - 4);
    if (!player->m_bActivated) {
        rage_DebugLog("pongPlayer::Process() - player is not active");
        return;
    }
    const int32_t slot = player->m_inputSlotIdx;
    pongCreature* const creature = player->m_creature;
    const bool isHere = player->m_isRemote == 0;

    switch (message->m_id) {
    // Points and games.
    case msgGame::kReadyServeA: HandleNewPoint(player, 0); break;
    case msgGame::kReadyServeB: HandleNewPoint(player, 1); break;
    case msgGame::kEnterPreGame: HandleMeterReset(player); break;
    case msgGame::kEnterPreMatch:
    case msgGame::kExitGameState:
        SwingLogic(player)->Reset();
        player->m_isRemotePosUpdateEnabled = 0;
        break;
    case msgGame::kEnterInit: HandleMatchStart(player); break;
    case msgGame::kEnterPrePreServe: HandleTimingReset(player); break;
    case msgGame::kEnterPreServe: player->m_preServeStartTime = g_gameTime; break;
    case msgGame::kEnterSTInit:
        pongPlayer_Reset(player, false);
        SetVisible(player, false);
        player->m_unk018 = 1;
        break;
    case msgGame::kEnterCSTInit:
    case msgGame::kLoadingStateDone:
        pongPlayer_Reset(player, false);
        break;
    case msgGame::kEnterSwPInit: HandleEntrance(player); break;
    case msgGame::kEnterSwPAim: player->m_isInSwPInit = 0; break;
    case msgGame::kEnterSwPShoot:
        if (slot == 0)
            pongPlayer_SetPlayMode(player, PLAY_MODE_RALLY);
        break;
    case msgGame::kEnterSwPPostPoint:
        if (slot == 0)
            player->WalkToRestPosition();
        break;
    case msgGame::kEnterNRInit:
        pongPlayer_Reset(player, false);
        player->m_pMessageHandler->SetActive(true);
        break;

    // Replays.
    case msgGame::kEnterReplay: creature->ReplayStarting(false); break;
    case msgGame::kRestartReplay: HandleReplayStart(player); break;
    case msgGame::kExitReplay: {
        gdCharEmotionManager::Player& emotion = g_pCharEmotionManager->m_players[slot];
        emotion.m_sweat = emotion.m_sweatBeforeReplay;
        break;
    }

    // Rallies. 3 and 4: player 0 or 1 hits the ball.
    case 3:
    case 4:
        if (slot == message->m_id - 3)
            HandleOwnHit(player);
        else if (slot == 4 - message->m_id)
            HandleOpponentHit(player);
        break;
    case msgGame::kShotChange:
    case msgGame::kCamSwitchSides:
        player->UpdateAlpha();
        break;
    case msgGame::kServeFault:
        if (IntArgument(message) == 1 && g_currentInputSlot == slot) {
            SwingLogic(player)->LowerFocusMeter(kPriceOf824);
            SwingLogic(player)->SettleGhost(true);
        }
        if (isHere)
            SwingLogic(player)->StepSettling();
        break;
    case msgGame::kServeLet: HandlePointEnd(player, true, false); break;
    case msgGame::kPointScoredA: HandlePointEnd(player, false, slot == 1); break;
    case msgGame::kPointScoredB: HandlePointEnd(player, false, slot == 0); break;
    case 1:
    case 2:
        if (g_currentInputSlot == 2 - message->m_id && slot == g_currentInputSlot && isHere)
            SwingLogic(player)->StepSettling();
        break;

    // Swings and serves.
    case msgPlyr::kSwingAnimStart:
        if (IsAbout(message, player))
            HandleSwingStart(player);
        break;
    case msgPlyr::kSwingAnimSwing:
    case msgPlyr::kSwingMiss:
        if (IsAbout(message, player) && !IsRemote(player) && !player->m_isPointOver) {
            pongPlayer_FinalizeSwing(player);
            if (message->m_id == msgPlyr::kSwingMiss)
                pongPlayer_ShowAccessories(player, 0);
        }
        break;
    case msgPlyr::kServeAnimStart:
        if (IsAbout(message, player))
            HandleServeClip(player);
        break;
    case msgGame::kServeToss: {
        const uint8_t isServer = IsAbout(message, player);
        player->m_isServeTossed = isServer;
        static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pMatchCamera->m_isTossing[slot] = isServer;
        break;
    }
    case msgGame::kServeHit:  // the ball of a serve was hit
        player->m_isServeTossed = 0;
        MatchSlots()->m_bGotOnFire[slot] = 0;
        break;
    case msgPlyr::kSwingAnimDone:
        if (IsAbout(message, player))
            HandleSwingAnimDone(player);
        break;
    case msgPlyr::kJunkSwingAnimDone:
        player->m_creature->m_mover->m_flags |= 1;
        break;
    case msgPlyr::kSwingAnimContact:
        if (IsAbout(message, player))
            player->EndTrails(0);
        break;
    case msgNet::kStartCharging:  // see pongPlayer_StartSwing
        ShotEntry(slot)->m_swingState = IsAbout(message, player) ? 1 : 0;
        break;
    case msgPlyr::kEnterServeReady: HandleServeMeterSide(player, message); break;
    case msgPlyr::kServeReallyReady:
        if (player->m_playMode == PLAY_MODE_RESTING && !player->m_isServeReady) {
            player->m_isServeReady = 1;
            if (isHere || !g_pGameData->IsOnlineMatch())
                ShotEntry(slot)->m_flags |= 0x2000;
        }
        break;

    // Emotions between the points: play mode 7.
    case msgCS::kSceneStart: pongPlayer_SetPlayMode(player, PLAY_MODE_EMOTE); break;
    case msgCS::kPlyrStartAnim:
        if (player->m_playMode == PLAY_MODE_EMOTE && IsAbout(message, player))
            creature->StartEmote(IntArgument(message) != 0);
        break;
    case msgCS::kPlyrSetVisible:
        if (player->m_playMode == PLAY_MODE_EMOTE && IsAbout(message, player))
            SetVisible(player, IntArgument(message) != 0);
        break;
    case msgPlyr::kTeleport:
        if (IsAbout(message, player))
            HandlePlace(player, message);
        break;
    case msgPlyr::kActivateReticle:
    case msgPlyr::kDeactivateReticle:
        if (IsAbout(message, player) && player->m_pReticle)
            player->m_pReticle->m_isVisible = message->m_id == msgPlyr::kActivateReticle;
        break;

    // Network.
    case msgNet::kExitingSpectatorMode: HandlePlayerLeft(player, message); break;
    case msgTraining::kStartDrill:
        SwingLogic(player)->Reset();
        player->m_intensity = 0.0f;
        player->m_intensityGhost = 0.0f;
        player->m_isIntensityRising = 0;
        player->m_isIntensityFalling = 0;
        player->m_targetIntensity = 0.0f;
        player->m_settledIntensity = 0.0f;
        break;
    case msgGame::kEnterPostPtCS:
        if (IsRemote(player))
            player->m_pMessageHandler->m_isMoveEnabled = false;
        break;
    case msgNet::kEnableRemotePlyrPosUpdate:
    case msgNet::kDisableRemotePlyrPosUpdate:
        if (isHere && g_pGameData->IsOnlineMatch())
            player->m_isRemotePosUpdateEnabled = message->m_id == msgNet::kEnableRemotePlyrPosUpdate;
        break;

    default:
        break;
    }
}
