/**
 * pong_player.cpp — pongPlayer lifetime, per-frame update and swing decision
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The rest of the class lives beside this file:
 *   pong_player_state.cpp          state queries and the animation update
 *   pong_player_recovery.cpp       recovery clips after a serve or a swing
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
#include "anim/pcr_swing.hpp"
#include "game/data/gd_cr_data.hpp"
#include "pong_blender.hpp"

using namespace pongGuest;

extern const float g_kOneMinusAlpha;  // @ 0x8202CFE8  0.1

extern uint32_t g_messageSinkCount;     // @ 0x825F3864
extern uint32_t g_messageSinks[];       // @ 0x825F3868
extern uint32_t g_messageSinkGroups[];  // @ 0x825F3968
extern uint8_t  g_messageSinkTargets[];  // @ 0x825F3A68

extern void pongPlayer_Destruct(void* self);                                // @ 0x8218B410
extern "C" void rage_free(void* memory);                                        // @ 0x820C00C0
extern void phBoundCapsule_A080_g(void* physicsBound);                      // @ 0x820CA080
extern void pongLerpQueue_3410_g(void* queue);                              // @ 0x821D3410
extern void pongCreature_59C0_g(void* creature);                            // @ 0x820C59C0
extern void pongCreature_SetPlayMode(pongCreature* creature, int32_t playMode);  // @ 0x820C6CF8
extern void pongPlayer_BBE0_g(pongPlayer* player, int32_t enable);          // @ 0x8218BBE0
extern void* g_pMatchData;                                                  // @ 0x825EAB2C
extern void* lbl_8260639C;                                                  // @ 0x8260639C  network coordinator
extern int32_t g_unk825C9A2C;                                               // @ 0x825C9A2C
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
    return MatchSlots()->m_controlMode[m_inputSlotIdx] == 1
        && PlayerRecordIndex(m_inputSlotIdx) != -1;
}

/**
 * pongPlayer::Update @ 0x8218CF08 | size: 0x28
 *
 * Vtable slot 3. Runs the real update (slot 4) on an active player.
 */
void pongPlayer::Update() {
    if (!m_bActivated) {
        nop_8240E6D0("pongPlayer::Update() - player is not active");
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
        nop_8240E6D0("pongPlayer::UpdateReplay() - player is not active");
        return;
    }
    pongCreature_59C0_g(m_pOpponent);
    UpdateOpponentBoundTransform();
}

/**
 * pongPlayer::UpdatePhysicsAndSwingInput @ 0x820C5FB8 | size: 0x10C
 *
 * Steps the physics body and bound and the swing data, moves the bound by its
 * X/Z velocity (+0x38, +0x3C) for one frame, and publishes the body value at
 * +0x48 in the per-player score table. State code 7 lifts the court limits.
 */
void pongPlayer::UpdatePhysicsAndSwingInput() {
    CallVirtual(m_pPhysicsBody, 3, static_cast<void*>(static_cast<uint8_t*>(m_pPhysicsBody) + 0x10));
    phBoundCapsule_A080_g(m_pPhysicsBound);

    if (void* swingData = m_pPlayerState->m_pSwingData)
        CallVirtual(swingData, 1, g_cm_frameTime);

    const bool clampToCourt = m_swingInputResult != 7;
    const vec3 movement = {
        FieldAt<float>(m_pPhysicsBound, 0x38) * g_cm_frameTime,
        g_kFloatZero * g_cm_frameTime,
        FieldAt<float>(m_pPhysicsBound, 0x3C) * g_cm_frameTime,
        0.0f,
    };
    pongPlayer_B208_g(m_pPhysicsBound, &movement, clampToCourt);

    g_inputScoreByPlayer[m_swingInputSlot] = FieldAt<float>(m_pPhysicsBody, 0x48);
}

/**
 * pongPlayer_BF18_g @ 0x820CBF18 | size: 0x3A4
 *
 * Picks the swing to play and stores the outcome at player state +0xAC, which
 * is also the return value:
 *   0  a swing was selected
 *   1  set on entry when `reselect` is true; seen by the caller only if set
 *   2  selected, but held back by a flag of the swing or by 0x820CC2C0
 *   3  refused: a swing or a recovery is in progress
 *   4  refused: the swing phase is blocked
 *   5  no swing could be selected
 *
 * Bit 0x10 of the flags chooses the side, bits 0x2 and 0x4 the kind. When the
 * swing of that kind is not ready, the kind-0 swing of the same side is tried.
 */
int32_t pongPlayer_BF18_g(pongPlayer* state, const uint32_t* swingFlags,
                          float strength, bool reselect) {
    if (reselect)
        state->m_swingSelectResult = 1;

    if (state->IsSwingTimerActive() || state->IsRecovering()) {
        nop_8240E6D0("Can't start swing because we're already swinging or serving");
        return state->m_swingSelectResult = 3;
    }
    if (state->IsSwingPhaseBlocked()) {
        nop_8240E6D0("Can't start swing because we're junk swinging");
        return state->m_swingSelectResult = 4;
    }

    if (reselect) {
        pcrSwingSolver* const byKindAndSide[6] = {
            state->m_pSwingSlots[1], state->m_pSwingSlots[0],
            state->m_pSwingSlots[3], state->m_pSwingSlots[2],
            state->m_pSwingSlots[4], state->m_pSwingSlots[4],
        };
        const uint32_t flags = swingFlags[0];
        const int side = (flags & 0x10) ? 0 : 1;
        const int kind = (flags & 0x2) ? 1 : (flags & 0x4) ? 2 : 0;

        state->m_pSwingSubState = byKindAndSide[kind * 2 + side];
        if (state->m_pSwingSubState->Select(swingFlags, strength, false, false))
            state->m_swingSelectResult = 0;

        SwingPlan* const selectedPlan = &state->m_pSwingSubState->m_plan;
        if (kind != 0 && !pongPlayer_IsLocoStateReady(selectedPlan)) {
            pcrSwingSolver* const fallback = byKindAndSide[side];
            if (fallback->Select(swingFlags, strength, kind == 1, kind == 2)) {
                if (state->m_swingSelectResult == 1
                    || fallback->m_plan.IsBetterThan(selectedPlan))
                    state->m_pSwingSubState = fallback;
                state->m_swingSelectResult = 0;
            }
        }
    }

    if (state->m_swingSelectResult != 0)
        return state->m_swingSelectResult = 5;

    const int32_t player = static_cast<const pongPlayerState*>(state)->PlayerIndex();
    if ((MatchSlots()->m_controlMode[player] == 1
         && (state->m_pSwingSubState->m_plan.m_flags & SwingPlan::kInTime))
        || pongBlender_MustQueueSwing(static_cast<pongPlayerState*>(state), &state->m_pSwingSubState->m_plan))
        return state->m_swingSelectResult = 2;

    pongBlender_StartSwing(static_cast<pongPlayerState*>(state));
    return state->m_swingSelectResult = 0;
}

/**
 * pongPlayer::ProcessSwingDecision @ 0x820C7038 | size: 0x210
 *
 * Finds the swing target, selects a swing and acts on the result.
 *
 * @param swingFlags   passed to pongPlayer_BF18_g
 * @param reselect     passed to pongPlayer_BF18_g
 * @param cancelFirst  cancel the current swing before anything else
 * @param pTargetVec   explicit target; when null the target comes from the
 *                     swing data, or from the racket position while the input
 *                     poll returns non-zero
 */
void pongPlayer::ProcessSwingDecision(const uint32_t* swingFlags, bool reselect,
                                      bool cancelFirst, const vec3* pTargetVec) {
    pongLerpQueue_3410_g(g_pBallPredictManager);
    if (cancelFirst)
        m_pPlayerState->CancelSwing();

    float strength = g_kFloatZero;
    vec3  target   = {};
    if (pTargetVec) {
        target = *pTargetVec;
    } else if (static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)) == 0) {
        pongPlayer_ComputeSwingStrength(m_pPlayerState->m_pSwingData, g_kOneMinusAlpha,
                                        &strength, &target);
    } else {
        pongPlayer_GetRacketPosition(&target, m_pPhysicsBound);
    }

    game_D468(m_pPlayerState, &target);

    switch (pongPlayer_BF18_g(m_pPlayerState, swingFlags, strength, reselect)) {
    case 0:
        if (static_cast<uint8_t>(io_Input_poll_9D68(g_pGameData)) == 0) {
            pongSwingData* swingData = m_pPlayerState->m_pSwingData;
            pongPlayer_ComputeSwingStrength(swingData, g_kOneMinusAlpha, &strength, &target);
            swingData->m_swingStrength = strength;
            swingData->m_bTriggered    = 1;
            swingData->m_swingVec[0]   = target.x;
            swingData->m_swingVec[1]   = target.y;
            swingData->m_swingVec[2]   = target.z;
            swingData->m_swingVec[3]   = target._pad;
        } else if (pongSwingData* boundSwing = pongPlayer_GetBoundSwingData(m_pPhysicsBound)) {
            boundSwing->m_bAlternateInput = 1;
        }
        m_unk0C4 = 0;
        SetSwingActiveState(false);
        break;

    case 3:
    case 4:
        nop_8240E6D0("Player %d can't swing because a swing or junk swing is already in progress",
                     m_swingInputSlot);
        SetSwingActiveState(true);
        break;

    case 5:
        pongPlayer_ProcessSwingInput(this, g_kFloatZero);
        break;

    case 2:
        SetSwingActiveState(true);
        break;

    default:
        break;
    }
}

/**
 * pongPlayer::SetSwingActiveState @ 0x820C7C78 | size: 0x6C
 *
 * Sets the "swing queued" flag and logs the change.
 */
void pongPlayer::SetSwingActiveState(bool active) {
    if (m_bSwingActive == static_cast<uint8_t>(active))
        return;

    nop_8240E6D0(active ? "Player %d is queueing a swing" : "Player %d is dequeueing a swing",
                 m_swingInputSlot);
    m_bSwingActive = active;
}

/**
 * pongPlayer_SetPlayMode @ 0x82195C00 (was pongPlayer_5C00_g) | size: 0x14C
 *
 * Changes the play mode. Every mode but 1 first drops the opponent's queued
 * swing. A real change clears the action state of a player that is not driven
 * by a record (or that pongPlayer_5B60_gen accepts). The mode then goes to
 * the opponent and to the table at *0x8260641C.
 */
void pongPlayer_SetPlayMode(pongPlayer* player, int32_t playMode) {
    if (playMode != 1 && (player->m_unk18B8 || player->m_pOpponent->m_bSwingActive)) {
        player->m_unk18B8 = 0;
        player->m_pOpponent->SetSwingActiveState(false);
    }

    if (player->m_playMode != playMode
        && (MatchSlots()->m_controlMode[player->m_inputSlotIdx] == 0
            || pongPlayer_5B60_gen(player))) {
        void* actionState = player->m_pActionState;
        FieldAt<uint8_t>(actionState, 0x4E3) = 0;
        FieldAt<float>(actionState, 0x4E4)   = g_kFloatZero;
        FieldAt<uint8_t>(actionState, 0x3D)  = 0;
        FieldAt<float>(actionState, 0x4E8)   = g_kFloatZero;
        FieldAt<uint8_t>(actionState, 0x4E2) = 0;
    }

    player->m_playMode = playMode;
    pongCreature_SetPlayMode(reinterpret_cast<pongCreature*>(player->m_pOpponent), playMode);

    int32_t* modeTable = ReadGuestPtr<int32_t>(g_pCameraMgr, 0x30);
    modeTable[player->m_inputSlotIdx + 0x81] = player->m_playMode;

    const bool disable = playMode == 0 || playMode == 2 || playMode == 3
                      || playMode == 4 || playMode == 7;
    pongPlayer_BBE0_g(player, disable ? 0 : 1);
}

/**
 * pongPlayer::UpdateCreatureSlotAnims @ 0x821987B0 | size: 0x90
 *
 * Goes over the creature slots whose count at +0x14 is positive. With
 * resetFlag set it calls their virtual function 2, otherwise it reloads the
 * two floats at +0x3C20 and +0x3C24.
 */
void pongPlayer::UpdateCreatureSlotAnims(uint8_t resetFlag) {
    m_unk18AC = 0;

    for (void* slot : m_pCreatureSlots) {
        if (!slot || FieldAt<int32_t>(slot, 0x14) <= 0)
            continue;

        if (resetFlag) {
            CallVirtual(slot, 2);
        } else {
            FieldAt<float>(slot, 0x3C20) = FieldAt<float>(ReadGuestPtr<void>(slot, 0x3C28), 0x18);
            FieldAt<float>(slot, 0x3C24) = FieldAt<float>(slot, 0xB468);
        }
    }
}

/**
 * pongPlayer::SaveDrawData @ 0x8218E860 | size: 0x30
 *
 * Runs virtual function 1 of the draw object embedded at +0x10 of the draw data.
 */
void pongPlayer::SaveDrawData() {
    if (!m_unk024) {
        nop_8240E6D0("pongPlayer::SaveDrawData() - player is not active");
        return;
    }
    CallVirtual(static_cast<uint8_t*>(m_pDrawData) + 0x10, 1);
}

/**
 * pongPlayer::RegisterDebugDrawEntries @ 0x8218BB38 | size: 0xA4
 *
 * Appends up to three objects to the debug draw table: the one at +0x1840,
 * the opponent's debug object if it has one, and this player. Objects are
 * registered by their second base, 4 bytes into them.
 */
void pongPlayer::RegisterDebugDrawEntries() {
    uint32_t count = g_messageSinkCount;
    const auto append = [&count](const void* object, uint32_t type) {
        g_messageSinks[count]     = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(object));
        g_messageSinkGroups[count]    = type;
        g_messageSinkTargets[count] = 128;
        ++count;
    };

    const uint8_t* object = static_cast<const uint8_t*>(m_unk1840);
    append(object ? object + 4 : nullptr, 0x407);
    if (m_pOpponent->m_pDebugDrawObject)
        append(m_pOpponent->m_pDebugDrawObject, 15);
    append(&m_flags, 0x6A7);

    g_messageSinkCount = count;
}

/**
 * pongPlayer::UpdateOpponentBoundTransform @ 0x82194C08 | size: 0xA8
 *
 * Computes a 4x4 matrix from the opponent's geometry record and stores it at
 * +0x20 of the object at +0x30.
 */
void pongPlayer::UpdateOpponentBoundTransform() {
    if (!m_pOpponent)
        return;

    const pongPlayerState* state = m_pOpponent->m_pPlayerState;
    void* record = plrPlayerMgr_GetCharData(g_pGameData, static_cast<uint32_t>(state->PlayerIndex()));
    const gdCrData* data = ReadGuestPtr<gdCrData>(record, 0x2C);

    vec3 matrix[4];
    data->m_attachments[gdCrData::ATTACHMENT_PADDLE]->GetPropMatrix(
        reinterpret_cast<phMat44*>(matrix), static_cast<AnimSkeleton*>(state->m_pParent));

    vec3* destination = reinterpret_cast<vec3*>(static_cast<uint8_t*>(m_pLocoState2) + 0x20);
    for (int row = 0; row < 4; ++row)
        destination[row] = matrix[row];
}

/**
 * pongPlayer_IsServing @ 0x8218C690 | size: 0x118 (was game_C690)
 *
 * In mode 1 of g_unk825C9A2C only slot 0 serves, and only while the word +0x54
 * of the network coordinator is 1 or 2. Otherwise the match data tell. (In mode
 * 2 the original also casts the coordinator and does not use the result.)
 */
bool pongPlayer_IsServing(const pongPlayer* player) {
    switch (g_unk825C9A2C) {
    case 0:
    case 2:
        return FieldAt<int32_t>(g_pMatchData, 0x128) == player->m_inputSlotIdx;
    case 1: {
        const int32_t unk54 = FieldAt<int32_t>(lbl_8260639C, 0x54);
        return player->m_inputSlotIdx == 0 && (unk54 == 1 || unk54 == 2);
    }
    default:
        return false;
    }
}
