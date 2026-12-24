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

extern void pongMover_UpdateVelocity(void* mover);    // @ 0x820CA080 (was phBoundCapsule_A080_g)

/**
 * pongCreature::UpdateCreature @ 0x820C5FB8 | size: 0x10C (was UpdatePhysicsAndSwingInput)
 *
 * Steps the instance, the mover and the locomotion controller, moves the
 * creature by the velocity of the mover (+0x38, +0x3C) for one frame, and
 * publishes its place at +0x48 for the player. Play mode 7 (emote) lifts the
 * limits of the court.
 */
void pongCreature::UpdateCreature() {
    m_instance->SetLastMatrix(&m_instance->m_matrix);
    pongMover_UpdateVelocity(m_mover);

    if (pongLocomotionController* const locomotion = m_blender->m_pLocomotion)
        locomotion->Update(g_cm_frameTime);

    const bool clampToCourt = m_playMode != PLAY_MODE_EMOTE;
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
 * @param swingFlags   passed to pongBlender_SelectSwing
 * @param reselect     passed to pongBlender_SelectSwing
 * @param cancelFirst  cancel the current swing before anything else
 * @param pTargetVec   explicit target; when null it is the place where the
 *                     creature will stop, or the racket position while the input
 *                     poll returns non-zero
 */
void pongCreature::ProcessSwingDecision(const uint32_t* swingFlags, bool reselect,
                                        bool cancelFirst, const vec3* pTargetVec) {
    gdBallPredictManager_BlendToTarget(g_pBallPredictManager);
    if (cancelFirst)
        m_blender->CancelSwing();

    float strength = g_kFloatZero;
    vec3  target   = {};
    if (pTargetVec) {
        target = *pTargetVec;
    } else if (!g_pGameData->IsOnlineMatch()) {
        m_blender->m_pLocomotion->PredictStop(g_kOneMinusAlpha, &strength, &target.x);
    } else {
        pongMover_GetStopPosition(&target, m_mover);
    }

    pongBlender_SetSwingTarget(m_blender, &target);

    switch (pongBlender_SelectSwing(m_blender, swingFlags, strength, reselect)) {
    case 0:
        if (!g_pGameData->IsOnlineMatch()) {
            pongLocomotionController* const locomotion = m_blender->m_pLocomotion;
            locomotion->PredictStop(g_kOneMinusAlpha, &strength, &target.x);
            locomotion->m_stopTime = strength;
            locomotion->m_hasStopTarget = true;
            locomotion->m_stopTarget = {target.x, target.y, target.z, target._pad};
        } else if (pongLocomotionController* const boundLocomotion = pongMover_GetLocomotion(m_mover)) {
            boundLocomotion->m_isMoverIgnored = true;
        }
        m_isInRally = 0;
        SetSwingQueued(false);
        break;

    case 3:
    case 4:
        rage_DebugLog("Player %d can't swing because a swing or junk swing is already in progress",
                      m_playerIndex);
        SetSwingQueued(true);
        break;

    case 5:
        StartJunkSwing(g_kFloatZero);
        break;

    case 2:
        SetSwingQueued(true);
        break;

    default:
        break;
    }
}

/**
 * pongCreature::SetSwingQueued @ 0x820C7C78 | size: 0x6C (was SetSwingActiveState)
 *
 * Sets the "swing queued" flag and logs the change.
 */
void pongCreature::SetSwingQueued(bool active) {
    if (m_isSwingQueued == static_cast<uint8_t>(active))
        return;

    rage_DebugLog(active ? "Player %d is queueing a swing" : "Player %d is dequeueing a swing",
                  m_playerIndex);
    m_isSwingQueued = active;
}

/**
 * pongCreature::StartJunkSwing @ 0x820C73E8 | size: 0x144 (was ProcessSwingInput)
 *
 * Starts a swing without a ball if nothing else plays. In an online match the
 * locomotion controller only stops to follow the mover; otherwise it is told to
 * stop, and a creature that still needs time for that waits as long with the
 * swing.
 *
 * @return true if the swing waits or its clip started
 */
bool pongCreature::StartJunkSwing(float startTime) {
    pongBlender* const playerState = m_blender;
    if (!playerState->CanStartJunkSwing()) {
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
    if (!playerState->CanStartJunkSwing()) {
        return false;
    }

    pcrJunkSwingBlender* const swing = playerState->m_pJunkSwingBlender;
    if (strength > g_kFloatZero) {
        swing->m_waitTime = strength;
        return true;
    }
    return swing->Start(startTime);
}

/**
 * pongCreature::StartServe @ 0x820C7248 | size: 0x19C (was SetupRecoverySlots)
 *
 * Starts the serve blender where the creature comes to rest. A remote player's
 * swing is cancelled first; any other swing keeps the serve from starting. Two
 * values of the locomotion tell whether the creature stands (mode 0, action 3)
 * and on which side.
 *
 * @param pSlotA  callback for the moment when the ball leaves the hand
 * @param pSlotB  callback that tells whether the serve is locked
 */
void pongCreature::StartServe(const vec3* pSlotA, const vec3* pSlotB) {
    pongBlender* ps = m_blender;

    if (ps->IsSwinging()
        && MatchSlots()->m_controlModes[m_playerIndex] == gdGameData::CONTROL_REMOTE) {
        ps->CancelSwing();
    }

    if (ps->IsSwinging())
        return;

    vec3 racketPos = {};
    pongMover_GetStopPosition(&racketPos, m_mover);

    const pongLocomotionController* const locomotion = ps->m_pLocomotion;
    const bool startClip    = locomotion->m_mode == 0 && locomotion->m_action == 3;
    const bool useAlternate = locomotion->m_side == 1;

    pcrServeBlenderLayout* recovery = ps->m_pServeBlender;
    recovery->m_onRelease = *pSlotA;  // +0x50
    recovery->m_isLockedCallback = *pSlotB;  // +0x60
    pcrServeBlender_Start(recovery, &racketPos, startClip, useAlternate);
}
