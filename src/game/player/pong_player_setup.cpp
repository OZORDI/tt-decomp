/**
 * pong_player_setup.cpp — Giving a player a slot, activating and resetting it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_player_internal.hpp"
#include "anim/pcr_anim_events.hpp"
#include "game/pong_shell.hpp"
#include "game/ball/pong_paddle.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/creature/fx_cloth.hpp"
#include "graphics/fx_reticle.hpp"
#include "ai_player.hpp"
#include "game/network/pong_remote_player.hpp"
#include "physics/ph_world.hpp"
#include "pong_blender.hpp"

#include "game/creature/fx_hair.hpp"
#include "game/camera/replay_data.hpp"
#include "game/creature/look_at_driver.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/pong_drawable.hpp"
#include "game/match/pong_context.hpp"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/fx_body_springs.hpp"
#include "graphics/fx_strings.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/sys_param.hpp"
#include "game/data/gd_char_emotion.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/gd_vibration_data.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/camera/match_camera.hpp"

#include <initializer_list>

using namespace pongGuest;

struct pongCreature;

extern void*    g_pCameraMgr;              // @ 0x8260641C
extern float    g_unk825C8104;             // @ 0x825C8104
extern uint32_t g_messageSinkCount;        // @ 0x825F3864
extern void*    g_messageSinks[256];       // @ 0x825F3868
extern sysParam g_optionNoPlayerDraw;  // @ 0x825C9F28
extern sysParam g_optionNoPonytail;  // @ 0x825CAF68
extern const float g_kFloatMinusOne;       // @ 0x825C5938  -1.0

extern void  pongCreature_SetPlayMode(pongCreature* creature, int32_t playMode);  // @ 0x820C6CF8
extern void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName,
                                       unsigned int, unsigned int);          // @ 0x8214B8D8

extern void pongCreature_EnlargeBound(void* creature);          // @ 0x820C56B0 (was game_56B0)

namespace {

constexpr float    kAccessoryFadeTime = 0.75f;    // @ 0x8202D124
constexpr uint16_t kNoLevelIndex      = 0xFFFF;
constexpr int      kLimbBoneCount     = 8;

const char* const kLimbBoneNames[kLimbBoneCount] = {  // @ 0x825C8154
    "elbow_r", "wrist_r", "elbow_l", "wrist_l", "knee_r", "ankle_r", "knee_l", "ankle_l",
};

/** Objects the physics level updates: pointers at +0x28, count at +0x2C. */
template <typename T>
T* ListEntry(uint32_t array, int32_t index) {
    return GuestPtr<T>(GuestPtr<uint32_t>(array)[index]);
}

fxBoneSpringAnim* Accessory(const pongPlayer* player, int32_t index) {
    return GuestPtr<fxBoneSpringAnim>(player->m_pAccessories[index]);
}

/** One of the two simulated parts of the creature's model, null when absent. */
fxCloth* SimulatedPart(const pongCreature* creature, int which) {
    const pongDrawable* const drawable = creature->m_type->m_drawable;
    return which == 0 ? drawable->m_pShirt : drawable->m_pShorts;
}

/** Level index of a physics instance's archetype object, 0xFFFF without one. */
uint16_t LevelIndex(const void* part) {
    return part ? FieldAt<uint16_t>(part, 0x08) : kNoLevelIndex;
}

pongMessageSink* SinkOf(void* object, uint32_t offset) {
    return reinterpret_cast<pongMessageSink*>(static_cast<uint8_t*>(object) + offset);
}

void SetIdentity(float (*matrix)[4]) {
    for (int row = 0; row < 3; ++row)
        for (int column = 0; column < 3; ++column)
            matrix[row][column] = row == column ? 1.0f : 0.0f;
    for (int column = 0; column < 4; ++column)
        matrix[3][column] = 0.0f;
}

}  // namespace

// ── Slot ────────────────────────────────────────────────────────────────────

/**
 * pongPlayer_SetSlot @ 0x8218B6F0 | size: 0x3DC (was pongPlayer_B6F0_g)
 *
 * Gives the player and everything that belongs to it the slot 0 or 1 (another
 * value keeps the old one), then resets and activates the player.
 */
void pongPlayer_SetSlot(pongPlayer* player, uint32_t slot) {
    if (slot <= 1)
        player->m_inputSlotIdx = static_cast<int32_t>(slot);

    pongCreature* const creature = player->m_creature;
    creature->m_playerIndex = player->m_inputSlotIdx;
    pongBlender_SetPlayerIndex(creature->m_blender, player->m_inputSlotIdx);
    const int32_t index = creature->m_playerIndex;
    creature->m_mover->m_creature = creature;
    creature->m_mover->m_playerIndex = index;
    creature->m_animObserver->m_playerIndex = index;
    if (pongLookAtController* const lookAt = creature->m_lookAtController) {
        lookAt->m_reactions.m_playerIndex = index;
        lookAt->m_driver->m_playerIndex = index;
        if (LookAtWanderer* const wanderer = lookAt->m_wanderer)
            wanderer->m_playerIndex = index;
    }
    player->m_pReticle->m_slot = player->m_inputSlotIdx;
    ShotHeader(player->m_inputSlotIdx)->m_slot = player->m_inputSlotIdx;

    aiPlayer* const ai = player->m_pActionState;
    player->m_pBall = FieldAt<uint32_t>(g_gameBallStatePtr, 0);
    ai->m_pPlayer = player;
    ai->m_memory.m_ai = ai;
    for (aiShotMemory::Entry& entry : ai->m_memory.m_shots) {
        entry.m_isLocked = 0;
        entry.m_isEmpty = 1;
    }
    for (aiShotMemory::Entry& entry : ai->m_memory.m_positions) {
        entry.m_isLocked = 0;
        entry.m_isEmpty = 1;
    }
    ai->m_serveLetCount = 0;
    ai->Reset();

    player->m_pMessageHandler->SetPlayer(player);
    pongSwingTracker* const tracker = player->m_pSwingTracker;
    tracker->m_pOwner = player;

    const AnimSkeleton* const skeleton = creature ? creature->m_skeleton : nullptr;
    if (skeleton) {
        if (player->m_pStrings) {
            for (fxString* string : player->m_pStrings->m_strings) {
                string->Init(skeleton);
            }
        }
        if (player->m_pHair) {
            for (fxHair* hair : player->m_pHair->m_hairs)
                hair->Init(creature);
        }
    }
    for (int i = 0; i < kLimbBoneCount; ++i) {
        if (!player->m_creature)
            continue;
        const AnimSkeleton* const skeleton = player->m_creature->m_skeleton;
        if (!skeleton)
            continue;
        const auto* const bone =
            static_cast<const AnimBone*>(AnimSkeletonData_FindBone(skeleton->m_data, kLimbBoneNames[i], 0, 0));
        if (bone != nullptr)
            player->m_limbBones[i] = bone->m_index;
    }
    for (fxTrail* trail : player->m_pTrails) {
        if (trail)
            trail->SetLook(fxTrailDataMgr::kCreaturePower, 0, &g_ballTrailShader);
    }

    pongPlayer_Reset(player, false);
    player->m_isSpinDefenseEnabled = 1;
    player->RegisterMessageSinks();
    player->m_serveHitDelay = 0.0f;
    player->m_serveTossTime = 0.0f;
    player->m_footSounds.Reset();
    player->m_serveSpinTime = 0.0f;
    player->m_ignoresItzButtons = 1;
    player->m_intensity  = 0.0f;
    player->m_bActivated = 1;
    player->m_settledIntensity = 0.0f;
    player->m_isPointOver = 1;
    player->m_targetIntensity = 0.0f;
    player->m_isIntensityRising = 0;
    player->m_intensityGhost = 0.0f;
    player->m_isIntensityFalling = 0;
    player->m_isServeReady = 0;
    g_pGameData->ResetOnFire(player->m_inputSlotIdx);

    const uint8_t side = MatchSlots()->m_bFarSide[player->m_inputSlotIdx];
    tracker->m_gridA.m_zone = 1;
    tracker->m_gridA.m_mode = side;
    tracker->m_gridA.Initialize(side, 0);
    tracker->m_gridB.m_mode = side;
    tracker->m_gridB.m_zone = 0;
    tracker->m_gridB.Initialize(side, 0);
    tracker->m_stompEffect = static_cast<int32_t>(
        reinterpret_cast<uintptr_t>(g_pVibMgr->FindEffect("FootStompVibe")));

    player->m_isServeStarted.Flush();
    player->m_rememberedRallySpeed = 1.0f;
    player->m_remembersStick = 1;
    player->m_rememberedServeSpeed = 0.65f;  // @ 0x825C8110
}

/** pongPlayer_StartCloth @ 0x8218BAD0 | size: 0x64 (was game_BAD0) */
void pongPlayer_StartCloth(pongPlayer* player) {
    pongCreature* const creature = player->m_creature;
    const int32_t slot = player->m_inputSlotIdx;
    for (int which = 0; which < 2; ++which) {
        if (fxCloth* part = SimulatedPart(creature, which))
            part->Start(creature->m_instance, creature->m_skeleton, slot, which != 0);
    }
}

/**
 * pongPlayer_ShowAccessories @ 0x8218BBE0 | size: 0xF8 (was pongPlayer_BBE0_g)
 *
 * Fades the accessories in (section non-zero) or out, at once in play mode 7.
 */
void pongPlayer_ShowAccessories(pongPlayer* player, uint8_t section) {
    const float duration = player->m_playMode == PLAY_MODE_EMOTE ? 0.0f : kAccessoryFadeTime;
    for (int32_t i = 0; i < player->m_accessoryCount; ++i) {
        fxBoneSpringAnim* const accessory = Accessory(player, i);
        if (accessory->m_isConstant)
            continue;
        const uint8_t reached = accessory->m_reached;
        accessory->m_duration = duration;
        accessory->m_section  = section;
        if (reached == 0 && section != 0 && accessory->m_amount == 0.0f) {
            for (fxBoneSpringAnimSpring* spring : accessory->m_springs)
                spring->Reset();
        }
    }
}

// ── Activation ──────────────────────────────────────────────────────────────

/** pongPlayer_Activate @ 0x8218BCD8 | size: 0xE8 */
void pongPlayer_Activate(pongPlayer* player) {
    if (player->m_bActivated) {
        rage_DebugLog("pongPlayer::Activate() - creature already activated");
        return;
    }
    pongPlayer_AddToLevel(player);
    if (const pongCreature* creature = player->m_creature) {
        for (int which = 0; which < 2; ++which) {
            if (fxCloth* part = SimulatedPart(creature, which))
                part->StartThread(creature->m_playerIndex, which != 0);
        }
    }

    const void* const sink = SinkOf(player, 4);
    bool isRegistered = false;
    for (uint32_t i = 0; i < g_messageSinkCount && !isRegistered; ++i)
        isRegistered = g_messageSinks[i] == sink;
    if (!isRegistered)
        player->RegisterMessageSinks();
    player->m_bActivated = 1;
}

/** pongPlayer_Deactivate @ 0x8218BDC0 | size: 0x11C */
void pongPlayer_Deactivate(pongPlayer* player) {
    rage_DebugLog("ENTER pongPlayer::Deactivate()");
    if (!player->m_bActivated) {
        rage_DebugLog("pongPlayer::Activate() - creature already deactivated");  // [sic]
        return;
    }
    player->m_bActivated = 0;
    rage_DebugLog("pongPlayer::Deactivate() - SetLocalRemoteStatus()");
    player->m_isRemote = 0;

    rage_DebugLog("pongPlayer::Deactivate() - UnRegisterMessages()");
    UnregisterMessageSink(SinkOf(player, 4));
    pongCreature* const creature = player->m_creature;
    pongBlender* const blender = creature->m_blender;
    if (blender->m_pSwingBlender) {
        UnregisterMessageSink(SinkOf(blender->m_pSwingBlender, 4));
        UnregisterMessageSink(SinkOf(blender, 4));
    }
    if (creature->m_lookAtController)
        UnregisterMessageSink(SinkOf(creature->m_lookAtController, 0));
    UnregisterMessageSink(player->m_pReticle);

    if (const pongCreature* owner = player->m_creature) {
        rage_DebugLog("pongPlayer::Deactivate() - StopClothThreads()");
        for (int which = 0; which < 2; ++which) {
            if (fxCloth* part = SimulatedPart(owner, which))
                part->StopThread();
        }
    }
    rage_DebugLog("pongPlayer::Deactivate() - RemoveCreatureFromLevel()");
    pongPlayer_RemoveFromLevel(player);
    rage_DebugLog("EXIT pongPlayer::Deactivate()");
}

/** pongPlayer_AddToLevel @ 0x8218E890 | size: 0x90 (was game_E890) */
void pongPlayer_AddToLevel(pongPlayer* player) {
    pongCreature_EnlargeBound(player->m_creature);
    for (int32_t i = 0; i < player->m_accessoryCount; ++i)
        Accessory(player, i)->AddToSimulator();

    if (const fxBoobs* const boobs = player->m_pBoobs) {
        rage::phSimulator* const simulator = rage::phSimulator_Current();
        GuestPtr<uint32_t>(simulator->m_pEntries)[simulator->m_entryCount] = phGuestAddress(boobs->m_pSpring);
        ++simulator->m_entryCount;
        simulator->AddCollider(boobs->m_pCollider);
    }
}

/** pongPlayer_RemoveFromLevel @ 0x8218E920 | size: 0x188 (was game_E920) */
void pongPlayer_RemoveFromLevel(pongPlayer* player) {
    rage::phSimulator* const simulator = rage::phSimulator_Current();
    pongCreature* const creature = player->m_creature;
    if (creature->m_type->m_fragType != nullptr)
        creature->m_instance->Remove();
    creature->m_skeleton->m_rootTransform = nullptr;

    for (int32_t i = 0; i < player->m_accessoryCount; ++i) {
        const fxBoneSpringAnim* const accessory = Accessory(player, i);
        for (fxBoneSpringAnimSpring* spring : accessory->m_springs) {
            simulator->RemoveEntry(spring);
            simulator->RemoveInstance(LevelIndex(GuestPtr<void>(spring->m_pCollider->m_pInstance)));
        }
    }
    if (const fxBoobs* const boobs = player->m_pBoobs) {
        simulator->RemoveEntry(boobs->m_pSpring);
        simulator->RemoveInstance(LevelIndex(GuestPtr<void>(boobs->m_pCollider->m_pInstance)));
    }
}

// ── Reset ───────────────────────────────────────────────────────────────────

/** pongPlayer_Reset @ 0x8218BEE0 | size: 0x7AC (was pongPlayer_BEE0_g). Back to how a player is before a point. */
void pongPlayer_Reset(pongPlayer* player, bool isFullReset) {
    g_unk825C8104 = -3.40282347e+38f;
    if (isFullReset) {
        player->m_isRemote = -1;
        player->m_networkIndex = -1;
    }
    player->m_pMessageHandler->Reset();
    phUpdateObject& object = *player->m_creature;
    object.Reset(rage::phLevel_Current(), rage::phSimulator_Current());
    player->UpdateAlpha();

    pongBallHitData* const shot = ShotEntry(player->m_inputSlotIdx);
    shot->Unlock();
    shot->Reset();
    shot->Lock();

    pongServeMeter* const meter = player->m_pServeMeter;
    meter->Clear();
    meter->m_isWaitingForRelease = 0;

    player->m_creature->m_isVisible = !g_optionNoPlayerDraw.IsSet();
    static_cast<pongPaddle*>(player->m_pPaddle)->m_isVisible = 1;

    if (player->m_hasQueuedSwing || player->m_creature->m_isSwingQueued) {
        player->m_hasQueuedSwing = 0;
        player->m_creature->SetSwingQueued(false);
    }
    if (player->m_playMode != PLAY_MODE_EMOTE) {
        if (MatchSlots()->m_controlModes[player->m_inputSlotIdx] == gdGameData::CONTROL_CPU
                || pongPlayer_IsInAIBattle(player)) {
            aiPlayer* const ai = player->m_pActionState;
            ai->m_reactionStart    = 0.0f;
            ai->m_unk4E3           = 0;
            ai->m_reactionTime     = 0.0f;
            ai->m_hasReadyPosition = 0;
            ai->m_isCatchPositionChosen = 0;
        }
    }
    player->m_playMode = PLAY_MODE_EMOTE;
    pongCreature_SetPlayMode(player->m_creature, PLAY_MODE_EMOTE);
    static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pMatchCamera->m_moveModes[player->m_inputSlotIdx] = player->m_playMode;
    pongPlayer_ShowAccessories(player, 0);
    player->EndTrails(1);
    pongSwingTracker* const tracker = player->m_pSwingTracker;
    tracker->m_gridA.Clear();
    tracker->m_gridB.Clear();

    player->m_isServeCharging = 0;
    player->m_isServeSpinReleased = 0;
    if (player->m_pStrings) {
        for (fxString* string : player->m_pStrings->m_strings)
            string->Reset();
    }
    if (player->m_pHair) {
        for (fxHair* hair : player->m_pHair->m_hairs)
            hair->Reset();
    }
    for (int32_t i = 0; i < player->m_accessoryCount; ++i)
        Accessory(player, i)->Reset();
    if (player->m_pBoobs)
        player->m_pBoobs->Reset();
    for (fxTrail* trail : player->m_pTrails) {
        if (trail)
            trail->Reset();
    }

    pongCreature* const creature = player->m_creature;
    player->m_strength       = 1.0f;
    player->m_trailSwingType = 0;
    player->m_accuracy       = 1.0f;
    player->m_isSwingPending = 0;
    player->m_swingStrengthX = 0.0f;
    player->m_isServeReminderDone = 0;
    player->m_swingStrengthY = 0.0f;
    player->m_hasQueuedSwing = 0;
    if (creature->m_isSwingQueued) {
        rage_DebugLog("Player %d is dequeueing a swing", creature->m_playerIndex);
        creature->m_isSwingQueued = 0;
    }
    player->m_isButtonSwingEnabled = 1;
    player->m_pActionState->Reset();
    player->m_serveLockTime = 0.0f;
    player->m_serveLockReason = 0;
    player->m_serveSpinLeft = 0.0f;
    player->m_serveSpinRight = 0.0f;
    player->m_unk18C9 = 0;
    player->m_serveSpinUp = 0.0f;
    player->m_unk18C8 = 0;
    player->m_serveSpinDown = 0.0f;
    player->m_isServeTossed = 0;
    player->m_swingTypeStartTime = 0.0f;
    player->m_isSoftShotPressed = 0;
    player->m_maxSpinStick = 0.0f;
    player->m_isSoftShotReleased = 0;
    player->m_preServeStartTime = g_kFloatMinusOne;
    player->m_isSpinStickUsed = 0;
    player->m_spinCost = 0.0f;
    player->m_hasReachedBall = 0;
    player->m_serveSpinTime = 0.0f;
    player->m_rememberedStickX = 0.0f;
    player->m_isServeReady = 0;
    player->m_rememberedStickY = 0.0f;
    player->m_isOTTZone = 0;
    player->m_spinChargeLeft = 0.0f;
    player->m_isStickReleasable = 0;
    player->m_spinChargeRight = 0.0f;
    player->m_isSpinUpPressed = 0;
    player->m_spinChargeUp = 0.0f;
    player->m_isSpinDownPressed = 0;
    player->m_spinChargeDown = 0.0f;
    player->m_isSpinLeftPressed = 0;
    player->m_isSpinRightPressed = 0;
    player->m_isServeMeterSideKnown = 0;
    if (!static_cast<const pongShell*>(g_pShell)->m_bClearColor)
        pongPlayer_SetSide(player, MatchSlots()->m_bFarSide[player->m_inputSlotIdx]);
    player->m_pReticle->m_isVisible = 1;
    player->m_isServeStarted.Flush();

    const uint8_t side = MatchSlots()->m_bFarSide[player->m_inputSlotIdx];
    player->m_isInSwPInit = 0;
    pongSwingTracker* const grids = player->m_pSwingTracker;
    grids->m_gridA.Initialize(side, 1);
    grids->m_gridB.Initialize(side, 0);
    player->m_rememberedStickX = 0.0f;
    player->m_rememberedStickY = 0.0f;
    player->m_isAutoServing = 0;
    player->m_standingStartTime = 0.0f;
    player->m_serveSpin = 0.0f;
    player->m_isStickRemembered = 0;
    player->m_isServeMeterWanted = 0;
    player->m_serveDelay = 0.0f;
    player->m_isServeButtonUsed = 0;
    player->m_serveSpinTime = 0.0f;
    player->m_hasHitInSwing = 0;
    player->m_spinWheelSpeed = 10.0f;  // @ 0x825C8A50
    player->m_isAimingSwing = 0;
    player->m_stickHoldTime = 0.0f;
    player->m_unk19EC = 0;
    for (uint32_t offset = 0x40; offset < 0x1C0; offset += 0x40)
        SetIdentity(&FieldAt<float[4]>(player, offset));
    player->m_footSounds.Reset();
    player->m_serveSpinFactor = 0.0f;
    player->m_isSpinBlocked = 0;
    player->m_movedMessageAmount = 0.0f;
    player->m_isChoosingSwingType = 0;
    player->m_isSwingInputLocked = 0;
    player->m_standingFrames = -1;
    player->m_creature->m_mover->m_flags |= 1;
    player->m_isPoseNew[0] = 1;
    player->m_isPoseNew[1] = 1;
}

/** pongPlayer_PostUpdate @ 0x8218CE00 | size: 0x104. Drives the hair and stores the pose for a replay. */
void pongPlayer_PostUpdate(pongPlayer* player, bool isReplay, bool updateHair) {
    if (!player->m_bActivated) {
        rage_DebugLog("pongPlayer::PostUpdate() - player is not active");
        return;
    }
    const pongCreature* const creature = player->m_creature;
    if (updateHair && player->m_pHair && !g_optionNoPonytail.IsSet()) {
        player->m_pHair->UpdatePose(reinterpret_cast<AnimFrame*>(&creature->m_blender->m_animFrame),
                                    creature->m_skeleton);
    }
    if (isReplay)
        return;
    gdReplayMgr* const replayMgr = g_pReplayMgr;
    const int32_t slot = creature->m_playerIndex;
    if (replayMgr->IsPlayerDue(slot)) {
        replayMgr->RecordPlayer(slot,
                                reinterpret_cast<const rage::cmVec4*>(&creature->m_instance->m_matrix.row[3]),
                                reinterpret_cast<const AnimFrame*>(&creature->m_blender->m_animFrame),
                                g_pCharEmotionManager->m_players[slot].m_sweat);
    }
}
