/**
 * pong_creature_swing.cpp — how a creature moves in a rally and starts its swings
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "game/player/pong_player_internal.hpp"

#include "anim/pcr_anim_blenders.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/creature/pong_creature_inst.hpp"
#include "game/creature/pong_mover.hpp"
#include "game/pong_lerp_queue.hpp"

using namespace pongGuest;

extern const float g_kOneMinusAlpha;                  // @ 0x8202CFE8  0.1

extern void phBoundCapsule_A080_g(void* mover);       // @ 0x820CA080
extern void pongLerpQueue_BlendToTarget(void* queue);  // @ 0x821D3410

/**
 * pongCreature::UpdatePhysicsAndSwingInput @ 0x820C5FB8 | size: 0x10C
 *
 * Steps the instance, the mover and the locomotion, moves the mover by its
 * velocity for one frame, and publishes its z position in g_inputScoreByPlayer.
 * Play mode 7 lifts the court limits.
 */
void pongCreature::UpdatePhysicsAndSwingInput() {
    m_instance->SetLastMatrix(&m_instance->m_matrix);
    phBoundCapsule_A080_g(m_mover);

    if (pongLocomotionController* const locomotion = m_animBlock->m_pLocomotion)
        locomotion->Update(g_cm_frameTime);

    const bool clampToCourt = m_playMode != 7;
    const vec3 movement = {
        m_mover->m_velocityX * g_cm_frameTime,
        g_kFloatZero * g_cm_frameTime,
        m_mover->m_velocityZ * g_cm_frameTime,
        0.0f,
    };
    pongMover_Move(m_mover, &movement, clampToCourt);

    g_inputScoreByPlayer[m_playerIndex] = m_instance->m_matrix.row[3].z;
}

/**
 * pongCreature::ProcessSwingDecision @ 0x820C7038 | size: 0x210
 *
 * Finds the swing target, selects a swing and acts on the result.
 *
 * @param swingFlags   passed to pongPlayerState_StartSwing
 * @param reselect     passed to pongPlayerState_StartSwing
 * @param cancelFirst  cancel the current swing before anything else
 * @param pTargetVec   explicit target; when null it is the place where the
 *                     creature will stop, or the racket position while the input
 *                     poll returns non-zero
 */
void pongCreature::ProcessSwingDecision(const uint32_t* swingFlags, bool reselect,
                                        bool cancelFirst, const vec3* pTargetVec) {
    pongLerpQueue_BlendToTarget(g_pBallPredictManager);
    if (cancelFirst)
        m_animBlock->CancelSwing();

    float strength = g_kFloatZero;
    vec3  target   = {};
    if (pTargetVec) {
        target = *pTargetVec;
    } else if (!g_pGameData->IsOnlineMatch()) {
        m_animBlock->m_pLocomotion->PredictStop(g_kOneMinusAlpha, &strength, &target.x);
    } else {
        pongPlayer_GetRacketPosition(&target, m_mover);
    }

    pongPlayerState_SetSwingTarget(m_animBlock, &target);

    switch (pongPlayerState_StartSwing(m_animBlock, swingFlags, strength, reselect)) {
    case 0:
        if (!g_pGameData->IsOnlineMatch()) {
            pongLocomotionController* const locomotion = m_animBlock->m_pLocomotion;
            locomotion->PredictStop(g_kOneMinusAlpha, &strength, &target.x);
            locomotion->m_stopTime = strength;
            locomotion->m_hasStopTarget = true;
            locomotion->m_stopTarget = {target.x, target.y, target.z, target._pad};
        } else if (pongLocomotionController* const boundLocomotion = pongMover_GetLocomotion(m_mover)) {
            boundLocomotion->m_isMoverIgnored = true;
        }
        m_unkC4 = 0;
        SetSwingActiveState(false);
        break;

    case 3:
    case 4:
        nop_8240E6D0("Player %d can't swing because a swing or junk swing is already in progress",
                     m_playerIndex);
        SetSwingActiveState(true);
        break;

    case 5:
        ProcessSwingInput(g_kFloatZero);
        break;

    case 2:
        SetSwingActiveState(true);
        break;

    default:
        break;
    }
}

/**
 * pongCreature::SetSwingActiveState @ 0x820C7C78 | size: 0x6C
 *
 * Sets the "swing queued" flag and logs the change.
 */
void pongCreature::SetSwingActiveState(bool active) {
    if (m_isSwingQueued == static_cast<uint8_t>(active))
        return;

    nop_8240E6D0(active ? "Player %d is queueing a swing" : "Player %d is dequeueing a swing",
                 m_playerIndex);
    m_isSwingQueued = active;
}

/**
 * pongCreature::ProcessSwingInput @ 0x820C73E8 | size: 0x144
 *
 * Begins a committed swing if the player state can accept one. When the input
 * poll returns 0 the place where the creature will stop is stored in its
 * controller; otherwise the mover is ignored. A time above zero is
 * stored as the swing phase, and any other starts the animation clip.
 *
 * @return true if the swing was recorded or its clip started
 */
bool pongCreature::ProcessSwingInput(float startTime) {
    pongPlayerState* const playerState = m_animBlock;
    if (!playerState->CanAcceptSwingInput()) {
        return false;
    }

    float strength = g_kFloatZero;

    if (!g_pGameData->IsOnlineMatch()) {
        pongLocomotionController* const locomotion = playerState->m_pLocomotion;
        rage::cmVec4 target;
        locomotion->PredictStop(g_kOneMinusAlpha, &strength, &target.x);

        locomotion->m_stopTime = strength;
        locomotion->m_hasStopTarget = true;
        locomotion->m_stopTarget = target;
    } else {
        if (pongLocomotionController* const locomotion = pongMover_GetLocomotion(m_mover)) {
            locomotion->m_isMoverIgnored = true;
        }
    }

    // Checked again because the calls above may change the state
    if (!playerState->CanAcceptSwingInput()) {
        return false;
    }

    pcrJunkSwingBlender* const swing = playerState->m_pAnimState;
    if (strength > g_kFloatZero) {
        swing->m_waitTime = strength;
        return true;
    }
    return swing->Start(startTime);
}

/**
 * pongCreature::SetupRecoverySlots @ 0x820C7248 | size: 0x19C
 *
 * Gives the recovery state its two target positions and starts its clip. Does
 * nothing during a swing, which is only cancelled in control mode 2.
 */
void pongCreature::SetupRecoverySlots(const vec3* pSlotA, const vec3* pSlotB) {
    pongPlayerState* ps = m_animBlock;

    if (ps->IsSwingTimerActive()
        && MatchSlots()->m_controlModes[m_playerIndex] == 2) {
        ps->CancelSwing();
    }

    if (ps->IsSwingTimerActive())
        return;

    vec3 racketPos = {};
    pongPlayer_GetRacketPosition(&racketPos, m_mover);

    const pongLocomotionController* const locomotion = ps->m_pLocomotion;
    const bool startClip    = locomotion->m_mode == 0 && locomotion->m_action == 3;
    const bool useAlternate = locomotion->m_side == 1;

    pongRecoveryState* recovery = ps->m_pRecoveryState;
    recovery->m_vec0 = *pSlotA;   // +0x50
    recovery->m_vec1 = *pSlotB;   // +0x60
    pongRecoveryState_Start(recovery, &racketPos, startClip, useAlternate);
}
