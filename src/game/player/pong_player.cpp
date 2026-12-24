/**
 * pong_player.cpp — pongPlayer lifetime, per-frame update and swing decision
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The rest of the class lives beside this file:
 *   pong_player_state.cpp          state queries and the animation update
 *   pong_player_recovery.cpp       the serve blender
 *   pong_player_swing.cpp          swing input, swing strength, court bounds
 *   pong_player_grid.cpp           3x3 grid of swing targets on the table
 *   pong_player_swing_tracker.cpp  object at +0x1EC that owns two such grids
 *   pong_player_shot.cpp           shot targets, serves and their messages
 *   pong_player_physics.cpp        movement and collision helpers
 *   pong_player_input.cpp          button and stick input
 *   pong_player_net.cpp            synced values and network dirty flags
 *   pong_player_helpers.cpp        functions named after the player whose
 *                                  object is some other type
 */

#include "pong_player_internal.hpp"
#include "graphics/fx_ball_trail.hpp"
#include "graphics/fx_reticle.hpp"
#include "anim/pcr_swing.hpp"
#include "game/data/gd_cr_data.hpp"
#include "pong_blender.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/camera/pong_camera.hpp"
#include "game/camera/match_camera.hpp"
#include "game/drill/pong_drill.hpp"
#include "game/creature/locomotion_controller.hpp"
#include "game/match/gm_logic.hpp"
#include "game/match/swing_practice.hpp"

using namespace pongGuest;

extern const float g_kOneMinusAlpha;  // @ 0x8202CFE8  0.1

extern uint32_t g_messageSinkCount;     // @ 0x825F3864
extern void*    g_messageSinks[256];    // @ 0x825F3868
extern uint32_t g_messageSinkGroups[];  // @ 0x825F3968
extern uint8_t  g_messageSinkTargets[];  // @ 0x825F3A68

extern void pongPlayer_Destruct(pongPlayer* player);                        // @ 0x8218B410
extern "C" void rage_free(void* memory);                                        // @ 0x820C00C0
extern void pongMover_UpdateVelocity(void* physicsBound);                   // @ 0x820CA080 (was phBoundCapsule_A080_g)
extern void gdBallPredictManager_BlendToTarget(void* queue);                // @ 0x821D3410 (was pongLerpQueue_3410_g)
extern void pongCreature_UpdateReplay(void* creature);                      // @ 0x820C59C0 (was pongCreature_59C0_g)
extern void pongCreature_SetPlayMode(pongCreature* creature, int32_t playMode);  // @ 0x820C6CF8
extern void* g_pMatchData;                                                  // @ 0x825EAB2C
extern void* g_pCameraMgr;                                                  // @ 0x8260641C

/**
 * pongPlayer::ScalarDtor @ 0x8218B3C0 | size: 0x50
 *
 * Deleting destructor (vtable slot 0): runs the destructor body and frees the
 * object when bit 0 of `flags` is set.
 */
void pongPlayer::ScalarDtor(int flags) {
    pongPlayer_Destruct(this);
    if (flags & 1)
        rage_free(this);
}

/**
 * pongPlayer::IsMatchSlotValid @ 0x8218EDB0 | size: 0x5C
 *
 * Vtable slot 1. True when this player's control mode is 1 and a player
 * record is assigned to its slot.
 */
bool pongPlayer::IsMatchSlotValid() const {
    return MatchSlots()->m_controlModes[m_inputSlotIdx] == gdGameData::CONTROL_HUMAN
        && PlayerRecordIndex(m_inputSlotIdx) != -1;
}

/**
 * pongPlayer::Update @ 0x8218CF08 | size: 0x28
 *
 * Vtable slot 3. Runs the real update (slot 4) on an active player.
 */
void pongPlayer::Update() {
    if (!m_bActivated) {
        rage_DebugLog("pongPlayer::Update() - player is not active");
        return;
    }
    CallVirtual(this, 4);
}

/**
 * pongPlayer::UpdateReplay @ 0x8218E178 | size: 0x64
 *
 * Vtable slot 8. Replay version of the update.
 */
void pongPlayer::UpdateReplay() {
    if (!m_bActivated) {
        rage_DebugLog("pongPlayer::UpdateReplay() - player is not active");
        return;
    }
    pongCreature_UpdateReplay(m_creature);
    UpdatePaddleMatrix();
}

/**
 * pongBlender_SelectSwing @ 0x820CBF18 (was pongPlayer_BF18_g) | size: 0x3A4
 *
 * Picks the swing to play and stores the outcome at blender +0xAC, which
 * is also the return value:
 *   0  a swing was selected
 *   1  set on entry when `reselect` is true; seen by the caller only if set
 *   2  selected, but held back by a flag of the swing or by 0x820CC2C0
 *   3  refused: a swing or a serve is in progress
 *   4  refused: a junk swing is in progress
 *   5  no swing could be selected
 *
 * Bit 0x10 of the flags chooses the side, bits 0x2 and 0x4 the kind. When the
 * swing of that kind is not ready, the kind-0 swing of the same side is tried.
 */
int32_t pongBlender_SelectSwing(pongPlayer* state, const uint32_t* swingFlags,
                                float strength, bool reselect) {
    if (reselect)
        state->m_swingSelectResult = 1;

    if (state->IsSwinging() || state->IsServing()) {
        rage_DebugLog("Can't start swing because we're already swinging or serving");
        return state->m_swingSelectResult = 3;
    }
    if (state->IsJunkSwinging()) {
        rage_DebugLog("Can't start swing because we're junk swinging");
        return state->m_swingSelectResult = 4;
    }

    if (reselect) {
        pcrSwingSolver* const byKindAndSide[6] = {
            state->m_pSwingSolvers[1], state->m_pSwingSolvers[0],
            state->m_pSwingSolvers[3], state->m_pSwingSolvers[2],
            state->m_pSwingSolvers[4], state->m_pSwingSolvers[4],
        };
        const uint32_t flags = swingFlags[0];
        const int side = (flags & 0x10) ? 0 : 1;
        const int kind = (flags & 0x2) ? 1 : (flags & 0x4) ? 2 : 0;

        state->m_pSelectedSolver = byKindAndSide[kind * 2 + side];
        if (state->m_pSelectedSolver->Select(swingFlags, strength, false, false))
            state->m_swingSelectResult = 0;

        SwingPlan* const selectedPlan = &state->m_pSelectedSolver->m_plan;
        if (kind != 0 && !SwingPlan_CanHitBall(selectedPlan)) {
            pcrSwingSolver* const fallback = byKindAndSide[side];
            if (fallback->Select(swingFlags, strength, kind == 1, kind == 2)) {
                if (state->m_swingSelectResult == 1
                    || fallback->m_plan.IsBetterThan(selectedPlan))
                    state->m_pSelectedSolver = fallback;
                state->m_swingSelectResult = 0;
            }
        }
    }

    if (state->m_swingSelectResult != 0)
        return state->m_swingSelectResult = 5;

    const int32_t player = static_cast<const pongBlender*>(state)->PlayerIndex();
    if ((MatchSlots()->m_controlModes[player] == gdGameData::CONTROL_HUMAN
         && (state->m_pSelectedSolver->m_plan.m_flags & SwingPlan::kInTime))
        || pongBlender_MustQueueSwing(static_cast<pongBlender*>(state), &state->m_pSelectedSolver->m_plan))
        return state->m_swingSelectResult = 2;

    pongBlender_StartSwing(static_cast<pongBlender*>(state));
    return state->m_swingSelectResult = 0;
}

/**
 * pongPlayer_SetPlayMode @ 0x82195C00 (was pongPlayer_5C00_g) | size: 0x14C
 *
 * Changes the play mode. Every mode but 1 first drops the creature's queued
 * swing. A real change clears the action state of a player that is not driven
 * by a record (or that pongPlayer_IsInAIBattle accepts). The mode then goes to
 * the creature and to the table at *0x8260641C.
 */
void pongPlayer_SetPlayMode(pongPlayer* player, int32_t playMode) {
    if (playMode != PLAY_MODE_RALLY && (player->m_hasQueuedSwing || player->m_creature->m_isSwingQueued)) {
        player->m_hasQueuedSwing = 0;
        player->m_creature->SetSwingQueued(false);
    }

    if (player->m_playMode != playMode
        && (MatchSlots()->m_controlModes[player->m_inputSlotIdx] == gdGameData::CONTROL_CPU
            || pongPlayer_IsInAIBattle(player))) {
        void* actionState = player->m_pActionState;
        FieldAt<uint8_t>(actionState, 0x4E3) = 0;
        FieldAt<float>(actionState, 0x4E4)   = g_kFloatZero;
        FieldAt<uint8_t>(actionState, 0x3D)  = 0;
        FieldAt<float>(actionState, 0x4E8)   = g_kFloatZero;
        FieldAt<uint8_t>(actionState, 0x4E2) = 0;
    }

    player->m_playMode = playMode;
    pongCreature_SetPlayMode(player->m_creature, playMode);

    static_cast<pongCameraMgr*>(g_pCameraMgr)->m_pMatchCamera->m_moveModes[player->m_inputSlotIdx] = player->m_playMode;

    const bool disable = playMode == PLAY_MODE_NONE || playMode == PLAY_MODE_SERVE || playMode == PLAY_MODE_RESTING
                      || playMode == PLAY_MODE_WAITING || playMode == PLAY_MODE_EMOTE;
    pongPlayer_ShowAccessories(player, disable ? 0 : 1);
}

/**
 * pongPlayer::EndTrails @ 0x821987B0 | size: 0x90 (was UpdateCreatureSlotAnims)
 *
 * Goes over the trails that have points. With resetFlag set they are cleared at
 * once, otherwise they start to fade out.
 */
void pongPlayer::EndTrails(uint8_t resetFlag) {
    m_trailSwingType = 0;

    for (fxTrail* trail : m_pTrails) {
        if (!trail || trail->m_count <= 0)
            continue;

        if (resetFlag) {
            trail->Reset();
        } else {
            trail->m_fadeTime       = trail->m_pData->m_fadeOutTime;
            trail->m_fadeStartScale = trail->m_lengthScale;
        }
    }
}

/**
 * pongPlayer::RegisterMessageSinks @ 0x8218BB38 | size: 0xA4 (was RegisterDebugDrawEntries)
 *
 * Appends up to three objects to the list of message sinks: the reticle at
 * +0x1840, the look-at controller of the creature if it has one, and this
 * player. Objects are registered by their second base, 4 bytes into them.
 */
void pongPlayer::RegisterMessageSinks() {
    uint32_t count = g_messageSinkCount;
    const auto append = [&count](void* object, uint32_t type) {
        g_messageSinks[count]     = object;
        g_messageSinkGroups[count]    = type;
        g_messageSinkTargets[count] = 128;
        ++count;
    };

    append(static_cast<pongMessageSink*>(m_pReticle), 0x407);
    if (m_creature->m_lookAtController)
        append(m_creature->m_lookAtController, 15);
    append(&m_flags, 0x6A7);

    g_messageSinkCount = count;
}

/**
 * pongPlayer::UpdatePaddleMatrix @ 0x82194C08 | size: 0xA8 (was UpdateOpponentBoundTransform)
 *
 * Puts the paddle where the attachment of the character holds it, in its matrix
 * at +0x20.
 */
void pongPlayer::UpdatePaddleMatrix() {
    if (!m_creature)
        return;

    const pongBlender* state = m_creature->m_blender;
    void* record = plrPlayerMgr_GetCharData(g_pGameData, static_cast<uint32_t>(state->PlayerIndex()));
    const gdCrData* data = ReadGuestPtr<gdCrData>(record, 0x2C);

    vec3 matrix[4];
    data->m_attachments[gdCrData::ATTACHMENT_PADDLE]->GetPropMatrix(
        reinterpret_cast<phMat44*>(matrix), static_cast<AnimSkeleton*>(state->m_pSkeleton));

    vec3* destination = reinterpret_cast<vec3*>(static_cast<uint8_t*>(m_pPaddle) + 0x20);
    for (int row = 0; row < 4; ++row)
        destination[row] = matrix[row];
}

/**
 * pongPlayer_IsServing @ 0x8218C690 | size: 0x118 (was game_C690)
 *
 * In training only slot 0 serves, and only in the two drills for the serve.
 * Otherwise the match data tell. (For a spectator the original also casts the
 * logic and does not use the result.)
 */
bool pongPlayer_IsServing(const pongPlayer* player) {
    switch (g_gameLogicType) {
    case GAME_LOGIC_MATCH:
    case GAME_LOGIC_SPECTATOR:
        return FieldAt<int32_t>(g_pMatchData, 0x128) == player->m_inputSlotIdx;
    case GAME_LOGIC_TRAINING: {
        const int32_t drill = static_cast<const gmLogicSwingPractice*>(g_pGameLogic)->m_drill;
        return player->m_inputSlotIdx == 0 && (drill == DRILL_SERVE_METER || drill == DRILL_SERVE_AIM);
    }
    default:
        return false;
    }
}
