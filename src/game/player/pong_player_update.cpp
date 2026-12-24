/**
 * pong_player_update.cpp — What a player does in every frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Update1 comes before the physics of the frame and Update2 after it; the
 * names are from the debug strings.
 */

#include "pong_player_internal.hpp"
#include "ai_player.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_remote_player.hpp"
#include "game/audio/pong_audio_tuning.hpp"
#include "game/random_order.hpp"
#include "pong_blender.hpp"
#include "pong_hit_timing.hpp"

#include "game/audio/pong_audio_tuning.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/fx_hair.hpp"
#include "game/data/gd_cr_data.hpp"
#include "game/data/gd_level_data.hpp"
#include "game/pong_lerp_queue.hpp"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/fx_body_springs.hpp"
#include "graphics/fx_strings.hpp"
#include "physics/ph_bound_layout.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/grc_setup_types.h"
#include "rage/sys_param.hpp"
#include "rage/time_manager.hpp"
#include "game/data/gd_char_emotion.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/level/lvl_level_mgr.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/singles_match.hpp"

#include <cmath>

using namespace pongGuest;

struct pongCreature;
namespace rage { struct phCollider; }

static sysParam PARAM_noautoserves("noautoserves");  // @ 0x825CAF2C  no time limit for the serve

extern void*    g_pPongNet;                // @ 0x8271A328
extern void*    g_pScreenCaptureMgr;       // @ 0x8271A344
extern void*    g_pAudioManager;           // @ 0x82606410
extern uint8_t  g_isServeMeterRunning;     // @ 0x8260642F
sysParam g_optionNoPonytail("noponytail");  // @ 0x825CAF68
extern "C" float g_gameTime;                // @ 0x825CAECC  seconds

extern void PostGameMessagef(int messageId, int flags, const char* format, ...);  // @ 0x8225E480

extern rage::phCollider* pongPlayer_GetBallCollider(pongPlayer* player);                     // @ 0x821925C8
extern void pongPlayer_PlaceBallInHand(pongPlayer* player, rage::phCollider* collider);     // @ 0x8218EAA8

extern "C" void* pongBlender_GetPlannedContact(pongPlayer* playerState);   // @ 0x820CE000 (was pongPlayer_E000_g)

namespace {

constexpr float kTimeBasePeriod = 2.00501251e-08f;  // @ 0x8202D998  seconds of one tick
constexpr float kSecondsPerClipFrame = 1.0f / 30.0f;  // @ 0x82079BB8
constexpr int   kFootCount = 2;

bool IsInPlay(const pongPlayer* player) {
    return player->m_playMode == 6 || player->m_playMode == PLAY_MODE_AFTER_HIT
        || player->m_playMode == PLAY_MODE_RALLY;
}

const gdBallPredictData* BallPath() {
    return g_pBallPredictManager->GetCorrectedPath();
}

int32_t BallSampleCount() {
    return FieldAt<int32_t>(BallPath(), 0x25A8);
}

/** 1 or 2 for the two players, counted on from the given id. */
int MessageForPlayer(int firstId, const pongPlayer* player) {
    return player->m_inputSlotIdx != 0 ? firstId + 1 : firstId;
}

/** Not a number for equal points, as in the original; no comparison with that succeeds. */
float Distance(const float* a, const float* b) {
    const float x = a[0] - b[0];
    const float y = a[1] - b[1];
    const float z = a[2] - b[2];
    const float squared = x * x + y * y + z * z;
    return squared * (1.0f / std::sqrt(squared));
}

}  // namespace

// ── The two updates ─────────────────────────────────────────────────────────

/** pongPlayer_Update1 @ 0x8218CF30 | size: 0x2D0 */
void pongPlayer_Update1(pongPlayer* player) {
    if (!player->m_bActivated) {
        rage_DebugLog("pongPlayer::Update1() - player is not active");
        return;
    }
    const int64_t ticks = static_cast<int64_t>(
        __mftb() - FieldAt<uint64_t>(ReadGuestPtr<void>(g_pPongNet, 0x14), 0x48));
    HitTiming(player)->m_delay.AddSample(static_cast<float>(static_cast<double>(ticks)) * kTimeBasePeriod);
    pongPlayer_UpdateServeAndHit(player);

    const int32_t controlMode = MatchSlots()->m_controlModes[player->m_inputSlotIdx];
    if (controlMode == gdGameData::CONTROL_CPU || player->m_isAutoServing || pongPlayer_IsInAIBattle(player)) {
        static_cast<aiPlayer*>(player->m_pActionState)->Update();
        player->m_creature->UpdateCreature();
    } else if (controlMode == gdGameData::CONTROL_REMOTE) {
        CallVirtual(player->m_pMessageHandler, 2);
        player->m_creature->UpdateCreature();
    } else {
        player->m_creature->UpdateCreature();
        if (player->m_remembersStick > 0)
            pongPlayer_ReleaseStick(player);
    }

    const bool isPreMatch  = g_gameLogicType == GAME_LOGIC_MATCH
                          && g_pGameLogic->m_currentState == gmLogicSinglesMatch::kPreMatch;
    const bool isRunning   = IsInPlay(player) && !player->m_isPointOver;
    const bool isUnseen    = isRunning && !FieldAt<uint8_t>(g_pShell, 0x1EF) && !FieldAt<uint8_t>(g_pScreenCaptureMgr, 0x18);
    if (MatchSlots()->m_trainingType <= 0) {
        SwingLogic(player)->Update(isRunning, player->m_targetIntensity, player->m_inputSlotIdx, isUnseen);
    }
    pongPlayer_UpdateIntensity(player, isPreMatch || !isRunning);
    if (pongPlayer_CheckServeTimeout(player))
        player->m_isAutoServing = 1;
    phUpdateObject& creature = *player->m_creature;
    creature.FinishUpdate();
}

// The name is from its debug string.
__attribute__((always_inline)) inline void pongPlayerShaderParams::UpdateParams() {
    // Written out in pongPlayer_Update2 (0x8218D200) in the original.
    if (!m_isEnabled)
        return;
    m_unk2C = 0.0f;
    m_unk30 = 0.0f;
    if (m_unk0C)
        m_unk2C = FieldAt<float>(m_unk0C, 0x28);
    if (m_unk08)
        m_unk30 = FieldAt<float>(m_unk08, 0x28);
    m_unk3C = ClampToRange((m_unk30 - m_unk2C) * 25.0f, -1.0f, 1.0f);  // @ 0x825C9D64
    if (m_player)
        m_sweat = g_pCharEmotionManager->m_players[m_player->m_inputSlotIdx].m_sweat;
    else
        rage_DebugLog("pongPlayerShaderParams::UpdateParams() called before m_player is set!");
}

/** pongPlayer_Update2 @ 0x8218D200 | size: 0x250 (was pongPlayerShaderParams_UpdateParams) */
void pongPlayer_Update2(pongPlayer* player) {
    if (!player->m_bActivated) {
        rage_DebugLog("pongPlayer::Update2() - player is not active");
        return;
    }
    if (player->m_isSwingPending)
        pongPlayer_StartSwing(player);
    player->m_creature->UpdateMesh();
    pongPlayer_SendMovement(player);
    pongPlayer_UpdateAttachments(player);
    pongPlayer_UpdateFootSounds(player);
    pongPlayer_UpdateOnFire(player);

    // The hand holds the ball after the hit and before a serve.
    float hitTime = 0.0f;
    const int32_t mode = player->m_playMode;
    const bool isAfterHit = mode == 1
                         && !(player->CanHitBall() && pongPlayer_GetSwingHitTime(player, &hitTime)
                              && hitTime >= FieldAt<float>(g_pongMatchTiming, 0x30));
    const bool isBeforeServe = BallSampleCount() == 0 && mode != 4 && !player->m_creature->IsHoldingBall();
    const bool isFlagSet = isAfterHit || isBeforeServe;
    if (void* object = ReadGuestPtr<void>(GuestPtr<void>(player->m_creature->m_pInstance), 0x04)) {
        uint32_t& flags = FieldAt<uint32_t>(object, 0x14);
        if (((flags & 2) != 0) != isFlagSet)
            flags = isFlagSet ? flags | 2 : flags & ~2u;
    }
    player->m_pShaderParams->UpdateParams();
}

// ── Serve and hit ───────────────────────────────────────────────────────────

/**
 * pongPlayer_UpdateServeAndHit @ 0x8218D450 | size: 0x3C4 (was pongPlayer_D450_g)
 *
 * Runs the serve meter in play mode 3 and tells everybody of a hit in mode 1
 * and of the throw of a serve in mode 4.
 */
void pongPlayer_UpdateServeAndHit(pongPlayer* player) {
    const pongCreature* const creature = player->m_creature;
    const void* const remote = player->m_pMessageHandler;
    const bool isRemote = FieldAt<int32_t>(remote, 0x60) == 1;
    const float now = FieldAt<float>(g_pongMatchTiming, 0x30);

    if (player->m_playMode == PLAY_MODE_RESTING) {
        if (isRemote) {
            const pongLocomotionController* const locomotion = creature->m_blender->m_pLocomotion;
            if (player->m_serveLockReason == 2 && locomotion->m_mode == 0
                && locomotion->m_action == 3 && !FieldAt<uint8_t>(remote, 0x168)) {
                PostGameMessage(msgNet::kServeStartedResponse, MessageForPlayer(1, player) | 0x40, 0, nullptr);
            }
            return;
        }
        if ((ShotEntry(player->m_inputSlotIdx)->m_flags & 0x8000) == 0) {
            if (player->m_isServeStarted.m_isPending)
                pongPlayer_UpdateServeMeter(player);
            if (player->m_pServeMeter->m_isStopped) {
                g_isServeMeterRunning = 0;
                pongPlayer_UpdateServe(player);
            }
        } else if (player->m_pServeMeter->m_isStopRequested) {
            player->m_pServeMeter->Stop();
            player->m_pServeMeter->m_isStopRequested = 0;
        }
        if (!player->m_pServeMeter->m_isIdle)
            player->m_pServeMeter->Update(static_cast<int32_t>(player->m_serveSpin) == 100);
        return;
    }

    if (player->m_playMode == PLAY_MODE_RALLY) {
        if (isRemote)
            return;
        if (const float* hitTime = static_cast<const float*>(pongBlender_GetPlannedContact(creature->m_blender))) {
            const float previous = FieldAt<float>(g_pongMatchTiming, 0x34);
            if (*hitTime > 0.0f && now >= *hitTime && previous < *hitTime) {
                if (player->CanHitBall() && BallSampleCount() > 1) {
                    PostGameMessage(MessageForPlayer(3, player), 0xC0, 0, nullptr);
                    rage_DebugLog("=== Player %d hit the ball ===", player->m_inputSlotIdx);
                } else {
                    PostGameMessage(MessageForPlayer(5, player), 0xC0, 0, nullptr);
                    rage_DebugLog("Player %d can't hit ball because:", player->m_inputSlotIdx);
                    if (BallSampleCount() <= 1)
                        rage_DebugLog("\tNot enough ball predict samples");
                }
            }
        }
        if (player->m_isChoosingSwingType)
            pongPlayer_ChooseSwingType(player);
        return;
    }

    if (player->m_playMode == PLAY_MODE_WAITING) {
        const pcrServeBlenderLayout* serve = creature->m_blender->m_pServeBlender;
        const int32_t contactFrame = FieldAt<int32_t>(serve->m_pServe, 0x1C);
        const float hitTime = __builtin_fmaf(static_cast<float>(contactFrame), kSecondsPerClipFrame, serve->m_startTime);
        if (hitTime <= now)
            PostGameMessage(MessageForPlayer(3, player), 0xC0, 0, nullptr);
    }
}

/**
 * pongPlayer_CheckServeTimeout @ 0x82193008 | size: 0x184 (was pg_3008_g)
 *
 * After 6.6 seconds a voice asks for the serve. True once after 10 seconds: the
 * computer then takes over.
 */
bool pongPlayer_CheckServeTimeout(pongPlayer* player) {
    if (PARAM_noautoserves.IsSet())
        return false;
    if (!g_pGameData->IsOnlineMatch())
        return false;
    if (player->m_playMode != PLAY_MODE_SERVE && player->m_playMode != PLAY_MODE_RESTING)
        return false;
    if (player->m_isServeStarted.m_isPending)
        player->m_isServeReminderDone = 1;

    const float elapsed = g_gameTime - player->m_preServeStartTime;
    if (!player->m_isServeReminderDone && player->m_preServeStartTime >= 0.0f && static_cast<double>(elapsed) > 6.6000000000000005) {
        if (g_pGameData->m_bHost && g_gameLogicType == GAME_LOGIC_MATCH) {
            const int32_t voice = ReadGuestPtr<randomOrder>(g_pAudioManager, 0x90)->Next();
            PostGameMessagef(msgNet::kNetRebroadcast_ii, 0xC0, "iii", msgAudio::kNetBoredomCallout, -1, voice);
        }
        player->m_isServeReminderDone = 1;
    }
    if (player->m_isRemote == 0 && player->m_preServeStartTime >= 0.0f && elapsed > 10.0f) {
        player->m_preServeStartTime = -1.0f;
        return true;
    }
    return false;
}

/**
 * pongPlayer_UpdateIntensity @ 0x82192818 | size: 0x138 (was game_2818)
 *
 * Moves m_intensity and m_intensityGhost towards m_targetIntensity, faster from
 * far away. The first goes ahead alone while the target rises and the second
 * while it falls, except after m_isIntensityRising or m_isIntensityFalling was
 * set: then both move together.
 */
void pongPlayer_UpdateIntensity(pongPlayer* player, bool isActive) {
    if (!isActive)
        return;
    const float target = player->m_targetIntensity;
    const float rate = (std::fabs(player->m_intensity - target) + 1.0f) * 5.0f;
    constexpr float kStep = 0.005f;

    if (player->m_isIntensityRising) {
        if (player->m_intensity < target) {
            player->m_intensity = __builtin_fmaf(rate, kStep, player->m_intensity);
            player->m_intensityGhost = player->m_intensity;
        } else {
            player->m_intensity = target;
            player->m_intensityGhost = target;
            player->m_settledIntensity = target;
            player->m_isIntensityRising = 0;
        }
        return;
    }
    if (player->m_isIntensityFalling) {
        if (player->m_intensity > target) {
            player->m_intensity = -__builtin_fmaf(rate, kStep, -player->m_intensity);
            player->m_intensityGhost = player->m_intensity;
        } else {
            player->m_intensity = target;
            player->m_intensityGhost = target;
            player->m_settledIntensity = target;
            player->m_isIntensityFalling = 0;
        }
        return;
    }
    if (target > player->m_settledIntensity) {
        if (player->m_intensity < player->m_intensityGhost) {
            player->m_intensity = __builtin_fmaf(rate, kStep, player->m_intensity);
        } else {
            player->m_intensity = player->m_intensityGhost;
            player->m_settledIntensity = player->m_intensityGhost;
        }
    } else if (player->m_intensityGhost > player->m_intensity) {
        player->m_intensityGhost = -__builtin_fmaf(rate, kStep, -player->m_intensityGhost);
    } else {
        player->m_intensityGhost = player->m_intensity;
        player->m_settledIntensity = player->m_intensity;
    }
}

// ── Body ────────────────────────────────────────────────────────────────────

/** pongPlayer_UpdateAttachments @ 0x8218D818 | size: 0x3C0 (was pongPlayer_D818_g) */
void pongPlayer_UpdateAttachments(pongPlayer* player) {
    player->UpdatePaddleMatrix();
    if (player->m_creature->IsHoldingBall() && BallSampleCount() == 0)
        pongPlayer_PlaceBallInHand(player, pongPlayer_GetBallCollider(player));

    // Head, neck, ankles and toes, from +0x40 on.
    phMat44* matrix = &FieldAt<phMat44>(player, 0x40);
    for (int which = gdCrData::ATTACHMENT_HEAD; which < gdCrData::ATTACHMENT_COUNT; ++which, ++matrix) {
        if (!player->m_creature)
            continue;
        const pongBlender* blender = player->m_creature->m_blender;
        const gdCrData* data = ReadGuestPtr<gdCrData>(plrPlayerMgr_GetCharData(g_pGameData, blender->PlayerIndex()), 0x2C);
        data->m_attachments[which]->GetPropMatrix(matrix, static_cast<const AnimSkeleton*>(blender->m_pSkeleton));
    }

    if (player->m_pStrings)
        player->m_pStrings->Update(g_cm_frameTime);
    const bool hasHair = player->m_pHair && !g_optionNoPonytail.IsSet();
    const bool hasAccessories = player->m_accessoryCount != 0;
    if (hasHair) {
        for (fxHair* hair : player->m_pHair->m_hairs)
            hair->Update();
    }
    for (int32_t i = 0; i < player->m_accessoryCount; ++i)
        GuestPtr<fxBoneSpringAnim>(player->m_pAccessories[i])->Update();
    if (player->m_pBoobs)
        player->m_pBoobs->Update();

    if (hasAccessories && !hasHair) {
        // Reads the pose back from the skeleton.
        AnimSkeleton* const skeleton = player->m_creature->m_skeleton;
        const AnimFrame* frame = reinterpret_cast<const AnimFrame*>(&player->m_creature->m_blender->m_animFrame);
        for (int i = 0; i < frame->m_dofs.m_count; ++i)
            AnimSkeleton_ReadDof(frame->m_dofs[i], 0.0f, skeleton);
    }

    fxTrail* const trail = player->m_pTrails[0];
    if (!trail)
        return;
    trail->UpdateFade();
    if (player->m_trailSwingType >= 8 || trail->m_fadeTime >= 0.0f) {
        // From the right elbow to the right wrist, in the last frame and in this one.
        const pongCreature* const creature = player->m_creature;
        const AnimLocalBone& root = creature->m_skeleton->m_localBones[0];
        const auto* const before = root.m_skeleton->m_boneMatrices + root.m_boneIndex;
        const auto* const now = creature->m_skinMatrices[pongCreature::kLastDrawnMatrices];
        const auto place = [](const float* matrix) { return *reinterpret_cast<const vec3*>(matrix + 12); };
        const int32_t elbow = player->m_limbBones[0];
        const int32_t wrist = player->m_limbBones[1];
        const vec3 elbowBefore = place(before[elbow]);
        const vec3 wristBefore = place(before[wrist]);
        const vec3 elbowNow    = place(now[elbow]);
        const vec3 wristNow    = place(now[wrist]);
        trail->AddSection(&elbowBefore, &elbowNow, &wristBefore, &wristNow);
    }
}

/**
 * pongPlayer_UpdateFootSounds @ 0x8218DBD8 | size: 0x460 (was game_DBD8)
 *
 * A foot that comes to rest near the ground makes a sound. Only while the
 * locomotion alone moves the body, unless the byte +0x1D0 of the settings says
 * otherwise.
 */
void pongPlayer_UpdateFootSounds(pongPlayer* player) {
    pongFootSounds& feet = player->m_footSounds;
    // The positions of the toe attachments.
    const float* positions[kFootCount] = {&FieldAt<float>(player, 0x170), &FieldAt<float>(player, 0x1B0)};

    const bool isSettled = player->m_creature->m_blender->m_movementWeight == 1.0f;
    if (isSettled && !feet.m_wasSettled) {
        for (int foot = 0; foot < kFootCount; ++foot) {
            for (int i = 0; i < 4; ++i)
                feet.m_previousPosition[foot][i] = positions[foot][i];
            feet.m_isPlanted[foot] = 1;
            feet.m_previousDistance[foot] = 0.0f;
        }
    }
    feet.m_wasSettled = isSettled;

    if (!player->m_creature)
        return;
    pongBlender* const blender = player->m_creature->m_blender;
    const bool isMoving = blender->m_pLocomotion && blender->m_pLocomotion->m_isEnabled;
    if (!(isMoving && isSettled && !static_cast<uint8_t>(pongBlender_IsPlayingAlternative(blender)))
        && !g_pAudioTuning->m_playsFootSoundsAtRest) {
        return;
    }

    const bool isServing = player->m_playMode == PLAY_MODE_SERVE;
    const float liftDistance = isServing ? 0.02f : 0.035f;    // @ 0x825C8138, 0x825C8140
    const float restDistance = isServing ? 0.005f : 0.025f;   // @ 0x82079AE8, 0x825C8144
    constexpr float kGroundHeight = 0.15f;                    // @ 0x825C89EC
    float distances[kFootCount];
    bool hasLanded = false;
    for (int foot = 0; foot < kFootCount; ++foot) {
        distances[foot] = Distance(positions[foot], feet.m_previousPosition[foot]);
        const float average = (distances[foot] + feet.m_previousDistance[foot]) * 0.5f;
        if (feet.m_isPlanted[foot] == 1) {
            if (average >= liftDistance)
                feet.m_isPlanted[foot] = 0;
        } else if (std::fabs(positions[foot][1]) < kGroundHeight && average <= restDistance) {
            feet.m_isPlanted[foot] = 1;
            hasLanded = true;
        }
    }

    if (hasLanded) {
        const pongAudioTuning& tuning = *g_pAudioTuning;
        int sound = msgAudio::kFootSideStep;
        if (!isServing) {
            const float random = NextRandomFraction();
            const float chanceA = tuning.m_footSoundChances[0];
            if (random < chanceA)
                sound = msgAudio::kFootContact;
            else if (!(random < tuning.m_footSoundChances[1] + chanceA))
                sound = msgAudio::kFootScuff;
        }
        if (g_gameTime - feet.m_lastSoundTime > tuning.m_minFootSoundInterval) {
            PostGameMessagef(sound, SlotMask(player->m_inputSlotIdx), "ffff", 1.0f, 1.0f, 1.0f, 1.0f);
            feet.m_lastSoundTime = g_gameTime;
        }
    }
    for (int foot = 0; foot < kFootCount; ++foot) {
        for (int i = 0; i < 4; ++i)
            feet.m_previousPosition[foot][i] = positions[foot][i];
        feet.m_previousDistance[foot] = distances[foot];
    }
}

/** pongPlayer_UpdateOnFire @ 0x8218E038 | size: 0x140 (was game_E038). Fades the fire of the player in or out and tells the level. */
void pongPlayer_UpdateOnFire(pongPlayer* player) {
    const float target = g_pGameData->m_onFire[player->m_inputSlotIdx][2].m_isSet ? 1.0f : 0.0f;
    float value = player->m_onFireAmount;
    if (value < target) {
        value = __builtin_fmaf(g_timeManager.m_realFrameTime, 10.0f, value);
        if (value > target)
            value = target;
    } else if (value > target) {
        value = -__builtin_fmaf(g_timeManager.m_realFrameTime, 10.0f, -value);
        if (value < target)
            value = target;
    }
    player->m_onFireAmount = ClampToRange(value, 0.0f, 1.0f);

    const int lightGroup =
        pongPlayer_IsOnFarSide(player) ? gdLevelData::LIGHTS_FAR_CHARACTER : gdLevelData::LIGHTS_NEAR_CHARACTER;
    const int32_t level =
        FieldAt<uint8_t>(g_pShell, 0x240) ? g_pLevelDataManager->m_frontEndLevel : g_pLevelMgr->m_currentLevel;
    g_pLevelDataManager->GetLevel(level < 0 ? 0 : level)->SetOnFireAmount(lightGroup, player->m_onFireAmount);
}

/** pongPlayer_IsOnFarSide @ 0x8218E5C8 | size: 0x78 (was game_E5C8) */
bool pongPlayer_IsOnFarSide(const pongPlayer* player) {
    if (!FieldAt<uint8_t>(g_pShell, 0x240))
        return MatchSlots()->m_bFarSide[player->m_inputSlotIdx] != 0;
    return !FieldAt<uint8_t>(g_pShell, 0x241)
        && FieldAt<float>(MatchSlots()->GetPlayerMatrix(player->m_inputSlotIdx), 0x30) < 0.0f;
}
