/**
 * ph_point_constraint.cpp — phPointConstraint: what keeps two points of objects
 * together in one step.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <math.h>

#include "../game/ball/pong_ball_internal.hpp"
#include "../rage/animation/anim_math.hpp"
#include "ph_collider_math.hpp"
#include "ph_contact_solver.hpp"
#include "ph_spatial_math.hpp"

struct phImpactLayout;
struct vec3;

void phImpact_Set(phImpactLayout* impact, uint32_t kind, int32_t elementA, int32_t elementB, float depth,
                  const phVec4* positionA, const phVec4* positionB, const phVec4* normal,
                  uint8_t isContact);                                      // @ 0x82411168
void Vector_ClampLength(vec3* vector, float minimum, float maximum);       // @ 0x821D4EA0

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const phVec4 kUp = {0.0f, 1.0f, 0.0f, 0.0f};

const float kLengthSlack = 0.01f;       // @ 0x825C8078
const float kMinLengthSq = 1e-12f;

phCollider* ActiveColliderOf(uint32_t instance) {
    return static_cast<phSimulator*>(g_phSimulatorPtr)->GetCollider(FieldAt<uint16_t>(phGuestPtr(instance), 0x08));
}

void* EntryOf(uint32_t instance) {
    return instance != 0 ? phSimulator_FindEntry(g_phSimulatorPtr, FieldAt<uint16_t>(phGuestPtr(instance), 0x08)) : nullptr;
}

phCollider* Activate(uint32_t instance, phImpact* impact) {
    return reinterpret_cast<phCollider*>(phSimulator_ActivateInst(
        g_phSimulatorPtr, FieldAt<uint16_t>(phGuestPtr(instance), 0x08), 0, 0, static_cast<int>(AddressOf(impact)), 0));
}

/** Slot 3 of the entry tells whether an object without an awake collider is at rest. */
bool IsAwake(const phCollider* collider, void* entry) {
    if (collider != nullptr) {
        const phSleep* sleep = phGuestPtr<const phSleep>(collider->m_pSleep);
        if (sleep == nullptr || sleep->m_state == phSleep::MOVING) {
            return true;
        }
    }
    return entry != nullptr && !phGuestVCall<3, bool>(entry);
}

bool IsSamePoint(const phVec4& a, const phVec4& b) {
    return a.x == b.x && a.y == b.y && a.z == b.z;
}

void GetVelocityAt(phCollider* collider, uint32_t instance, const phVec4* point, phVec4* out, int32_t part) {
    if (collider != nullptr) {
        phGuestVCall<18>(collider, point, out, part);  // GetPointVelocity
    } else {
        phGuestVCall<6>(phGuestPtr(instance), point, out, part);
    }
}

phVec4 GetAngVelocity(const phCollider* collider, uint32_t instance) {
    if (collider != nullptr) {
        return collider->m_angVelocity;
    }
    alignas(16) phVec4 velocity;
    phGuestVCall<5>(phGuestPtr(instance), &velocity);
    return velocity;
}

void ApplyForce(phCollider* collider, uint32_t instance, const phVec4& force, const phVec4* point) {
    if (collider != nullptr) {
        phGuestVCall<31>(collider, &force, point, 0);  // ApplyForce
    } else {
        phGuestVCall<11>(phGuestPtr(instance), &force, point, 0);
    }
}

void ApplyTorque(phCollider* collider, uint32_t instance, const phVec4& torque) {
    if (collider != nullptr) {
        phGuestVCall<33>(collider, &torque);  // ApplyTorque
    } else {
        phGuestVCall<13>(phGuestPtr(instance), &torque);
    }
}

/** Shares of two objects in a movement, from numbers that tell how easily they move. */
void GetShares(float a, float b, float* shareA, float* shareB) {
    if (a > b) {
        *shareA = 1.0f / (sqrtf(b / a) + 1.0f);
        *shareB = 1.0f - *shareA;
    } else if (b > a) {
        *shareB = 1.0f / (sqrtf(a / b) + 1.0f);
        *shareA = 1.0f - *shareB;
    } else {
        *shareA = 0.5f;
        *shareB = 0.5f;
    }
}

float Square(float value) {
    return value * value;
}

/** Point in the frame that the matrix is relative to; the w lane is a copy of the point's x. */
phVec4 PointToWorld(const phMat44& matrix, const phVec4& point) {
    phVec4 world = phToWorld(matrix, point) + matrix.row[3];
    world.w = point.x;
    return world;
}

const phMat44* PartMatrix(const void* instance, int32_t part) {
    const phBoundLayout* bound = static_cast<const phBoundLayout*>(PointerAt(PointerAt(instance, 0x04), 0x0C));
    if (bound->m_type != PH_BOUND_COMPOSITE) {
        return nullptr;
    }
    return phGuestPtr<const phMat44>(static_cast<const phBoundCompositeLayout*>(bound)->m_pChildMatrices) + part;
}

/** Axis and angle of the turn from the wanted rotation of object A to the one that it has. */
float GetTurn(const phPointConstraint& constraint, phVec4* axis) {
    alignas(16) phVec4 rotation;
    alignas(16) phVec4 otherRotation;
    constraint.GetRotation(phGuestPtr(constraint.m_pInst[0]), constraint.m_part[0], &rotation);
    constraint.GetRotation(phGuestPtr(constraint.m_pInst[1]), constraint.m_part[1], &otherRotation);

    alignas(16) phVec4 wanted;
    Quat_Multiply(&wanted.x, &otherRotation.x, &constraint.m_rotation.x);
    if (rotation.x * wanted.x + rotation.y * wanted.y + rotation.z * wanted.z + rotation.w * wanted.w < 0.0f) {
        wanted = {-wanted.x, -wanted.y, -wanted.z, -wanted.w};
    }
    alignas(16) phVec4 turn;
    Quat_MultiplyConjugate(&turn.x, &wanted.x, &rotation.x);
    phVec3_NormalizeOrUp(&turn.x, axis);
    return Quat_GetAngle(&turn.x);
}

/** Splits an excess: the part up to the limit is for a contact, the rest is returned. */
float TakeDepth(float excess, float limit, float* depth) {
    if (excess <= limit) {
        *depth = excess;
        return 0.0f;
    }
    *depth = limit;
    return excess - limit;
}

} // namespace

/**
 * phPointConstraint::GetImpact (phBoundCapsule_7C90_g) @ 0x822D7C90 | size: 0x1000
 *
 * Applies the forces of this step, or describes a contact that does the same.
 * The result is the type for phContactGroups::Add, or 0 if there is no contact.
 * Objects are only woken when the points are too far apart.
 */
int32_t phPointConstraint::GetImpact(float invTimeStep, phImpact* impact) {
    if (m_isDisabled) {
        m_isIdle = 1;
        return 0;
    }

    void* entries[2] = {EntryOf(m_pInst[0]), EntryOf(m_pInst[1])};
    phCollider* colliderA = ActiveColliderOf(m_pInst[0]);
    phCollider* colliderB = nullptr;
    bool isAwake = IsAwake(colliderA, entries[0]);
    if (m_pInst[1] != 0) {
        colliderB = ActiveColliderOf(m_pInst[1]);
        isAwake = isAwake || IsAwake(colliderB, entries[1]);
    } else {
        if (!isAwake && m_mode != MODE_NONE) {
            isAwake = !IsSamePoint(m_target, m_lastTarget);
        }
        if (!isAwake && m_angMode != MODE_NONE) {
            isAwake = !(IsSamePoint(m_rotation, m_lastRotation) && m_rotation.w == m_lastRotation.w);
        }
    }
    if (!isAwake) {
        m_isIdle = 1;
        return 0;
    }
    m_isIdle = 0;

    phImpactLayout* layout = reinterpret_cast<phImpactLayout*>(impact);
    phImpact_Set(layout, 0, 0, 0, 0.0f, &kZero, &kZero, &kZero, 0);
    impact->m_pInst[0] = m_pInst[0];
    impact->m_pInst[1] = m_pInst[1];
    bool isRefused = false;
    for (void* entry : entries) {
        if (entry != nullptr && !phGuestVCall<8, bool>(entry, this, invTimeStep, impact)) {
            isRefused = true;
        }
    }
    if (isRefused) {
        return 0;
    }

    // Where the points are and how fast they move.
    alignas(16) phVec4 pointA;
    alignas(16) phVec4 pointB = m_target;
    GetWorldPoint(&m_localPoint, phGuestPtr(m_pInst[0]), m_part[0], &pointA);
    if (m_pInst[1] != 0) {
        GetWorldPoint(&m_target, phGuestPtr(m_pInst[1]), m_part[1], &pointB);
    }
    alignas(16) phVec4 velocityA;
    alignas(16) phVec4 velocityB;
    if (m_pInst[1] != 0) {
        GetVelocityAt(colliderB, m_pInst[1], &pointB, &velocityB, m_part[1]);
    } else {
        velocityB = (m_target - m_lastTarget) * invTimeStep;
    }
    const float wakeLength = m_length + kLengthSlack;
    if (colliderA == nullptr) {
        alignas(16) const phVec4 difference = pointA - pointB;
        if (!(phDot3(difference, difference) > wakeLength * wakeLength)) {
            return 0;
        }
        colliderA = Activate(m_pInst[0], impact);
    }
    GetVelocityAt(colliderA, m_pInst[0], &pointA, &velocityA, m_part[0]);
    if (m_pInst[1] != 0 && colliderB == nullptr) {
        alignas(16) const phVec4 difference = pointA - pointB;
        if (!(phDot3(difference, difference) > wakeLength * wakeLength)) {
            return 0;
        }
        colliderB = Activate(m_pInst[1], impact);
        if (colliderB != nullptr) {
            GetVelocityAt(colliderB, m_pInst[1], &pointB, &velocityB, m_part[1]);
        }
    }
    alignas(16) phVec4 relativeVelocity = velocityA - velocityB;
    Vector_ClampLength(reinterpret_cast<vec3*>(&relativeVelocity), 0.0f, m_maxSpeed);

    alignas(16) phVec4 direction = pointB - pointA;
    const float distanceSq = phDot3(direction, direction);
    float distance = 0.0f;
    if (distanceSq > kMinLengthSq) {
        distance = sqrtf(distanceSq);
        direction = direction * (1.0f / distance);
    } else {
        direction = kUp;
    }

    int32_t type = 0;
    const float excess = distance - m_length;
    if (excess >= 0.0f) {
        if (m_mode == MODE_CONTACT) {
            float depth;
            const float rest = TakeDepth(excess, m_maxDepth, &depth);
            if (!m_allowsSlack) {
                depth += g_phNearlyStillDistance;
            }
            phImpact_Set(layout, 0, 0, 0, depth, &pointA, &pointB, &direction, 0);
            impact->m_relativeVelocity = relativeVelocity;
            impact->m_part[0] = m_part[0];
            impact->m_part[1] = m_part[1];
            if (rest > 0.0f) {
                PushTogether(colliderA, colliderB, &direction, rest);
            }
            type = m_length < kLengthSlack ? phContact::TYPE_HOLD : phContact::TYPE_LIMIT;
        } else if (m_mode == MODE_SPRING) {
            alignas(16) phVec4 force = direction * (m_stiffness * excess) - relativeVelocity * m_damping;
            ApplyForce(colliderA, m_pInst[0], force, &pointA);
            if (m_pInst[1] != 0) {
                force = kZero - force;
                ApplyForce(colliderB, m_pInst[1], force, &pointB);
            }
        }
    }

    if (m_angMode == MODE_CONTACT) {
        phVec4 relativeAngVelocity = GetAngVelocity(colliderA, m_pInst[0]);
        if (colliderB != nullptr || m_pInst[1] != 0) {
            relativeAngVelocity = relativeAngVelocity - GetAngVelocity(colliderB, m_pInst[1]);
        }
        alignas(16) phVec4 axis;
        float depth;
        const float rest = TakeDepth(GetTurn(*this, &axis), m_maxDepth, &depth);
        if (!m_allowsSlack) {
            depth += g_phLimitSlack;
        }
        phImpact_Set(layout, 0, 0, 0, depth, &pointA, &pointB, &axis, 0);
        impact->m_relativeVelocity = relativeAngVelocity;
        impact->m_part[0] = m_part[0];
        impact->m_part[1] = m_part[1];
        if (rest > 0.0f) {
            TurnTogether(colliderA, colliderB, &axis, rest);
        }
        type = phContact::TYPE_ANGULAR;
    } else if (m_angMode == MODE_SPRING) {
        alignas(16) phVec4 axis;
        const float angle = GetTurn(*this, &axis);
        alignas(16) phVec4 acceleration = axis * (m_angStiffness * angle);
        phVec4 relativeAngVelocity = m_pInst[1] != 0 ? GetAngVelocity(colliderB, m_pInst[1]) : kZero;
        relativeAngVelocity = relativeAngVelocity - GetAngVelocity(colliderA, m_pInst[0]);
        acceleration = acceleration + relativeAngVelocity * m_angDamping;

        // Inertia for a torque that turns both, against each other.
        alignas(16) phMat44 inertia = {{kZero, kZero, kZero, kZero}};
        if (colliderA != nullptr && colliderB != nullptr) {
            alignas(16) phMat44 other;
            phGuestVCall<14>(colliderA, &inertia, 0);  // GetInvInertiaMatrix
            phGuestVCall<14>(colliderB, &other, 0);
            for (int i = 0; i < 3; i++) {
                inertia.row[i] = inertia.row[i] + other.row[i];
            }
            Matrix_InvertInPlace(&inertia.row[0].x);
        } else if (colliderA != nullptr) {
            phGuestVCall<13>(colliderA, &inertia, 0);  // GetInertiaMatrix
        } else if (colliderB != nullptr) {
            phGuestVCall<13>(colliderB, &inertia, 0);
        }
        alignas(16) phVec4 torque = phToWorld(inertia, acceleration);
        ApplyTorque(colliderA, m_pInst[0], torque);
        if (m_pInst[1] != 0) {
            torque = kZero - torque;
            ApplyTorque(colliderB, m_pInst[1], torque);
        }
    }
    m_lastTarget = m_target;
    return type;
}

/** phPointConstraint::GetWorldPoint (phSimulator_8C90_p39) @ 0x822D8C90 | size: 0xF8 — the opposite of phInst_ToPartSpace */
void phPointConstraint::GetWorldPoint(const phVec4* point, const void* instance, int32_t part, phVec4* out) const {
    alignas(16) phVec4 world = *point;
    if (const phMat44* partMatrix = PartMatrix(instance, part)) {
        world = PointToWorld(*partMatrix, world);
    }
    *out = PointToWorld(FieldAt<phMat44>(instance, 0x10), world);
}

/** phPointConstraint::GetRotation (LocomotionStateAnim_8E30_h) @ 0x822D8E30 | size: 0xFC — a quaternion; none for the world */
void phPointConstraint::GetRotation(const void* instance, int32_t part, phVec4* out) const {
    if (instance == nullptr) {
        *out = {0.0f, 0.0f, 0.0f, 1.0f};
        return;
    }
    const phMat44& matrix = FieldAt<phMat44>(instance, 0x10);
    alignas(16) phMat44 world;
    if (const phMat44* partMatrix = PartMatrix(instance, part)) {
        phMatrix33_Multiply(&world.row[0].x, &partMatrix->row[0].x, &matrix.row[0].x);
    } else {
        world = matrix;
    }
    Quat_FromMatrix(&out->x, &world.row[0].x);
}

/**
 * phPointConstraint::PushTogether (phBoundCapsule_8F30) @ 0x822D8F30 | size: 0x204
 *
 * Moves A along `direction` and B against it. The shares go by the square root
 * of the ratio of the squared masses, which is the ratio of the masses.
 */
void phPointConstraint::PushTogether(phCollider* a, phCollider* b, const phVec4* direction, float distance) const {
    float shareA = 1.0f;
    float shareB = 1.0f;
    if (a != nullptr && b != nullptr) {
        GetShares(Square(a->m_invMass), Square(b->m_invMass), &shareA, &shareB);
    }
    alignas(16) const phVec4 pushA = *direction * (shareA * distance);
    alignas(16) const phVec4 pushB = *direction * -(shareB * distance);
    if (a != nullptr) {
        phGuestVCall<24>(a, &pushA, &kZero, 0);  // AccumulatePush
    }
    if (b != nullptr) {
        phGuestVCall<24>(b, &pushB, &kZero, 0);
    }
}

/** phPointConstraint::TurnTogether (phBoundCapsule_9138) @ 0x822D9138 | size: 0x25C — the same for the rotation */
void phPointConstraint::TurnTogether(phCollider* a, phCollider* b, const phVec4* axis, float angle) const {
    float shareA = 1.0f;
    float shareB = 1.0f;
    if (a != nullptr && b != nullptr) {
        GetShares(Square(phDot3(phToLocal(a->m_matrix, *axis), a->m_invAngInertia)),
                  Square(phDot3(phToLocal(b->m_matrix, *axis), b->m_invAngInertia)), &shareA, &shareB);
    }
    alignas(16) const phVec4 turnA = *axis * (shareA * angle);
    alignas(16) const phVec4 turnB = *axis * -(shareB * angle);
    if (a != nullptr) {
        phGuestVCall<25>(a, &turnA);  // AccumulateTurn
    }
    if (b != nullptr) {
        phGuestVCall<25>(b, &turnB);
    }
}

} // namespace rage
