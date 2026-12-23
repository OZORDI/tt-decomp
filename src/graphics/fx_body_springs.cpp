/**
 * fx_body_springs.cpp — parts of a player's body and clothes that move on springs
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "fx_body_springs.hpp"

#include <cmath>

#include "physics/ph_collider_math.hpp"
#include "physics/ph_physics.hpp"
#include "physics/ph_world.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/resource_map.hpp"

extern void* g_phSimulatorPtr;                                      // @ 0x825F5BD0
extern uint32_t g_playerManagerPtr;                                 // @ 0x826065E4  the physics level
extern uint32_t g_pReplayMgr;                                       // @ 0x8271A2EC
extern "C" float g_cm_frameTime;                                    // @ 0x825CAEC0

extern "C" void rage_free(void* memory);                            // @ 0x820C00C0
extern void* pongBallInstance_4980_g(void* simulator, uint16_t levelIndex, int, int, int, int);  // @ 0x822C4980
extern bool pongPlayer_99B0_g(float* value, float target, float rate, float timeStep);  // @ 0x821A99B0
extern void phBound_RelocatePointers(void* collider, void* map);    // @ 0x822CD1B0
extern void snListNode_Init(void* pointer);                         // @ 0x82121B00
extern void phBoundRef_Construct(void* pointer);                    // @ 0x823D8108
extern void phMorphGeometry_Update(void* mesh);                     // @ 0x823461F0
extern void atSingleton_AC28_g(void* frame);                        // @ 0x8224AC28
extern void AnimSkeleton_CalcBoneMatrices(void* skeleton);          // @ 0x8214C8F8
// The next five are in the animation code of area 7.
extern void crAnimDofFloat_AB00_fw(void* frame, const rage::datResourceMap* map);              // @ 0x8224AB00
extern void LocomotionStateAnim_BA28_g(void* frame, const void* others, int, int, const void* weights, int,
                                       void (*blend)(AnimDof*, AnimDof*, float, int));          // @ 0x8224BA28
extern void AnimSkeleton_ApplyDof(AnimDof* dof, float unused, void* skeleton);                 // @ 0x8224C128
extern void AnimSkeleton_ApplyDofRootOnly(AnimDof* dof, float unused, void* skeleton);         // @ 0x8224C288
extern void AnimSkeleton_ReadDof(AnimDof* dof, float unused, void* skeleton);                  // @ 0x8224BBA8

namespace {

constexpr uint16_t kNotInLevel = 0xFFFF;

rage::phSimulator* Simulator() {
    return static_cast<rage::phSimulator*>(g_phSimulatorPtr);
}

/** fsel twice: at least `lower`, then at most `upper`. */
float Clamp(float value, float lower, float upper) {
    const float atLeast = phSelect(value - lower, value, lower);
    return phSelect(atLeast - upper, upper, atLeast);
}

/** Constructor of a pointer to a damped archetype in a resource. @ 0x82382B78 | size: 0x88 */
void PlaceArchetype(const rage::datResourceMap* map, uint32_t* pointer) {
    map->FixAddress(*pointer);
    if (*pointer == 0) {
        return;
    }
    rage::phArchetypeDamp* const archetype = phGuestPtr<rage::phArchetypeDamp>(*pointer);
    archetype->m_pVtable = 0x82059B4C;
    snListNode_Init(&archetype->m_unk08);
    phBoundRef_Construct(&archetype->m_pBound);
    archetype->m_pVtable = 0x82059BEC;
}

void PlaceCollider(const rage::datResourceMap* map, uint32_t* pointer) {
    map->FixAddress(*pointer);
    if (*pointer != 0) {
        phBound_RelocatePointers(phGuestPtr<void>(*pointer), const_cast<rage::datResourceMap*>(map));
    }
}

/** From where the attached instance is to where the spring wants it. */
phVec4 WayToTarget(const rage::phSpringAninmatedAttachment& spring) {
    return spring.m_target - phTransformPoint(spring.Inst()->m_matrix, spring.m_attachPoint);
}

} // namespace

// ── rage::phSpringAninmatedAttachment ───────────────────────────────────────

/** phSpringAninmatedAttachment::PlaceResource @ 0x823824B0 | size: 0x98 (was ke_24B0) */
rage::phSpringAninmatedAttachment* rage::phSpringAninmatedAttachment::PlaceResource(const datResourceMap* map) {
    m_pVtable = 0x82065080;
    map->FixAddress(m_pInst);
    if (m_pInst != 0) {
        Inst()->m_pVtable = 0x8205991C;
        snListNode_Init(&Inst()->m_pArchetype);
    }
    m_pVtable = 0x8206AD20;
    return this;
}

/** phSpringAninmatedAttachment::DeletingDestructor @ 0x82382560 | size: 0x48 (was phInstBehavior_vfn_0) */
rage::phSpringAninmatedAttachment* rage::phSpringAninmatedAttachment::DeletingDestructor(uint32_t flags) {
    m_pVtable = 0x82065080;
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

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
    const phVec4 attachPoint = phTransformPoint(Inst()->m_matrix, m_attachPoint);
    const phVec4 way = attachPoint - m_target;
    const float distance = sqrtf(phDot3(way, way));
    const phVec4 targetVelocity = phScale3(m_target - m_lastTarget, 1.0f / timeStep);
    m_lastTarget = m_target;
    if (fabsf(distance) < kMinDistance) {
        return;
    }

    const uint16_t levelIndex = Inst()->m_levelIndex;
    if (phLevel_GetState(phGuestPtr<void>(g_playerManagerPtr), levelIndex) != PH_LEVEL_ACTIVE) {
        pongBallInstance_4980_g(g_phSimulatorPtr, levelIndex, 0, 0, 0, 0);
    }
    const phVec4 direction = way * (1.0f / distance);
    const float speed = phDot3(Simulator()->GetCollider(Inst()->m_levelIndex)->m_velocity - targetVelocity, direction);

    const float stretch = distance - m_restLength;
    const float mass = Simulator()->GetCollider(Inst()->m_levelIndex)->m_mass;
    const float acceleration = m_stiffness / mass;
    const float newSpeed = -(acceleration * stretch * timeStep - speed)
        / ((acceleration * timeStep + m_damping / (mass * 2.0f)) * timeStep + 1.0f);
    const phVec4 impulse = direction * ((newSpeed - speed) * mass);
    phGuestVCall<34>(Simulator()->GetCollider(Inst()->m_levelIndex), &impulse, &attachPoint, 0, 0, 0);
}

// ── fxBoobSpring ────────────────────────────────────────────────────────────

/** fxBoobSpring::Reset @ 0x823838B0 | size: 0x12C (was fxBoobSpring_vfn_1) */
void fxBoobSpring::Reset() {
    phVec4 position = m_target;
    position.y -= m_restLength;
    Inst()->m_matrix.row[3] = position;
    if (Inst()->m_levelIndex != kNotInLevel) {
        phGuestVCall<11>(phGuestPtr<void>(g_playerManagerPtr), static_cast<uint32_t>(Inst()->m_levelIndex));
    }
    m_lastTarget = m_target;
    if (Inst()->m_levelIndex != kNotInLevel) {
        // The original does not test for an instance without a collider either.
        phGuestVCall<1>(Simulator()->GetCollider(Inst()->m_levelIndex));
    }
}

// ── fxBoobs ─────────────────────────────────────────────────────────────────

/** fxBoobs::PlaceResource @ 0x82382630 | size: 0x1A4 (was game_2630) */
fxBoobs* fxBoobs::PlaceResource(const rage::datResourceMap* map) {
    m_pVtable = 0x8206AD80;
    map->FixAddress(m_pSpring);
    if (m_pSpring != 0) {
        fxBoobSpring* const spring = phGuestPtr<fxBoobSpring>(m_pSpring);
        spring->PlaceResource(map);
        spring->m_pVtable = 0x8206AD50;
    }
    PlaceCollider(map, &m_pCollider);
    PlaceArchetype(map, &m_pArchetype);
    map->FixAddress(m_pMesh);
    map->FixAddress(m_unk3C);
    map->FixAddress(m_unk48);
    map->FixAddress(m_pBoneMatrix);
    return this;
}

/** fxBoobs::DeletingDestructor @ 0x823825A8 | size: 0x84 (was fxBoobs_vfn_0) */
fxBoobs* fxBoobs::DeletingDestructor(uint32_t flags) {
    m_pVtable = 0x8206AD80;
    if (m_pSpring != 0) {
        phGuestVCall<0>(phGuestPtr<void>(m_pSpring), 1);
    }
    m_pVtable = 0x820276C4;
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

float* fxBoobs::Weights() const {
    constexpr int kWeightsWord = 0xB4 / 4;  // m_pWeights of the mesh
    return phGuestPtr<float>(phGuestPtr<const uint32_t>(m_pMesh)[kWeightsWord]);
}

/** fxBoobs::Reset @ 0x82382AE8 | size: 0x90 (was game_2AE8) */
void fxBoobs::Reset() {
    for (int i = 0; i < 4; ++i) {
        Weights()[i] = 0.25f;
    }
    Weights()[4] = 0.0f;
    phGuestVCall<1>(phGuestPtr<void>(m_pSpring));
    m_isReset = 0;
}

/** fxBoobs::Update @ 0x823827D8 | size: 0x30C (was game_27D8) */
void fxBoobs::Update() {
    const phMat44& bone = *phGuestPtr<phMat44>(m_pBoneMatrix);
    fxBoobSpring* const spring = phGuestPtr<fxBoobSpring>(m_pSpring);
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

    const float backWeight = m_backWeight * m_shift.z;
    const float rest = 1.0f - backWeight;
    Weights()[0] = (m_shift.y * 0.25f + 0.25f) * rest;
    Weights()[1] = (m_shift.x * 0.25f + 0.25f) * rest;
    Weights()[2] = (0.25f - m_shift.y * 0.25f) * rest;
    Weights()[3] = (0.25f - m_shift.x * 0.25f) * rest;
    Weights()[4] = backWeight;
    phMorphGeometry_Update(phGuestPtr<void>(m_pMesh));
}

// ── fxBoneSpringAnimSpring ──────────────────────────────────────────────────

/** fxBoneSpringAnimSpring::PlaceResource @ 0x82383428 | size: 0x29C (was crAnimDofFloat_3428_w) */
fxBoneSpringAnimSpring* fxBoneSpringAnimSpring::PlaceResource(const rage::datResourceMap* map) {
    phSpringAninmatedAttachment::PlaceResource(map);
    m_pVtable = 0x8206ADD4;
    map->FixAddress(m_ownFrames.m_pData);
    map->FixAddress(m_frames.m_pData);
    map->FixAddress(m_weights.m_pData);
    map->FixAddress(m_poses.m_pData);
    crAnimDofFloat_AB00_fw(&m_pose, map);
    PlaceCollider(map, &m_pCollider);
    PlaceArchetype(map, &m_pArchetype);
    map->FixAddress(m_unk58);
    map->FixAddress(m_unk5C);
    map->FixAddress(m_pBoneMatrix);
    map->FixAddress(m_unkE0);
    for (int i = 0; i < m_ownFrames.m_count; ++i) {
        uint32_t& frame = m_frames[i];
        map->FixAddress(frame);
        if (frame != 0) {
            crAnimDofFloat_AB00_fw(phGuestPtr<void>(frame), map);
        }
    }
    return this;
}

/** fxBoneSpringAnimSpring::Destruct @ 0x82383738 | size: 0x178 (was atSingleton_3738_h) */
void fxBoneSpringAnimSpring::Destruct() {
    m_pVtable = 0x8206ADD4;
    if (m_ownFrames.m_pData != 0) {
        // delete[]: the number of frames is in front of them.
        uint32_t* const frames = phGuestPtr<uint32_t>(m_ownFrames.m_pData);
        if (frames[-1] != 0) {
            phGuestVCall<0>(frames, 3);
        } else {
            rage_free(frames - 1);
        }
    }
    m_ownFrames = {};
    rage_free(phGuestPtr<void>(m_frames.m_pData));
    m_frames = {};
    rage_free(phGuestPtr<void>(m_weights.m_pData));
    m_weights = {};
    rage_free(phGuestPtr<void>(m_poses.m_pData));
    m_poses = {};

    m_pose.m_pVtable = 0x8204FCBC;
    atSingleton_AC28_g(&m_pose);
    if (m_pose.m_dofs.m_capacity != 0) {
        rage_free(phGuestPtr<void>(m_pose.m_dofs.m_pData));
    }
    m_pVtable = 0x82065080;
}

/** fxBoneSpringAnimSpring::DeletingDestructor @ 0x823836C8 | size: 0x50 (was fxBoneSpringAnimSpring_vfn_0) */
fxBoneSpringAnimSpring* fxBoneSpringAnimSpring::DeletingDestructor(uint32_t flags) {
    Destruct();
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** fxBoneSpringAnimSpring::Update @ 0x82383BF8 | size: 0x5C (was fxBoneSpringAnimSpring_vfn_5) */
void fxBoneSpringAnimSpring::Update(float timeStep) {
    constexpr int kLinearV = 1;     // damping in proportion to the speed
    rage::phArchetypeDamp* const archetype = phGuestPtr<rage::phArchetypeDamp>(m_pArchetype);
    float* const damping = archetype->m_damping[kLinearV];
    if (damping[0] != m_unkD0) {
        archetype->m_dampingEnabled[kLinearV] = 1;
        for (int i = 0; i < 3; ++i) {
            damping[i] = m_unkD0;
        }
    }
    phSpringAninmatedAttachment::Update(timeStep);
}

// ── fxBoneSpringAnim ────────────────────────────────────────────────────────

/** fxBoneSpringAnim::PlaceResource @ 0x82383A70 | size: 0x104 (was crAnimDofFloat_3A70_w) */
fxBoneSpringAnim* fxBoneSpringAnim::PlaceResource(const rage::datResourceMap* map) {
    m_pVtable = 0x8206ADC8;
    map->FixAddress(m_pSprings);
    map->FixAddress(m_pSkeleton);
    for (int i = 0; i < m_springCount; ++i) {
        uint32_t& spring = phGuestPtr<uint32_t>(m_pSprings)[i];
        map->FixAddress(spring);
        if (spring != 0) {
            phGuestPtr<fxBoneSpringAnimSpring>(spring)->PlaceResource(map);
        }
    }
    return this;
}

/** fxBoneSpringAnim::DeletingDestructor @ 0x823839E0 | size: 0x90 (was fxBoneSpringAnim_vfn_0). The springs stay. */
fxBoneSpringAnim* fxBoneSpringAnim::DeletingDestructor(uint32_t flags) {
    m_pVtable = 0x8206ADC8;
    rage_free(phGuestPtr<void>(m_pSprings));
    m_pSprings       = 0;
    m_springCount    = 0;
    m_springCapacity = 0;
    m_pVtable = 0x820276C4;
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** fxBoneSpringAnim::AddToSimulator @ 0x82383B78 | size: 0x7C (was game_3B78) */
void fxBoneSpringAnim::AddToSimulator() {
    for (int i = 0; i < m_springCount; ++i) {
        rage::phSimulator* const simulator = Simulator();
        phGuestPtr<uint32_t>(simulator->m_pEntries)[simulator->m_entryCount] = phGuestAddress(Spring(i));
        ++simulator->m_entryCount;
        simulator->AddCollider(phGuestPtr<rage::phCollider>(Spring(i)->m_pCollider));
    }
}

/**
 * fxBoneSpringAnim::Reset @ 0x82384510 | size: 0x78 (was pongPlayer_4510_wrh)
 */
void fxBoneSpringAnim::Reset() {
    m_duration = 0.0f;
    m_amount   = 0.0f;
    m_reached  = 0;
    m_section  = 0;
    for (int i = 0; i < m_springCount; ++i) {
        phGuestVCall<1>(Spring(i));
    }
    m_isReset = 0;
}

/**
 * fxBoneSpringAnim::UpdateAmount @ 0x82384438 | size: 0xD8 (was pongPlayer_4438_fw)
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
        if (pongPlayer_99B0_g(&m_amount, goal, 1.0f / m_duration, g_cm_frameTime)) {
            m_reached = m_section;
        }
    } else {
        m_reached = m_section;
        m_amount  = goal;
    }
}

/** Sets the weights of the two poses of an axis; returns their sum. */
float fxBoneSpringAnim::SetAxisWeights(fxBoneSpringAnimSpring* spring, float shift,
                                       fxBoneSpringAnimSpring::Pose positive, fxBoneSpringAnimSpring::Pose negative) {
    const float weight = shift * shift * GetAmount();
    const bool isNegative = shift < 0.0f;
    spring->m_weights[spring->m_poses[positive]] = isNegative ? 0.0f : weight;
    spring->m_weights[spring->m_poses[negative]] = isNegative ? weight : 0.0f;
    return weight;
}

/** Mixes the poses of a spring into the pose of the skeleton. */
void fxBoneSpringAnim::UpdateSpring(fxBoneSpringAnimSpring* spring) {
    const phMat44& bone = *phGuestPtr<phMat44>(spring->m_pBoneMatrix);
    spring->m_target = bone.row[3] + phRotate(bone, spring->m_offset);
    if (m_isReset) {
        phGuestVCall<1>(spring);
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

    float sum = 0.0f;
    if (spring->m_hasAxis[0]) {
        sum = SetAxisWeights(spring, spring->m_shift.x, spring->PLUS_X, spring->MINUS_X);
    }
    if (spring->m_hasAxis[1]) {
        sum += SetAxisWeights(spring, spring->m_shift.y, spring->PLUS_Y, spring->MINUS_Y);
    }
    if (spring->m_hasAxis[2]) {
        sum += SetAxisWeights(spring, spring->m_shift.z, spring->PLUS_Z, spring->MINUS_Z);
    }
    const float rest = 1.0f - sum >= 0.0f ? 1.0f - sum : 0.0f;
    spring->m_weights[spring->m_poses[spring->REST]] = rest * GetAmount();
    LocomotionStateAnim_BA28_g(&spring->m_pose, &spring->m_frames, 0, 0, &spring->m_weights, 1, AnimDof_BlendCallback);

    AnimSkeleton* const skeleton = phGuestPtr<AnimSkeleton>(m_pSkeleton);
    const bool isRootOnly = (skeleton->m_data->m_flags & AnimSkeletonData::kRootTranslationOnly) != 0;
    const auto apply = isRootOnly ? AnimSkeleton_ApplyDofRootOnly : AnimSkeleton_ApplyDof;
    // The number of dofs is read once, the array for every dof.
    const int dofCount = spring->m_pose.m_dofs.m_count;
    for (int i = 0; i < dofCount; ++i) {
        apply(phGuestPtr<AnimDof>(spring->m_pose.m_dofs[i]), 0.0f, skeleton);
    }
    AnimSkeleton_CalcBoneMatrices(skeleton);
}

/** fxBoneSpringAnim::Update @ 0x82383C58 | size: 0x7DC (was LocomotionStateAnim_3C58_g). Does nothing in a replay. */
void fxBoneSpringAnim::Update() {
    UpdateAmount();
    if (!m_reached && !m_section && m_amount == 0.0f && !m_isConstant) {
        return;
    }
    const bool isReplay = phGuestPtr<const uint32_t>(g_pReplayMgr)[0x68CF0 / 4] == 1;
    if (isReplay) {
        return;
    }

    AnimSkeleton* const skeleton = phGuestPtr<AnimSkeleton>(m_pSkeleton);
    for (int i = 0; i < m_springCount; ++i) {
        const auto& dofs = Spring(i)->m_pose.m_dofs;
        const int dofCount = dofs.m_count;
        for (int j = 0; j < dofCount; ++j) {
            AnimSkeleton_ReadDof(phGuestPtr<AnimDof>(dofs[j]), 0.0f, skeleton);
        }
    }
    for (int i = 0; i < m_springCount; ++i) {
        UpdateSpring(Spring(i));
    }
    m_isReset = 0;
}
