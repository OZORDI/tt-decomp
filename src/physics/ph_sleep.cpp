/**
 * ph_sleep.cpp — rage::phSleep, which puts a collider to rest.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_collider.hpp"
#include "ph_collider_math.hpp"
#include "ph_heap.hpp"
#include "ph_world.hpp"

#include <float.h>

namespace rage {

namespace {

const float kMaxAngSpeedSq = 0.01f;       // @ 0x825C8078
const float kMaxSpeedSq = 0.005f;         // @ 0x8202D17C
const float kMaxMotionPerLink = 0.2f;     // @ 0x825C8084
const int kStillStepsToHold = 15;
const int kHeldStepsToSleep = 20;

} // namespace

/** phSleep::phSleep @ 0x82126EF8 (was phPolytree_6EF8_w) | size: 0x68 */
phSleep::phSleep(phCollider* collider) : m_pCollider(AddressOf(collider)) {
    if (collider != nullptr) {
        m_stillSteps = 13;
        m_heldSteps = 18;
        m_neverDeactivates = 0;
        Activate();
    }
}

/** phSleep::Activate @ 0x822DD238 | size: 0xC | slot 1 */
void phSleep::Activate() {
    m_state = MOVING;
}

/**
 * phSleep::IsStill @ 0x822DD248 | size: 0x2A0 | slot 2
 *
 * Whether the collider is slow, counting the pushes of the last step as speed,
 * and the forces on it would not change that.
 */
bool phSleep::IsStill(float timeStep) {
    const phCollider* collider = phGuestPtr<const phCollider>(m_pCollider);
    const float invTimeStep = timeStep != 0.0f ? 1.0f / timeStep : FLT_MAX;

    const phVec4 angVelocity = (collider->m_turn + collider->m_lastTurn) * invTimeStep + collider->m_angVelocity;
    const float angSpeedSq = phDot3(angVelocity, angVelocity);
    if (angSpeedSq > kMaxAngSpeedSq) {
        return false;
    }
    const phVec4 velocity = (collider->m_push + collider->m_lastPush) * invTimeStep + collider->m_velocity;
    const float speedSq = phDot3(velocity, velocity);
    if (speedSq > kMaxSpeedSq) {
        return false;
    }

    const phVec4 angImpulse = collider->m_torque * timeStep + collider->m_angImpulse;
    phMat44 invInertia;
    phGuestVCall<14>(phGuestPtr(m_pCollider), &invInertia, 0);  // GetInvInertiaMatrix
    const phVec4 newAngVelocity = phToWorld(invInertia, angImpulse) + angVelocity;
    if (phDot3(newAngVelocity, newAngVelocity) - angSpeedSq > kMaxAngSpeedSq) {
        return false;
    }

    phVec4 impulse;
    phGuestVCall<39>(phGuestPtr(m_pCollider), timeStep, &impulse);  // GetTotalImpulse
    const phVec4 newVelocity = impulse * phGuestPtr<const phCollider>(m_pCollider)->m_invMass + velocity;
    if (phDot3(newVelocity, newVelocity) - speedSq > kMaxSpeedSq) {
        return false;
    }

    // Slot 12 is 0 for a phCollider, see phArticulatedCollider::GetMotionPerLink.
    return !(phGuestVCall<12, float>(phGuestPtr(m_pCollider), timeStep) > kMaxMotionPerLink);
}

/** phSleep::Update (phSimulator_D4E8_wrh) @ 0x822DD4E8 | size: 0x114 */
void phSleep::Update(float timeStep) {
    if (!IsStill(timeStep)) {
        if (m_state == MOVING) {
            m_stillSteps = 0;
            m_heldSteps = 0;
        } else {
            Activate();
        }
        return;
    }

    if (m_state == MOVING && ++m_stillSteps >= kStillStepsToHold) {
        m_state = HELD;
        if (m_pCollider != 0) {
            phGuestVCall<2>(phGuestPtr(m_pCollider));  // Freeze
        }
    }
    if (m_state != MOVING) {
        phGuestVCall<4>(phGuestPtr(m_pCollider));  // ClearAccumulators
        if (++m_heldSteps >= kHeldStepsToSleep) {
            m_state = ASLEEP;
        }
    }
}

} // namespace rage
