/**
 * fx_body_springs.cpp — parts of a player's body and clothes that move on springs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_body_springs.hpp"

#include <cmath>

#include "physics/ph_bound_morph.hpp"
#include "physics/ph_collider_math.hpp"
#include "physics/ph_physics.hpp"
#include "physics/ph_world.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/math/rounded_product.hpp"
#include "game/camera/replay_data.hpp"

extern gdReplayMgr* g_pReplayMgr;                                   // @ 0x8271A2EC
extern "C" float g_cm_frameTime;                                    // @ 0x825CAEC0

extern bool Float_Approach(float* value, float target, float rate, float timeStep);     // @ 0x820C99B0

namespace {

rage::phSimulator* Simulator() {
    return rage::phSimulator_Current();
}

/** fsel twice: at least `lower`, then at most `upper`. */
float Clamp(float value, float lower, float upper) {
    const float atLeast = phSelect(value - lower, value, lower);
    return phSelect(atLeast - upper, upper, atLeast);
}

/** From where the attached instance is to where the spring wants it. */
phVec4 WayToTarget(const rage::phSpringAninmatedAttachment& spring) {
    return spring.m_target - phTransformPoint(spring.m_pInst->m_matrix, spring.m_attachPoint);
}

/** Puts the instance where it hangs from the target, at rest. */
void HangFromTarget(rage::phSpringAninmatedAttachment& spring) {
    phVec4 position = spring.m_target;
    position.y -= spring.m_restLength;
    spring.m_pInst->m_matrix.row[3] = position;
    if (spring.m_pInst->m_levelIndex != rage::phInst::kNotInLevel) {
        rage::phLevel_Current()->UpdateLocation(spring.m_pInst->m_levelIndex);
    }
    spring.m_lastTarget = spring.m_target;
    if (spring.m_pInst->m_levelIndex != rage::phInst::kNotInLevel) {
        // The original does not test for an instance without a collider either.
        Simulator()->GetCollider(spring.m_pInst->m_levelIndex)->Reset();
    }
}

} // namespace

// ── rage::phSpringAninmatedAttachment ───────────────────────────────────────

/** phSpringAninmatedAttachment::phSpringAninmatedAttachment @ 0x823824B0 | size: 0x98 */
rage::phSpringAninmatedAttachment::phSpringAninmatedAttachment(const ResourceMap& map) : phInstBehavior(map) {}

/** phSpringAninmatedAttachment::Reset @ 0x82382548 | size: 0x14 */
void rage::phSpringAninmatedAttachment::Reset() {
    m_lastTarget = m_target;
}

/**
 * phSpringAninmatedAttachment::Update @ 0x82421B98 | size: 0x384
 *
 * Pushes the instance towards or away from the target. The new speed is the
 * one the spring has at the end of the step, so that it cannot overshoot.
 */
void rage::phSpringAninmatedAttachment::Update(float timeStep) {
    constexpr float kMinDistance = 1e-6f;
    const phVec4 attachPoint = phTransformPoint(m_pInst->m_matrix, m_attachPoint);
    const phVec4 way = attachPoint - m_target;
    const float distance = sqrtf(phDot3(way, way));
    const phVec4 targetVelocity = phScale3(m_target - m_lastTarget, 1.0f / timeStep);
    m_lastTarget = m_target;
    if (fabsf(distance) < kMinDistance) {
        return;
    }

    const uint16_t levelIndex = m_pInst->m_levelIndex;
    if (phLevel_GetState(phLevel_Current(), levelIndex) != PH_LEVEL_ACTIVE) {
        Simulator()->Activate(levelIndex, 0, 0, 0, 0);
    }
    const phVec4 direction = way * (1.0f / distance);
    const float speed = phDot3(Simulator()->GetCollider(m_pInst->m_levelIndex)->m_velocity - targetVelocity, direction);

    const float stretch = distance - m_restLength;
    const float mass = Simulator()->GetCollider(m_pInst->m_levelIndex)->m_mass;
    const float acceleration = m_stiffness / mass;
    const float newSpeed = -(acceleration * stretch * timeStep - speed)
        / ((acceleration * timeStep + m_damping / (mass * 2.0f)) * timeStep + 1.0f);
    const phVec4 impulse = direction * ((newSpeed - speed) * mass);
    Simulator()->GetCollider(m_pInst->m_levelIndex)->ApplyImpulse(&impulse, &attachPoint, 0, nullptr, nullptr);
}

// ── fxBoobSpring ────────────────────────────────────────────────────────────

/** fxBoobSpring::Reset @ 0x823838B0 | size: 0x12C */
void fxBoobSpring::Reset() {
    HangFromTarget(*this);
}

// ── fxBoobs ─────────────────────────────────────────────────────────────────

/** Turns the pointer in a resource into the one to the archetype and restores the object. @ 0x82382B78 | size: 0x88 */
static void RestoreArchetype(const rage::ResourceMap& map, rage::phArchetypeDamp*& pArchetype) {
    rage::RelocateObject(pArchetype, map);
}

/** fxBoobs::fxBoobs @ 0x82382630 | size: 0x1A4 */
fxBoobs::fxBoobs(const rage::ResourceMap& map) {
    rage::RelocateObject(m_pSpring, map);
    rage::RelocateObject(m_pCollider, map);
    RestoreArchetype(map, m_pArchetype);
    rage::Relocate(m_pMesh, map);
    rage::Relocate(m_pReservedAfterCollider, map);
    rage::Relocate(m_pReservedAfterBoneMatrix, map);
    rage::Relocate(m_pBoneMatrix, map);
}

/** fxBoobs::~fxBoobs @ 0x823825A8 | size: 0x84 */
fxBoobs::~fxBoobs() {
    delete m_pSpring;
}

float* fxBoobs::Weights() const {
    return phGuestPtr<float>(m_pMesh->m_pWeights);
}

/** fxBoobs::Reset @ 0x82382AE8 | size: 0x90 */
void fxBoobs::Reset() {
    for (int i = 0; i < 4; ++i) {
        Weights()[i] = 0.25f;
    }
    Weights()[4] = 0.0f;
    m_pSpring->Reset();
    m_isReset = false;
}

/** fxBoobs::Update @ 0x823827D8 | size: 0x30C */
void fxBoobs::Update() {
    const phMat44& bone = *m_pBoneMatrix;
    fxBoobSpring* const spring = m_pSpring;
    spring->m_target = bone.row[3] + phRotate(bone, m_offset);
    if (m_isReset) {
        Reset();
    }

    phMat44 toBone = bone;
    Matrix_InvertOrthonormalInPlace(&toBone.row[0].x);
    m_shift = phRotate(toBone, WayToTarget(*spring)) * m_shiftScale;
    m_shift.x = Clamp(m_shift.x, -1.0f, 1.0f);
    m_shift.y = Clamp(m_shift.y, -1.0f, 1.0f);
    const float back = phSelect(m_shift.z - -1.0f, m_shift.z, -1.0f);
    m_shift.z = -phSelect(back, 0.0f, back);

    const float backWeight = rage::RoundedProduct(m_backWeight, m_shift.z);
    const float rest = 1.0f - backWeight;
    Weights()[0] = (m_shift.y * 0.25f + 0.25f) * rest;
    Weights()[1] = (m_shift.x * 0.25f + 0.25f) * rest;
    Weights()[2] = (0.25f - m_shift.y * 0.25f) * rest;
    Weights()[3] = (0.25f - m_shift.x * 0.25f) * rest;
    Weights()[4] = backWeight;
    m_pMesh->Update();
}

// ── fxBoneSpringAnimSpring ──────────────────────────────────────────────────

/** fxBoneSpringAnimSpring::fxBoneSpringAnimSpring @ 0x82383428 | size: 0x29C */
fxBoneSpringAnimSpring::fxBoneSpringAnimSpring(const rage::ResourceMap& map)
    : phSpringAninmatedAttachment(map), m_ownFrames(map), m_frames(map), m_weights(map), m_poses(map), m_pose(map) {
    rage::RelocateObject(m_pCollider, map);
    rage::RelocateObject(m_pArchetype, map);
    rage::Relocate(m_pReservedAfterCollider, map);
    rage::Relocate(m_pReservedBeforeFrames, map);
    rage::Relocate(m_pBoneMatrix, map);
    rage::Relocate(m_pReservedAtEnd, map);
    for (int i = 0; i < m_ownFrames.GetCount(); ++i) {
        rage::RelocateObject(m_frames[i], map);
    }
}

/** fxBoneSpringAnimSpring::~fxBoneSpringAnimSpring @ 0x82383738 | size: 0x178 */
fxBoneSpringAnimSpring::~fxBoneSpringAnimSpring() {
    m_ownFrames.Reset();
    m_frames.Reset();
    m_weights.Reset();
    m_poses.Reset();
}

/** fxBoneSpringAnimSpring::Reset: the linker kept one copy of it and of fxBoobSpring::Reset. */
void fxBoneSpringAnimSpring::Reset() {
    HangFromTarget(*this);
}

/** fxBoneSpringAnimSpring::Update @ 0x82383BF8 | size: 0x5C */
void fxBoneSpringAnimSpring::Update(float timeStep) {
    constexpr int kLinearV = 1;     // damping in proportion to the speed
    float* const damping = m_pArchetype->m_damping[kLinearV];
    if (damping[0] != m_dampingLinearV) {
        m_pArchetype->m_dampingEnabled[kLinearV] = 1;
        for (int i = 0; i < 3; ++i) {
            damping[i] = m_dampingLinearV;
        }
    }
    phSpringAninmatedAttachment::Update(timeStep);
}

// ── fxBoneSpringAnim ────────────────────────────────────────────────────────

/** fxBoneSpringAnim::fxBoneSpringAnim @ 0x82383A70 | size: 0x104 */
fxBoneSpringAnim::fxBoneSpringAnim(const rage::ResourceMap& map) : m_springs(map) {
    rage::Relocate(m_pSkeleton, map);
    for (fxBoneSpringAnimSpring*& spring : m_springs) {
        rage::RelocateObject(spring, map);
    }
}

/** fxBoneSpringAnim::~fxBoneSpringAnim @ 0x823839E0 | size: 0x90. The springs stay. */
fxBoneSpringAnim::~fxBoneSpringAnim() {
    m_springs.Reset();
}

/** fxBoneSpringAnim::AddToSimulator @ 0x82383B78 | size: 0x7C */
void fxBoneSpringAnim::AddToSimulator() {
    for (fxBoneSpringAnimSpring* spring : m_springs) {
        rage::phSimulator* const simulator = Simulator();
        phGuestPtr<uint32_t>(simulator->m_pEntries)[simulator->m_entryCount] = phGuestAddress(spring);
        ++simulator->m_entryCount;
        simulator->AddCollider(spring->m_pCollider);
    }
}

/**
 * fxBoneSpringAnim::Reset @ 0x82384510 | size: 0x78
 */
void fxBoneSpringAnim::Reset() {
    m_duration = 0.0f;
    m_amount   = 0.0f;
    m_reached  = 0;
    m_section  = 0;
    for (fxBoneSpringAnimSpring* spring : m_springs) {
        spring->Reset();
    }
    m_isReset = false;
}

/**
 * fxBoneSpringAnim::UpdateAmount @ 0x82384438 | size: 0xD8
 *
 * Moves the amount towards 1 (section set) or 0 (section clear) over the
 * duration, or at once when the duration is not positive.
 */
void fxBoneSpringAnim::UpdateAmount() {
    if (m_isConstant || (m_section == m_reached && !(m_amount > 0.0f && m_amount < 1.0f))) {
        return;
    }
    const float goal = m_section ? 1.0f : 0.0f;
    if (m_duration > 0.0f) {
        if (Float_Approach(&m_amount, goal, 1.0f / m_duration, g_cm_frameTime)) {
            m_reached = m_section;
        }
    } else {
        m_reached = m_section;
        m_amount  = goal;
    }
}

/** Gives one of the two poses of an axis the weight, by the direction of the shift, and the other none. */
void fxBoneSpringAnim::SetAxisWeights(fxBoneSpringAnimSpring* spring, float shift, float weight,
                                      fxBoneSpringAnimSpring::Pose positive, fxBoneSpringAnimSpring::Pose negative) {
    const bool isNegative = shift < 0.0f;
    spring->m_weights[spring->m_poses[positive]] = isNegative ? 0.0f : weight;
    spring->m_weights[spring->m_poses[negative]] = isNegative ? weight : 0.0f;
}

/** Mixes the poses of a spring into the pose of the skeleton. */
void fxBoneSpringAnim::UpdateSpring(fxBoneSpringAnimSpring* spring) {
    const phMat44& bone = *spring->m_pBoneMatrix;
    spring->m_target = bone.row[3] + phRotate(bone, spring->m_offset);
    if (m_isReset) {
        spring->Reset();
    }

    phVec4 way = WayToTarget(*spring);
    way.y += spring->m_restLength;
    const phVec4 shift = rage::phToLocal(bone, way) * spring->m_shiftScale;
    // No axis goes beyond its part of a shift of length 1.
    const phVec4 limit = phNormalize3(shift);
    spring->m_shift = shift;
    spring->m_shift.x = Clamp(shift.x, -fabsf(limit.x), fabsf(limit.x));
    spring->m_shift.y = Clamp(shift.y, -fabsf(limit.y), fabsf(limit.y));
    spring->m_shift.z = Clamp(shift.z, -fabsf(limit.z), fabsf(limit.z));

    // The weight is the square of the shift times the amount. The original forms the products of x in another order
    // than those of y and z, and rounds each before it is added.
    float sum = 0.0f;
    if (spring->m_hasAxis[0]) {
        const float shiftX = spring->m_shift.x;
        sum = rage::RoundedProduct(shiftX * shiftX, GetAmount());
        SetAxisWeights(spring, shiftX, sum, spring->PLUS_X, spring->MINUS_X);
    }
    if (spring->m_hasAxis[1]) {
        const float shiftY = spring->m_shift.y;
        const float weight = rage::RoundedProduct(GetAmount() * shiftY, shiftY);
        sum += weight;
        SetAxisWeights(spring, shiftY, weight, spring->PLUS_Y, spring->MINUS_Y);
    }
    if (spring->m_hasAxis[2]) {
        const float shiftZ = spring->m_shift.z;
        const float weight = rage::RoundedProduct(GetAmount() * shiftZ, shiftZ);
        sum += weight;
        SetAxisWeights(spring, shiftZ, weight, spring->PLUS_Z, spring->MINUS_Z);
    }
    const float rest = 1.0f - sum >= 0.0f ? 1.0f - sum : 0.0f;
    spring->m_weights[spring->m_poses[spring->REST]] = rest * GetAmount();
    AnimFrame_BlendMany(&spring->m_pose, spring->m_frames, nullptr, nullptr, spring->m_weights, 1, AnimDof_BlendCallback, 0);

    const AnimDofVisitFn apply = AnimSkeleton_GetApplyFunction(m_pSkeleton);
    // The number of dofs is read once, the array for every dof.
    const int dofCount = spring->m_pose.m_dofs.m_count;
    for (int i = 0; i < dofCount; ++i) {
        apply(spring->m_pose.m_dofs[i], 0.0f, m_pSkeleton);
    }
    AnimSkeleton_CalcBoneMatrices(m_pSkeleton);
}

/** fxBoneSpringAnim::Update @ 0x82383C58 | size: 0x7DC. Does nothing in a replay. */
void fxBoneSpringAnim::Update() {
    UpdateAmount();
    if (!m_reached && !m_section && m_amount == 0.0f && !m_isConstant) {
        return;
    }
    if (g_pReplayMgr->m_state == gdReplayMgr::kPlaying) {
        return;
    }

    for (const fxBoneSpringAnimSpring* spring : m_springs) {
        const auto& dofs = spring->m_pose.m_dofs;
        const int dofCount = dofs.m_count;
        for (int i = 0; i < dofCount; ++i) {
            AnimSkeleton_ReadDof(dofs[i], 0.0f, m_pSkeleton);
        }
    }
    for (fxBoneSpringAnimSpring* spring : m_springs) {
        UpdateSpring(spring);
    }
    m_isReset = false;
}
