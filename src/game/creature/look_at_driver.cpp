/**
 * look_at_driver.cpp - pongSkelLookAtDriver, looking at a point by moving bones
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "look_at_driver.hpp"

#include "platform/resource_files.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/animation/ik_parts.hpp"
#include "rage/animation/ik_solver.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/misc/rage_cm_types.hpp"

#include <cmath>
#include <new>

void  Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle);       // @ 0x820C3DA0, 3x3 only
void  Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);               // @ 0x820C3BC8, 3x3 only
void  phMatrix33_Multiply(float* out, const float* a, const float* b);             // @ 0x820D4F88
bool  Float_Approach(float* value, float target, float rate, float timeStep);      // @ 0x820C99B0  moves a value towards a target
extern "C" void rage_DebugLog(const char* format, ...);                             // @ 0x8240E6D0, empty in the retail build

extern "C" float g_cm_frameTime;   // @ 0x825CAEC0
extern uint32_t g_prngState[2];    // @ 0x825CA2C8  value, carry

float g_lookAtSpeedScale = 1.0f;   // @ 0x825C9D6C

namespace {

const phVec4 kWorldUp = {0.0f, 1.0f, 0.0f, 0.0f};  // @ 0x825CB7A0

/** The next 31 bits of the game's random number generator. Expanded inline in the original. */
int32_t NextRandom() {
    const uint64_t product = static_cast<uint64_t>(g_prngState[0]) * 0x5CDCFAA7u + g_prngState[1];
    g_prngState[0] = static_cast<uint32_t>(product);
    g_prngState[1] = static_cast<uint32_t>(product >> 32);
    return static_cast<int32_t>(g_prngState[0] & 0x7FFFFFFF);
}

float AngleBetween(const phVec4& a, const phVec4& b) {
    return rage::cmAngleBetween(reinterpret_cast<const rage::cmVec4&>(a), reinterpret_cast<const rage::cmVec4&>(b));
}

/**
 * For a direction that is further from the z axis of a bone than allowed:
 * turns it back by the excess, which is given as a negative angle.
 */
phVec4 LimitDirection(const phMat44& bone, const phVec4& direction, float excess) {
    const phVec4 axis = phNormalize3(phCross3(bone.row[2], direction));
    phMat44 turn = {{{1.0f, 0.0f, 0.0f}, {0.0f, 1.0f, 0.0f}, {0.0f, 0.0f, 1.0f}}};
    phMat44 rotation;
    Matrix_FromAxisAngle(&rotation, &axis.x, excess);
    Matrix_MultiplyColumns(&turn, &rotation);
    return phRotate(turn, direction);
}

}  // namespace

// ---------------------------------------------------------------------------
// pongLookAtDriver
// ---------------------------------------------------------------------------

/** pongLookAtDriver::Start @ 0x820C9A10 | size: 0x10 [vtable slot 5] */
bool pongLookAtDriver::Start(bool isActive) {
    m_isActive = isActive;
    return isActive;
}

/** pongLookAtDriver::RestartFade @ 0x820C9A78 | size: 0x18 [vtable slot 15] */
void pongLookAtDriver::RestartFade() {
    m_weight = 0.0f;
    m_isFadingIn = true;
}

/** pongLookAtDriver::UpdateWeight @ 0x820C9EC0 | size: 0x38 [vtable slot 20] */
void pongLookAtDriver::UpdateWeight(float speed, float outWeight, float inWeight) {
    Float_Approach(&m_weight, m_isFadingIn ? inWeight : outWeight, speed, g_cm_frameTime);
}

/** pongLookAtDriver::VirtualConstructFromPtr @ 0x820C9D98 | size: 0xF0 */
void pongLookAtDriver::VirtualConstructFromPtr(const rage::ResourceMap& map, pongLookAtDriver* driver) {
    // Characters of low detail have none. The original has no check and reads the type from address 4.
    if (!hostResource_IsThere(driver)) {
        return;
    }
    switch (static_cast<uint32_t>(driver->m_type)) {
    case TYPE_SKELETON:
        new (driver) pongSkelLookAtDriver(map);
        break;
    case TYPE_BLEND:
        new (driver) pongBlendLookAtDriver(map);
        break;
    default:
        rage_DebugLog("pongLookAtDriver::VirtualConstructFromPtr--resource fried for unimplemented pongLookAtDriver subclass rsc c-tor");
        break;
    }
}

// ---------------------------------------------------------------------------
// pongSkelLookAtDriver
// ---------------------------------------------------------------------------

/** pongSkelLookAtDriver::Body::Body @ 0x820D5280 | size: 0x240 */
pongSkelLookAtDriver::Body::Body(const rage::ResourceMap& map) {
    rage::Relocate(m_skeleton, map);
    for (crBoneData*& bone : m_bones) {
        rage::Relocate(bone, map);
    }
}

LookAtMotion::LookAtMotion(const rage::ResourceMap& map) {
    rage::Relocate(m_eyes.m_driver, map);
    rage::Relocate(m_head.m_driver, map);
    rage::Relocate(m_driver, map);
}

/** RelocateMotion @ 0x820D66E8 | size: 0xDC. The motion that a pointer leads to, and the pointer itself. */
static void RelocateMotion(const rage::ResourceMap& map, LookAtMotion*& motion) {
    rage::RelocateObject(motion, map);
}

/** pongSkelLookAtDriver(map), expanded inline in 0x820C9D98. */
pongSkelLookAtDriver::pongSkelLookAtDriver(const rage::ResourceMap& map) : m_body(map) {
    RelocateMotion(map, m_motion);
    rage::Relocate(m_ikSolvers, map);
    rage::Relocate(m_ikBody, map);
}

bool pongSkelLookAtDriver::HasAllBones() const {
    crBoneData* const* const bones = m_body.m_bones;
    return bones[BONE_BELOW_NECK] != nullptr && bones[BONE_NECK] != nullptr && bones[BONE_HEAD] != nullptr &&
           bones[BONE_EYE_A] != nullptr && bones[BONE_EYE_B] != nullptr;
}

phMat44* pongSkelLookAtDriver::GetWorldMatrix(int bone) const {
    return reinterpret_cast<phMat44*>(m_body.m_skeleton->m_boneMatrices[m_body.m_bones[bone]->m_index]);
}

/** pongSkelLookAtDriver::Reset @ 0x820D54C0 | size: 0x54 [vtable slot 1] */
void pongSkelLookAtDriver::Reset() {
    pongLookAtDriver::Reset();
    m_motion->m_eyes.m_state = LookAtEyes::STATE_REST;
    m_motion->m_head.m_state = LookAtHead::STATE_REST;
    m_motion->m_state = LookAtMotion::STATE_STOPPED;
    m_isStartRequested = false;
    m_isStopRequested = false;
}

/** pongSkelLookAtDriver::Start @ 0x820D5518 | size: 0x98 [vtable slot 5] */
bool pongSkelLookAtDriver::Start(bool isActive) {
    if (isActive && HasAllBones()) {
        m_isActive = true;
        m_isFadingIn = true;
        m_isStartRequested = true;
        m_isStopRequested = false;
        m_weight = 0.0f;
        return true;
    }
    m_isActive = false;
    return false;
}

/** pongSkelLookAtDriver::Stop @ 0x820D55B0 | size: 0x18 [vtable slot 6] */
void pongSkelLookAtDriver::Stop() {
    if (m_isActive) {
        m_isStopRequested = true;
    }
}

/** pongSkelLookAtDriver::IsStopping @ 0x820D55C8 | size: 0x28 [vtable slot 7] */
bool pongSkelLookAtDriver::IsStopping() {
    return m_motion->m_state == LookAtMotion::STATE_FADING_OUT || m_motion->m_state == LookAtMotion::STATE_STOP;
}

/** pongSkelLookAtDriver::UpdateBody @ 0x820D5A78 | size: 0x158 [vtable slot 2] */
void pongSkelLookAtDriver::UpdateBody(LookAtTarget* target) {
    if (m_isActive && !HasAllBones()) {
        rage_DebugLog("pongSkelLookAtDriver::UpdateBody--bones are missing.");
    }

    // After FadeOut a third of the effect stays, unless the driver is stopping.
    const bool isStopping =
        m_motion->m_state == LookAtMotion::STATE_FADING_OUT || m_motion->m_state == LookAtMotion::STATE_STOP;
    UpdateWeight(m_fadeSpeed, isStopping ? 0.0f : 0.33f, 1.0f);  // 0.33: a variable @ 0x825C76F4

    m_motion->UpdateState(target);
    if (static_cast<uint32_t>(m_motion->m_state) < LookAtMotion::STATE_FADING_OUT) {
        m_motion->m_fadeOutTime = 1.0f;
    } else if (m_motion->m_state == LookAtMotion::STATE_FADING_OUT) {
        m_motion->m_fadeOutTime -= g_cm_frameTime;
    }
    m_motion->m_head.Update(target);
}

/** pongSkelLookAtDriver::UpdateFace @ 0x820D5BD0 | size: 0xC [vtable slot 3] */
void pongSkelLookAtDriver::UpdateFace(const LookAtTarget* target) {
    m_motion->m_eyes.Update(target);
}

/** pongSkelLookAtDriver::ApplyToFrame @ 0x820D5948 | size: 0x60 [vtable slot 4]. The skeleton has been moved already. */
void pongSkelLookAtDriver::ApplyToFrame(crAnimFrame* frame, bool /*isFace*/) {
    AnimSkeleton* const skeleton = m_body.m_skeleton;
    for (int i = 0, count = frame->m_dofs.m_count; i < count; ++i) {
        AnimSkeleton_ReadDof(frame->m_dofs[i], 0.0f, skeleton);
    }
}

/** pongSkelLookAtDriver::KeepBoneMatrix @ 0x820D55F0 | size: 0x138 */
void pongSkelLookAtDriver::KeepBoneMatrix(int bone) {
    const int index = m_body.m_bones[bone]->m_index;
    phMat44* const world = GetWorldMatrix(bone);
    phMat44 parentInverse = reinterpret_cast<phMat44*>(
        m_body.m_skeleton->m_boneMatrices)[m_body.m_bones[bone]->m_parent->m_index];
    Matrix_InvertOrthonormalInPlace(&parentInverse.row[0].x);

    phMat44& local = m_localMatrices[bone];
    local.row[3] = reinterpret_cast<const phMat44*>(m_body.m_skeleton->m_localBones[index].m_matrix)->row[3];
    phMatrix33_Multiply(&local.row[0].x, &world->row[0].x, &parentInverse.row[0].x);
    m_worldMatrices[bone] = *world;
}

/** pongSkelLookAtDriver::SetBoneMatrix @ 0x820D5728 | size: 0x220 */
void pongSkelLookAtDriver::SetBoneMatrix(const phMat44* matrix, int bone) {
    phMat44 parentInverse = reinterpret_cast<phMat44*>(
        m_body.m_skeleton->m_boneMatrices)[m_body.m_bones[bone]->m_parent->m_index];
    Matrix_InvertOrthonormalInPlace(&parentInverse.row[0].x);

    m_worldMatrices[bone] = *matrix;
    phMatrix33_Multiply(&m_localMatrices[bone].row[0].x, &matrix->row[0].x, &parentInverse.row[0].x);
    *GetWorldMatrix(bone) = *matrix;
    *reinterpret_cast<phMat44*>(m_body.m_skeleton->m_localBones[m_body.m_bones[bone]->m_index].m_matrix) = m_localMatrices[bone];

    for (int next = bone + 1; next <= BONE_HEAD; ++next) {
        const crBoneData* const child = m_body.m_bones[next];
        phMatrix33_Multiply(m_body.m_skeleton->m_boneMatrices[child->m_index],
                            m_body.m_skeleton->m_localBones[child->m_index].m_matrix,
                            m_body.m_skeleton->m_boneMatrices[child->m_parent->m_index]);
    }
}

/**
 * pongSkelLookAtDriver::GetEyeAngleScale @ 0x820D59A8 | size: 0xCC
 *
 * An eye turns half as far up and down as to the sides. The last argument is
 * not used.
 */
float pongSkelLookAtDriver::GetEyeAngleScale(const phVec4* point, float /*unused*/) const {
    const phMat44& head = *GetWorldMatrix(BONE_HEAD);
    const phVec4 offset = *point - head.row[3];
    const float angle = std::atan2(phDot3(head.row[1], offset), phDot3(head.row[0], offset));
    const float s = std::sin(angle);
    const float c = std::cos(angle);
    return std::sqrt(c * c + s * s * 0.25f);
}

// ---------------------------------------------------------------------------
// States
// ---------------------------------------------------------------------------

/** LookAtMotion::UpdateState @ 0x820D6550 | size: 0x194 */
void LookAtMotion::UpdateState(LookAtTarget* target) {
    if (m_driver->m_isStopRequested) {
        m_driver->m_isStopRequested = false;
        m_state = STATE_STOP;
    } else if (m_driver->m_isStartRequested) {
        m_driver->m_isStartRequested = false;
        m_driver->RestartFade();
        m_state = STATE_START;
    } else {
        switch (m_state) {
        case STATE_START:
        case STATE_FOLLOW:
            m_state = STATE_HOLD;
            break;
        case STATE_REST_ONCE:
            if (target->m_isNew) {
                target->m_isNew = false;
            }
            m_state = STATE_FOLLOW;
            break;
        case STATE_HOLD:
            if (target->m_isNew) {
                target->m_isNew = false;
                m_state = STATE_FOLLOW;
            }
            break;
        case STATE_STOP:
            m_driver->FadeOut();
            m_state = STATE_FADING_OUT;
            break;
        case STATE_FADING_OUT:
            if (m_fadeOutTime <= 0.0f && m_driver->GetWeight() <= 0.0f) {
                m_driver->Start(false);
                m_state = STATE_STOPPED;
            }
            break;
        }
    }

    m_head.UpdateState();
    m_eyes.UpdateState();
}

/** LookAtHead::UpdateState @ 0x820D6148 | size: 0x80 */
void LookAtHead::UpdateState() {
    const int32_t motion = m_driver->m_motion->m_state;
    if (motion == LookAtMotion::STATE_STOP) {
        m_state = STATE_HOLD;
    } else if (motion == LookAtMotion::STATE_START) {
        m_state = STATE_START;
    } else if (m_state == STATE_START) {
        m_state = motion == LookAtMotion::STATE_REST_ONCE ? STATE_REST : STATE_FOLLOW;
    } else if (m_state == STATE_HOLD && motion == LookAtMotion::STATE_FADING_OUT) {
        m_state = STATE_FADED_OUT;
    }
}

/** LookAtEyes::UpdateState @ 0x820D5BE0 | size: 0x5C */
void LookAtEyes::UpdateState() {
    const int32_t motion = m_driver->m_motion->m_state;
    if (motion == LookAtMotion::STATE_STOP) {
        m_state = STATE_HOLD;
    } else if (motion == LookAtMotion::STATE_START) {
        m_state = STATE_START;
    } else if (m_state == STATE_HOLD && motion == LookAtMotion::STATE_FADING_OUT) {
        m_state = STATE_FADED_OUT;
    }
}

// ---------------------------------------------------------------------------
// Movement
// ---------------------------------------------------------------------------

/** LookAtEyes::Update @ 0x820D5C40 | size: 0x504 */
void LookAtEyes::Update(const LookAtTarget* target) {
    constexpr int kEyes[] = {pongSkelLookAtDriver::BONE_EYE_A, pongSkelLookAtDriver::BONE_EYE_B};

    switch (m_state) {
    case STATE_START:
        m_isJumpDue = false;
        m_framesLeft = NextRandom() % 5 + 28;
        [[fallthrough]];
    case STATE_REST:
        for (int eye : kEyes) {
            m_driver->KeepBoneMatrix(eye);
        }
        break;

    case STATE_FOLLOW: {
        if (m_isJumpDue) {
            m_isJumpDue = false;
            m_framesLeft = NextRandom() % 5 + 28;
        } else if (--m_framesLeft <= 0) {
            m_isJumpDue = true;
        }

        // One eye decides for both whether the target is too far to the side.
        phVec4 position = target->m_position;
        const phMat44& eyeB = *m_driver->GetWorldMatrix(pongSkelLookAtDriver::BONE_EYE_B);
        const phVec4 direction = eyeB.row[3] - position;
        const float limit = m_driver->m_maxEyeAngle * m_driver->GetEyeAngleScale(&direction, 0.5f);
        const float room = limit - AngleBetween(direction, m_driver->GetWorldMatrix(pongSkelLookAtDriver::BONE_HEAD)->row[2]);
        if (room < 0.0f) {
            position = eyeB.row[3] - LimitDirection(eyeB, direction, room);
        }

        for (int eye : kEyes) {
            phMat44 matrix = *m_driver->GetWorldMatrix(eye);
            const phVec4 toTarget = position - matrix.row[3];
            Matrix_LookAlong(&matrix.row[0].x, &toTarget.x, &kWorldUp.x);
            m_driver->m_worldMatrices[eye] = matrix;
            m_driver->SetBoneMatrix(&m_driver->m_worldMatrices[eye], eye);
        }
        break;
    }

    case STATE_HOLD:
        for (int eye : kEyes) {
            m_driver->SetBoneMatrix(&m_driver->m_worldMatrices[eye], eye);
        }
        break;
    }
}

/** LookAtHead::Update @ 0x820D61C8 | size: 0x384 */
void LookAtHead::Update(const LookAtTarget* target) {
    if (m_state < STATE_FOLLOW || m_state > STATE_FADED_OUT) {
        return;
    }

    phVec4 position = target->m_position;
    const phMat44& neck = *m_driver->GetWorldMatrix(pongSkelLookAtDriver::BONE_NECK);
    const phVec4 direction = neck.row[3] - position;
    const float room = m_driver->m_maxHeadAngle - AngleBetween(direction, neck.row[2]);
    if (room < 0.0f) {
        position = neck.row[3] - LimitDirection(neck, direction, room);
    }

    // The solvers are in the order of crIKBodyHumanoid::GetPart. The spine is left alone.
    rage::crIKSolverSet* const solvers = m_driver->m_ikSolvers;
    rage::crIKSolverSet::Element& head = solvers->m_elements[1];
    const float headWeight = m_driver->m_headWeight;
    head.m_target.m_weight = m_driver->GetWeight() * headWeight;
    head.m_target.m_position = position;
    head.m_target.m_flags |= rage::crIKTarget::kHasPosition;

    rage::crIKSolverSet::Element& spine = solvers->m_elements[0];
    spine.m_target.m_weight = 0.0f;
    spine.m_target.m_position = position;
    spine.m_target.m_flags |= rage::crIKTarget::kHasPosition;

    rage::crIKBodyHumanoid* const body = m_driver->m_ikBody;
    body->m_head.m_reservedAfterHeadBone = m_driver->m_headReserved;
    body->m_head.m_maxSpeed = m_driver->m_headMaxSpeed;
    body->m_spine.m_reservedAfterPelvisBone = m_driver->m_spineReserved;
    body->m_spine.m_maxSpeed = m_driver->m_spineMaxSpeed;

    head.m_solver->m_hasLimits = true;
    // The identity at 0x825CB840. The fourth lane of the translation is not set in the original.
    head.m_solver->m_effector = {{0.0f, 0.0f, 0.0f, 1.0f}, {0.0f, 0.055f, 0.0f, 0.0f}};
    spine.m_solver->m_hasLimits = true;

    const float timeStep = g_cm_frameTime;
    for (int i = 0, count = solvers->m_elements.GetCount(); i < count; ++i) {
        rage::crIKSolverSet::Element& element = solvers->m_elements[i];
        if (element.m_solver != nullptr) {
            element.m_solver->Solve(solvers->m_skeleton, solvers->m_body->GetPart(i), &element.m_target, timeStep);
        }
    }
}
