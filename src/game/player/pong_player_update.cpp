/**
 * pong_player_update.cpp — What a player does in every frame
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Update1 comes before the physics of the frame and Update2 after it; the
 * names are from the debug strings.
 */

#include "pong_player_internal.hpp"
#include "pong_blender.hpp"

#include "game/data/gd_cr_data.hpp"
#include "game/pong_lerp_queue.hpp"
#include "physics/ph_bound_layout.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/grc_setup_types.h"

#include <cmath>

using namespace pongGuest;

struct pongCreature;

extern void*    g_pPongNet;                // @ 0x8271A328
extern void*    g_pScreenCaptureMgr;       // @ 0x8271A344
extern void*    lbl_8271A398;              // @ 0x8271A398  settings of the effects
extern void*    g_charViewData_ptr;        // @ 0x8271A2F0
extern void*    g_pLevelDataManager;       // @ 0x8271A310
extern void*    g_pLevelMgr;               // @ 0x82606564
extern void*    g_pAudioManager;           // @ 0x82606410
extern void*    lbl_8260639C;              // @ 0x8260639C  network coordinator
extern int32_t  g_unk825C9A2C;             // @ 0x825C9A2C
extern uint8_t  g_unk8260642F;             // @ 0x8260642F
extern const char* g_optionNoPonytail[];   // @ 0x825CAF68
extern const char* g_unkOption825CAF2C[];  // @ 0x825CAF2C  turns the serve time limit off
extern float    g_gameTime;                // @ 0x825CAECC  seconds
extern uint32_t g_prngState[2];            // @ 0x825CA2C8  value, carry

extern void PostGameMessagef(int messageId, int flags, const char* format, ...);  // @ 0x8225E480

// Not decompiled.
extern void pongPlayer_StartSwing(pongPlayer* player);             // @ 0x82190ED8
extern void pongPlayer_0388_g(void* aiPlayer);                     // @ 0x821A0388
extern void pongPlayer_5ED8_g(pongPlayer* player);                 // @ 0x82195ED8
extern void pongPlayer_0988_g(pongPlayer* player);                 // @ 0x82190988
extern void pongPlayer_9390_g(void* unk, bool isRunning, float unk1960, int32_t slot, bool isUnseen);  // @ 0x82199390
extern void pongPlayer_72B0_g(void* unk, float seconds);           // @ 0x821A72B0
extern void game_5E68(void* creature);                             // @ 0x820C5E68
extern void phBoundOTGrid_4DC0_g(pongPlayer* player);              // @ 0x82194DC0
extern void pongPlayer_EAA8_g(pongPlayer* player, void* collider);  // @ 0x8218EAA8  puts the ball into the hand
extern void* pongPlayer_25C8_g(pongPlayer* player);                // @ 0x821925C8
extern bool game_4CB0(pongPlayer* player, float* outTime);         // @ 0x82194CB0  match time of the hit
extern void game_3338(void* stringList, float timeStep);           // @ 0x82383338
extern void phBoundCapsule_F260_g(void* hair);                     // @ 0x820FF260
extern void LocomotionStateAnim_3C58_g(void* accessory);           // @ 0x82383C58
extern void game_27D8(void* object);                               // @ 0x823827D8
extern void LocomotionStateAnim_BBA8_g(void* dof, float unused, void* skeleton);  // @ 0x8224BBA8
extern void* pg_C2A0_g(void* levelDataManager, int32_t level);     // @ 0x821DC2A0
extern void game_BC38(void* levelData, bool isFarSide);            // @ 0x821DBC38
extern int32_t pg_2C08_g(const void* audio);                       // @ 0x821B2C08
extern "C" void* pongPlayer_E000_g(pongPlayer* playerState);       // @ 0x820CE000

namespace {

constexpr float kTimeBasePeriod = 2.00501251e-08f;  // @ 0x8202D998  seconds of one tick
constexpr float kFrameTime      = 1.0f / 60.0f;     // @ 0x825CAF0C
constexpr float kSecondsPerClipFrame = 1.0f / 30.0f;  // @ 0x82079BB8
constexpr int   kFootCount = 2;

bool IsInPlay(const pongPlayer* player) {
    return player->m_playMode == 6 || player->m_playMode == 5 || player->m_playMode == 1;
}

const gdBallPredictData* BallPath() {
    return ReadGuestPtr<gdBallPredictData>(g_pBallPredictManager, 0x14);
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

float NextRandomFraction() {
    const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(product);
    g_prngState[1] = static_cast<uint32_t>(product >> 32);
    return static_cast<float>(g_prngState[0] & 0x7FFFFF) * 1.1920929e-07f;
}

}  // namespace

// ── The two updates ─────────────────────────────────────────────────────────

/** pongPlayer_Update1 @ 0x8218CF30 | size: 0x2D0 */
void pongPlayer_Update1(pongPlayer* player) {
    if (!player->m_bActivated) {
        nop_8240E6D0("pongPlayer::Update1() - player is not active");
        return;
    }
    const int64_t ticks = static_cast<int64_t>(
        __mftb() - FieldAt<uint64_t>(ReadGuestPtr<void>(g_pPongNet, 0x14), 0x48));
    pongPlayer_72B0_g(player->_pad1F8, static_cast<float>(static_cast<double>(ticks)) * kTimeBasePeriod);
    pongPlayer_UpdateServeAndHit(player);

    const int32_t controlMode = MatchSlots()->m_controlMode[player->m_inputSlotIdx];
    if (controlMode == 0 || player->m_unk1988 || pongPlayer_5B60_gen(player)) {
        pongPlayer_0388_g(player->m_pActionState);
        player->m_pOpponent->UpdatePhysicsAndSwingInput();
    } else if (controlMode == 2) {
        CallVirtual(player->m_pMessageHandler, 2);
        player->m_pOpponent->UpdatePhysicsAndSwingInput();
    } else {
        player->m_pOpponent->UpdatePhysicsAndSwingInput();
        if (player->m_unk198C > 0)
            pongPlayer_5ED8_g(player);
    }

    const bool isLocalGame = g_unk825C9A2C == 0 && FieldAt<int32_t>(lbl_8260639C, 0x0C) == 2;
    const bool isRunning   = IsInPlay(player) && !player->m_unk196C;
    const bool isUnseen    = isRunning && !FieldAt<uint8_t>(g_pShell, 0x1EF) && !FieldAt<uint8_t>(g_pScreenCaptureMgr, 0x18);
    if (MatchSlots()->m_unk014 <= 0) {
        pongPlayer_9390_g(reinterpret_cast<uint8_t*>(player) + 0x185C, isRunning, player->m_unk1960,
                          player->m_inputSlotIdx, isUnseen);
    }
    pongPlayer_UpdateUnk1954(player, isLocalGame || !isRunning);
    if (pongPlayer_CheckServeTimeout(player))
        player->m_unk1988 = 1;
    // Slot 7 of the creature's phUpdateObject steps the animation.
    CallVirtual(reinterpret_cast<uint8_t*>(player->m_pOpponent) + 0x10, 7);
}

// pongPlayerShaderParams::UpdateParams, written out in 0x8218D200. The name is from its debug string.
__attribute__((always_inline)) inline void pongPlayerShaderParams::UpdateParams() {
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
        m_unk34 = static_cast<const float*>(g_charViewData_ptr)[m_player->m_inputSlotIdx * 4 + 3];
    else
        nop_8240E6D0("pongPlayerShaderParams::UpdateParams() called before m_player is set!");
}

/** pongPlayer_Update2 @ 0x8218D200 | size: 0x250 (was pongPlayerShaderParams_UpdateParams) */
void pongPlayer_Update2(pongPlayer* player) {
    if (!player->m_bActivated) {
        nop_8240E6D0("pongPlayer::Update2() - player is not active");
        return;
    }
    if (player->m_unk18B9)
        pongPlayer_StartSwing(player);
    game_5E68(player->m_pOpponent);
    phBoundOTGrid_4DC0_g(player);
    pongPlayer_UpdateAttachments(player);
    pongPlayer_UpdateFootSounds(player);
    pongPlayer_E038(player);

    // The hand holds the ball after the hit and before a serve.
    float hitTime = 0.0f;
    const int32_t mode = player->m_playMode;
    const bool isAfterHit = mode == 1
                         && !(player->IsLocomotionReady() && game_4CB0(player, &hitTime)
                              && hitTime >= FieldAt<float>(g_pongMatchTiming, 0x30));
    const bool isBeforeServe = BallSampleCount() == 0 && mode != 4 && !player->m_pOpponent->IsActionComplete();
    const bool isFlagSet = isAfterHit || isBeforeServe;
    if (void* object = ReadGuestPtr<void>(ReadGuestPtr<void>(player->m_pOpponent, 0x24), 0x04)) {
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
    const pongPlayer* const creature = player->m_pOpponent;
    const void* const remote = player->m_pMessageHandler;
    const bool isRemote = FieldAt<int32_t>(remote, 0x60) == 1;
    const float now = FieldAt<float>(g_pongMatchTiming, 0x30);

    if (player->m_playMode == 3) {
        if (isRemote) {
            const void* movement = creature->m_pPlayerState->m_pSwingData;
            if (player->m_unk17EC == 2 && FieldAt<int32_t>(movement, 0x1C) == 0
                && FieldAt<int32_t>(movement, 0x24) == 3 && !FieldAt<uint8_t>(remote, 0x168)) {
                PostGameMessage(0x380C, MessageForPlayer(1, player) | 0x40, 0, nullptr);
            }
            return;
        }
        if ((ShotEntry(player->m_inputSlotIdx)->m_flags & 0x8000) == 0) {
            if (player->m_deferredCall.m_isPending)
                pongPlayer_UpdateServeMeter(player);
            if (player->m_pServeMeter->m_isStopped) {
                g_unk8260642F = 0;
                pongPlayer_UpdateServe(player);
            }
        } else if (player->m_pServeMeter->m_isStopRequested) {
            player->m_pServeMeter->Stop();
            player->m_pServeMeter->m_isStopRequested = 0;
        }
        if (!player->m_pServeMeter->m_isIdle)
            player->m_pServeMeter->Update(static_cast<int32_t>(player->m_unk19C8) == 100);
        return;
    }

    if (player->m_playMode == 1) {
        if (isRemote)
            return;
        if (const float* hitTime = static_cast<const float*>(pongPlayer_E000_g(creature->m_pPlayerState))) {
            const float previous = FieldAt<float>(g_pongMatchTiming, 0x34);
            if (*hitTime > 0.0f && now >= *hitTime && previous < *hitTime) {
                if (player->IsLocomotionReady() && BallSampleCount() > 1) {
                    PostGameMessage(MessageForPlayer(3, player), 0xC0, 0, nullptr);
                    nop_8240E6D0("=== Player %d hit the ball ===", player->m_inputSlotIdx);
                } else {
                    PostGameMessage(MessageForPlayer(5, player), 0xC0, 0, nullptr);
                    nop_8240E6D0("Player %d can't hit ball because:", player->m_inputSlotIdx);
                    if (BallSampleCount() <= 1)
                        nop_8240E6D0("\tNot enough ball predict samples");
                }
            }
        }
        if (player->m_unk19D7)
            pongPlayer_0988_g(player);
        return;
    }

    if (player->m_playMode == 4) {
        const pongRecoveryState* serve = creature->m_pPlayerState->m_pRecoveryState;
        const int32_t contactFrame = FieldAt<int32_t>(serve->m_pFollowAction, 0x1C);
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
    if (g_unkOption825CAF2C[1] != nullptr)
        return false;
    if (!static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)))
        return false;
    if (player->m_playMode != 2 && player->m_playMode != 3)
        return false;
    if (player->m_deferredCall.m_isPending)
        player->m_unk18BA = 1;

    const float elapsed = g_gameTime - player->m_unk18F8;
    if (!player->m_unk18BA && player->m_unk18F8 >= 0.0f && static_cast<double>(elapsed) > 6.6000000000000005) {
        if (FieldAt<uint8_t>(g_pGameData, 0x14D) && g_unk825C9A2C == 0) {
            const int32_t voice = pg_2C08_g(ReadGuestPtr<void>(g_pAudioManager, 0x90));
            PostGameMessagef(0x383D, 0xC0, "iii", 0x180A, -1, voice);
        }
        player->m_unk18BA = 1;
    }
    if (player->m_unk1D4 == 0 && player->m_unk18F8 >= 0.0f && elapsed > 10.0f) {
        player->m_unk18F8 = -1.0f;
        return true;
    }
    return false;
}

/**
 * pongPlayer_UpdateUnk1954 @ 0x82192818 | size: 0x138 (was game_2818)
 *
 * Moves +0x1954 and +0x1958 towards +0x1960, faster from far away. The first
 * goes ahead alone while the target rises and the second while it falls, except
 * after +0x195C or +0x195D was set: then both move together.
 */
void pongPlayer_UpdateUnk1954(pongPlayer* player, bool isActive) {
    if (!isActive)
        return;
    const float target = player->m_unk1960;
    const float rate = (std::fabs(player->m_unk1954 - target) + 1.0f) * 5.0f;
    constexpr float kStep = 0.005f;

    if (player->m_unk195C) {
        if (player->m_unk1954 < target) {
            player->m_unk1954 = __builtin_fmaf(rate, kStep, player->m_unk1954);
            player->m_unk1958 = player->m_unk1954;
        } else {
            player->m_unk1954 = target;
            player->m_unk1958 = target;
            player->m_unk1964 = target;
            player->m_unk195C = 0;
        }
        return;
    }
    if (player->m_unk195D) {
        if (player->m_unk1954 > target) {
            player->m_unk1954 = -__builtin_fmaf(rate, kStep, -player->m_unk1954);
            player->m_unk1958 = player->m_unk1954;
        } else {
            player->m_unk1954 = target;
            player->m_unk1958 = target;
            player->m_unk1964 = target;
            player->m_unk195D = 0;
        }
        return;
    }
    if (target > player->m_unk1964) {
        if (player->m_unk1954 < player->m_unk1958) {
            player->m_unk1954 = __builtin_fmaf(rate, kStep, player->m_unk1954);
        } else {
            player->m_unk1954 = player->m_unk1958;
            player->m_unk1964 = player->m_unk1958;
        }
    } else if (player->m_unk1958 > player->m_unk1954) {
        player->m_unk1958 = -__builtin_fmaf(rate, kStep, -player->m_unk1958);
    } else {
        player->m_unk1958 = player->m_unk1954;
        player->m_unk1964 = player->m_unk1954;
    }
}

// ── Body ────────────────────────────────────────────────────────────────────

/** pongPlayer_UpdateAttachments @ 0x8218D818 | size: 0x3C0 (was pongPlayer_D818_g) */
void pongPlayer_UpdateAttachments(pongPlayer* player) {
    player->UpdateOpponentBoundTransform();
    if (player->m_pOpponent->IsActionComplete() && BallSampleCount() == 0)
        pongPlayer_EAA8_g(player, pongPlayer_25C8_g(player));

    // Head, neck, ankles and toes, from +0x40 on.
    phMat44* matrix = &FieldAt<phMat44>(player, 0x40);
    for (int which = gdCrData::ATTACHMENT_HEAD; which < gdCrData::ATTACHMENT_COUNT; ++which, ++matrix) {
        if (!player->m_pOpponent)
            continue;
        const pongPlayerState* blender = player->m_pOpponent->m_pPlayerState;
        const gdCrData* data = ReadGuestPtr<gdCrData>(plrPlayerMgr_GetCharData(g_pGameData, blender->PlayerIndex()), 0x2C);
        data->m_attachments[which]->GetPropMatrix(matrix, static_cast<const AnimSkeleton*>(blender->m_pParent));
    }

    if (player->m_pClothes)
        game_3338(player->m_pClothes, g_cm_frameTime);
    const pongPartList* const hair = static_cast<const pongPartList*>(player->m_pHair);
    const bool hasHair = hair && g_optionNoPonytail[1] == nullptr;
    const bool hasAccessories = player->m_accessoryCount != 0;
    if (hasHair) {
        for (int32_t i = 0; i < hair->m_partCount; ++i)
            phBoundCapsule_F260_g(GuestPtr<void>(GuestPtr<uint32_t>(hair->m_pParts)[i]));
    }
    for (int32_t i = 0; i < player->m_accessoryCount; ++i)
        LocomotionStateAnim_3C58_g(GuestPtr<void>(static_cast<const uint32_t*>(player->m_pAccessories)[i]));
    if (player->m_unk181C)
        game_27D8(player->m_unk181C);

    if (hasAccessories && !hasHair) {
        // Reads the pose back from the skeleton.
        void* const skeleton = ReadGuestPtr<void>(player->m_pOpponent, 0xAC);
        const AnimFrame* frame = reinterpret_cast<const AnimFrame*>(&player->m_pOpponent->m_pPlayerState->m_unk020);
        for (int i = 0; i < frame->m_dofCount; ++i)
            LocomotionStateAnim_BBA8_g(frame->m_dofs[i], 0.0f, skeleton);
    }

    void* const trail = player->m_pCreatureSlots[0];
    if (!trail)
        return;
    CallVirtual(trail, 6);
    if (player->m_unk18AC >= 8 || FieldAt<float>(trail, 0x3C20) >= 0.0f) {
        // From the right elbow to the right wrist, in the last frame and in this one.
        const void* creature = player->m_pOpponent;
        const void* skeleton = ReadGuestPtr<void>(creature, 0xAC);
        const uint8_t* unk0C = ReadGuestPtr<uint8_t>(skeleton, 0x0C);
        const uint8_t* before = ReadGuestPtr<uint8_t>(ReadGuestPtr<void>(unk0C, 0x40), 0x14)
                              + (FieldAt<int32_t>(unk0C, 0x44) << 6) + 0x30;
        const uint8_t* now = ReadGuestPtr<uint8_t>(creature, 0xE0) + 0x30;
        const int32_t elbow = player->m_limbBones[0] << 6;
        const int32_t wrist = player->m_limbBones[1] << 6;
        const vec3 elbowBefore = FieldAt<vec3>(before, elbow);
        const vec3 wristBefore = FieldAt<vec3>(before, wrist);
        const vec3 elbowNow    = FieldAt<vec3>(now, elbow);
        const vec3 wristNow    = FieldAt<vec3>(now, wrist);
        CallVirtual(trail, 5, &elbowBefore, &elbowNow, &wristBefore, &wristNow);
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

    const bool isSettled = FieldAt<float>(player->m_pOpponent->m_pPlayerState, 0xA8) == 1.0f;
    if (isSettled && !feet.m_wasSettled) {
        for (int foot = 0; foot < kFootCount; ++foot) {
            for (int i = 0; i < 4; ++i)
                feet.m_previousPosition[foot][i] = positions[foot][i];
            feet.m_isPlanted[foot] = 1;
            feet.m_previousDistance[foot] = 0.0f;
        }
    }
    feet.m_wasSettled = isSettled;

    if (!player->m_pOpponent)
        return;
    pongPlayerState* const blender = player->m_pOpponent->m_pPlayerState;
    const bool isMoving = blender->m_pSwingData && FieldAt<uint8_t>(blender->m_pSwingData, 0x154);
    if (!(isMoving && isSettled && !static_cast<uint8_t>(pongBlender_D738(blender)))
        && !FieldAt<uint8_t>(lbl_8271A398, 0x1D0)) {
        return;
    }

    const bool isServing = player->m_playMode == 2;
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
        const void* const settings = lbl_8271A398;
        int sound = 0x1812;
        if (!isServing) {
            const float random = NextRandomFraction();
            const float chanceA = FieldAt<float>(settings, 0x1C4);
            if (random < chanceA)
                sound = 0x180E;
            else if (!(random < FieldAt<float>(settings, 0x1C8) + chanceA))
                sound = 0x1811;
        }
        if (g_gameTime - feet.m_lastSoundTime > FieldAt<float>(settings, 0x1CC)) {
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

/** pongPlayer_E038 @ 0x8218E038 | size: 0x140 (was game_E038). Also passes the side of the player on to the level. */
void pongPlayer_E038(pongPlayer* player) {
    const float target = FieldAt<uint8_t>(g_pGameData, player->m_inputSlotIdx * 0x24 + 0xC4) ? 1.0f : 0.0f;
    float value = player->m_unk1968;
    if (value < target) {
        value = __builtin_fmaf(kFrameTime, 10.0f, value);
        if (value > target)
            value = target;
    } else if (value > target) {
        value = -__builtin_fmaf(kFrameTime, 10.0f, -value);
        if (value < target)
            value = target;
    }
    player->m_unk1968 = ClampToRange(value, 0.0f, 1.0f);

    const bool isFarSide = pongPlayer_IsOnFarSide(player);
    const int32_t level = FieldAt<uint8_t>(g_pShell, 0x240) ? FieldAt<int32_t>(g_pLevelDataManager, 0x20)
                                                            : FieldAt<int32_t>(g_pLevelMgr, 0x14);
    game_BC38(pg_C2A0_g(g_pLevelDataManager, level < 0 ? 0 : level), isFarSide);
}

/** pongPlayer_IsOnFarSide @ 0x8218E5C8 | size: 0x78 (was game_E5C8) */
bool pongPlayer_IsOnFarSide(const pongPlayer* player) {
    if (!FieldAt<uint8_t>(g_pShell, 0x240))
        return MatchSlots()->m_side[player->m_inputSlotIdx] != 0;
    return !FieldAt<uint8_t>(g_pShell, 0x241)
        && FieldAt<float>(MatchSlots()->m_pTransform[player->m_inputSlotIdx], 0x30) < 0.0f;
}
