/**
 * look_at_blend_driver.cpp - pongBlendLookAtDriver, looking at a point by blending poses
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The frames of a clip are poses that look in different directions. The three
 * around the wanted direction are mixed.
 */

#include "look_at_driver.hpp"

#include "game/creature/locomotion_state_internal.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/misc/rage_cm_types.hpp"

#include <algorithm>
#include <cmath>
#include <new>

namespace rage {
float cmAngleBetween(const cmVec4& a, const cmVec4& b);  // @ 0x8223ABE0
}
void  Matrix_FromAxisAngle(phMat44* matrix, const float* axis, float angle);       // @ 0x820C3DA0, 3x3 only
void  Matrix_MultiplyColumns(phMat44* matrix, const phMat44* right);               // @ 0x820C3BC8, 3x3 only
void  Matrix_RotateLocalX(phMat44* matrix, float angle);                           // @ 0x820D05A0
void  Matrix_GetEulers(const phMat44* matrix, float* outAngles);                   // @ 0x820D0658
void  ph_MoveTowardTarget2D(void* position, const float* target, float speed, float timeStep);  // @ 0x820C9CF8
bool  Float_Approach(float* value, float target, float rate, float timeStep);      // @ 0x820C99B0 (was pongPlayer_99B0_g)  moves a value towards a target

extern "C" float g_cm_frameTime;  // @ 0x825CAEC0

namespace {

constexpr float kHalfPi        = 1.5707964f;     // @ 0x8202CFF0
constexpr float kInversePi     = 0.31830987f;    // @ 0x82079B38
constexpr float kFourOverPi    = 1.2732395f;     // @ 0x82079F28
constexpr float kSecondsPerFrame = 1.0f / 30.0f; // @ 0x82079BB8
constexpr float kFramesPerSecond = 30.0f;        // @ 0x82079BBC
constexpr float kPosesExchanged  = 0.5f;         // @ 0x8202D10C

float ClampSigned(float v) {
    v = v >= -1.0f ? v : -1.0f;
    return v >= 1.0f ? 1.0f : v;
}

phMat44* WorldMatrix(const AnimSkeleton* skeleton, const AnimBone* bone) {
    return reinterpret_cast<phMat44*>(skeleton->m_boneMatrices[bone->m_index]);
}

/** Loads a pointer to an object of a resource and restores the object. */
template <typename T>
void Restore(T*& pointer, const rage::ResourceMap& map) {
    rage::Relocate(pointer, map);
    if (pointer != nullptr) {
        new (pointer) T(map);
    }
}

template <typename T>
void DeleteAndClear(T*& object) {
    delete object;
    object = nullptr;
}

int PoseCount(const AnimClip* clip) {
    return static_cast<int>(clip->m_duration * kFramesPerSecond + 1.0f);
}

bool IsNeutral(const LookAtAim& aim) {
    return std::fabs(aim.x) < 1e-4f && std::fabs(aim.y) < 1e-4f;  // @ 0x82079B18
}

/**
 * Weights of the corners of a triangle for a point; they add up to 1. Outside
 * the triangle the nearest side or corner counts and the result is true.
 * @ 0x820C9AC0 | size: 0x238
 */
bool CalcTriangleWeights(float* weightA, float* weightB, float* weightC, const LookAtAim* point,
                         const LookAtAim* a, const LookAtAim* b, const LookAtAim* c) {
    const phVec4 corners[3] = {{a->x, a->y, 0.0f, 0.0f}, {b->x, b->y, 0.0f, 0.0f}, {c->x, c->y, 0.0f, 0.0f}};
    const phVec4 center = {point->x, point->y, 0.0f, 0.0f};
    const phVec4 normal = phCross3(corners[1] - corners[0], corners[2] - corners[0]);

    // The weight of a corner is the size of the triangle that the point makes with the other two.
    bool  isOutside = false;
    float weights[3];
    float sum = 0.0f;
    for (int i = 0; i < 3; ++i) {
        const phVec4 area = phCross3(corners[i] - center, corners[(i + 1) % 3] - center);
        float& weight = weights[(i + 2) % 3];
        if (phDot3(area, normal) > 0.0f) {
            weight = std::sqrt(phDot3(area, area));
            sum += weight;
        } else {
            weight = 0.0f;
            isOutside = true;
        }
    }

    const float scale = std::fabs(sum - 1.0f) > 1e-4f ? 1.0f / sum : 1.0f;
    *weightA = weights[0] * scale;
    *weightB = weights[1] * scale;
    *weightC = weights[2] * scale;
    return isOutside;
}

/** Blends poses of a clip; weights[i] is the share of pose i in what the poses up to it give together. */
void BlendPoses(const float (&weights)[3], const float (&poses)[3], AnimFrame* frame, AnimFrame* scratch,
                const AnimClip* clip, bool resetMissing) {
    for (int i = 0, count = frame->m_dofs.m_count; i < count; ++i) {
        frame->m_dofs[i]->SetToIdentity();
    }
    for (int i = 0; i < 3; ++i) {
        AnimClip_Sample(clip, poses[i] * kSecondsPerFrame, scratch, true, resetMissing);
        AnimFrame_Blend(frame, scratch, nullptr, nullptr, nullptr, ClampUnit(weights[i]), AnimDof_BlendCallback, 0);
    }
}

}  // namespace

// ---------------------------------------------------------------------------
// Construction
// ---------------------------------------------------------------------------

/**
 * pongBlendLookAtDriver(map) @ 0x820D0790 | size: 0x2F8 (was game_0790)
 *
 * The frames and filters are restored by 0x820C2C50 and 0x820C2CA0. A driver
 * without a skeleton is left as it is.
 */
pongBlendLookAtDriver::pongBlendLookAtDriver(const rage::ResourceMap& map) {
    if (m_skeleton == nullptr) {
        return;
    }
    rage::Relocate(m_skeleton, map);
    rage::Relocate(m_referenceBone, map);
    rage::Relocate(m_bentBones[2], map);
    rage::Relocate(m_bentBones[0], map);
    rage::Relocate(m_bentBones[1], map);
    rage::Relocate(m_eyeBones[0], map);
    rage::Relocate(m_eyeBones[1], map);
    rage::Relocate(m_uprightBodyClip, map);
    rage::Relocate(m_crouchedBodyClip, map);
    Restore(m_bodyFilter, map);
    Restore(m_bodyFrame, map);
    Restore(m_bodyScratch, map);
    rage::Relocate(m_uprightFaceClip, map);
    rage::Relocate(m_crouchedFaceClip, map);
    Restore(m_eyeFilterA, map);
    Restore(m_eyeScratchA, map);
    Restore(m_eyeFrameA, map);
    Restore(m_eyeFilterB, map);
    Restore(m_eyeScratchB, map);
    Restore(m_eyeFrameB, map);
}

/** pongBlendLookAtDriver::~pongBlendLookAtDriver @ 0x820D0A88 | size: 0x198; vtable slot 0 @ 0x820D0740 | size: 0x50 */
pongBlendLookAtDriver::~pongBlendLookAtDriver() {
    m_skeleton = nullptr;
    m_referenceBone = nullptr;
    m_bentBones[2] = nullptr;
    m_bentBones[0] = nullptr;
    m_bentBones[1] = nullptr;
    m_eyeBones[0] = nullptr;
    m_eyeBones[1] = nullptr;
    m_uprightBodyClip = nullptr;
    m_crouchedBodyClip = nullptr;
    m_uprightFaceClip = nullptr;
    m_crouchedFaceClip = nullptr;
    DeleteAndClear(m_eyeFilterA);
    DeleteAndClear(m_eyeFrameA);
    DeleteAndClear(m_eyeScratchA);
    DeleteAndClear(m_eyeFilterB);
    DeleteAndClear(m_eyeFrameB);
    DeleteAndClear(m_eyeScratchB);
    DeleteAndClear(m_bodyFilter);
    DeleteAndClear(m_bodyFrame);
    DeleteAndClear(m_bodyScratch);
}

/** pongBlendLookAtDriver::Reset @ 0x820D0C20 | size: 0x60 [vtable slot 1] */
void pongBlendLookAtDriver::Reset() {
    pongLookAtDriver::Reset();
    m_bodyAim = {0.0f, 0.0f};
    m_eyeAimA = {0.0f, 0.0f};
    m_eyeAimB = {0.0f, 0.0f};
    m_unkA8 = false;
    m_unkC8 = false;
    m_uprightTarget = 1.0f;
    m_upright = 1.0f;
    m_isStopping = false;
}

// ---------------------------------------------------------------------------
// Starting and stopping
// ---------------------------------------------------------------------------

/** pongBlendLookAtDriver::Start @ 0x820D16F8 | size: 0x3C [vtable slot 5] */
bool pongBlendLookAtDriver::Start(bool isActive) {
    m_isActive = m_skeleton != nullptr && isActive;
    m_weight = 0.0f;
    m_isFadingIn = true;
    m_isStopping = false;
    return m_isActive;
}

/** pongBlendLookAtDriver::Stop @ 0x820D1738 | size: 0x14 [vtable slot 6] */
void pongBlendLookAtDriver::Stop() {
    m_isStopping = true;
    m_isFadingIn = false;
}

/** pongBlendLookAtDriver::Interrupt @ 0x820D1758 | size: 0x18 [vtable slot 9] */
void pongBlendLookAtDriver::Interrupt() {
    m_unkA8 = false;
    m_isInterrupted = true;
    m_unkC8 = false;
}

/** pongBlendLookAtDriver::GetWeight @ 0x820D0CA0 | size: 0x2C [vtable slot 18] (was CalculateBlendFactor) */
float pongBlendLookAtDriver::GetWeight() {
    return std::fabs(m_upright - kPosesExchanged) * 2.0f * m_weight;
}

/** pongBlendLookAtDriver::UpdateWeight @ 0x820D0CD0 | size: 0xD0 [vtable slot 20] */
void pongBlendLookAtDriver::UpdateWeight(float speed, float outWeight, float inWeight) {
    pongLookAtDriver::UpdateWeight(speed, outWeight, inWeight);

    const float before = m_upright;
    if (before != m_uprightTarget) {
        Float_Approach(&m_upright, m_uprightTarget, 1.0f, g_cm_frameTime);
        if (before > kPosesExchanged && m_upright <= kPosesExchanged) {
            m_usesCrouchedPoses = true;
        } else if (before < kPosesExchanged && m_upright >= kPosesExchanged) {
            m_usesCrouchedPoses = false;
        }
    }
}

// ---------------------------------------------------------------------------
// Aim
// ---------------------------------------------------------------------------

/** pongBlendLookAtDriver::GetAimMatrix @ 0x820D1EC0 | size: 0x178 */
void pongBlendLookAtDriver::GetAimMatrix(phMat44* out, bool isFace) const {
    if (isFace) {
        *out = *WorldMatrix(m_skeleton, m_bentBones[2]);
        return;
    }
    *out = *WorldMatrix(m_skeleton, m_referenceBone);
    out->row[3] = WorldMatrix(m_skeleton, m_bentBones[2])->row[3];

    const phVec4 up = {0.0f, 1.0f, 0.0f, 0.0f};
    const float angle = rage::cmAngleBetween(reinterpret_cast<const rage::cmVec4&>(out->row[1]),
                                           reinterpret_cast<const rage::cmVec4&>(up));
    if (angle > 0.001f) {  // @ 0x8202D168
        const phVec4 axis = phCross3(out->row[1], up);
        phMat44 rotation;
        Matrix_FromAxisAngle(&rotation, &axis.x, angle);
        Matrix_MultiplyColumns(out, &rotation);
    }
}

/** pongBlendLookAtDriver::CalcAim @ 0x820D1770 | size: 0x140 */
void pongBlendLookAtDriver::CalcAim(LookAtAim* out, const phVec4* target, float scaleX, float scaleY,
                                    float offsetX, float offsetY, const phMat44* matrix) const {
    const phVec4 local = phUnrotate(*matrix, *target - matrix->row[3]);
    const float distance = std::sqrt(local.z * local.z + (local.x * local.x + local.y * local.y));
    const float yaw = std::atan2(local.x, -local.z);
    const float pitch = kHalfPi - std::acos(local.y / distance);
    out->y = ClampSigned(pitch * scaleY * kFourOverPi + offsetY);
    out->x = ClampSigned(yaw * scaleX * kFourOverPi + offsetX);
}

/** pongBlendLookAtDriver::UpdateBody @ 0x820D0DA0 | size: 0x30C [vtable slot 2] */
void pongBlendLookAtDriver::UpdateBody(LookAtTarget* target) {
    UpdateWeight(2.5f, 0.0f, 1.0f);
    if (m_isStopping && GetWeight() <= 0.0f) {
        m_isStopping = false;
        m_isActive = false;
    }

    phMat44 matrix;
    GetAimMatrix(&matrix, false);
    const LookAtAimRange& range = GetAimRange();
    LookAtAim aim;
    CalcAim(&aim, &target->m_position, range.m_scaleX, range.m_scaleY, range.m_offsetX, range.m_offsetY, &matrix);
    ph_MoveTowardTarget2D(&m_bodyAim, &aim.x, m_bodySpeed * g_lookAtSpeedScale, g_cm_frameTime);

    m_bodyAim.y = (m_bodyAim.y + 1.0f) * 0.5f * (range.m_highest - range.m_lowest) + range.m_lowest;
    if (range.m_neutralY != 0.0f) {
        float neutral = range.m_neutralY >= -0.9f ? range.m_neutralY : -0.9f;
        neutral = neutral >= 0.9f ? 0.9f : neutral;
        const float y = ClampSigned(m_bodyAim.y);
        m_bodyAim.y = neutral + (y < 0.0f ? neutral + 1.0f : 1.0f - neutral) * y;
    }

    const AnimClip* const clip = GetBodyClip();
    switch (PoseCount(clip)) {
    case 5:
        SampleFivePoses(&m_bodyAim, m_bodyFrame, m_bodyScratch, clip);
        break;
    case 9:
        SampleNinePoses(&m_bodyAim, m_bodyFrame, m_bodyScratch, clip);
        break;
    default:
        nop_8240E6D0("pongBlendLookAtDriver::UpdateBody--%i poses not supported.\n", PoseCount(clip));
        break;
    }
}

/** pongBlendLookAtDriver::UpdateFace @ 0x820D10B0 | size: 0x200 [vtable slot 3] */
void pongBlendLookAtDriver::UpdateFace(const LookAtTarget* target) {
    // The eyes are 5 cm to both sides of the head's bone.
    phMat44 matrix;
    GetAimMatrix(&matrix, true);
    LookAtAim aimA;
    matrix.row[3] = matrix.row[3] + matrix.row[0] * -0.05f;
    CalcAim(&aimA, &target->m_position, m_faceScale, m_faceScale, 0.0f, 0.0f, &matrix);
    LookAtAim aimB;
    matrix.row[3] = matrix.row[3] + matrix.row[0] * 0.1f;
    CalcAim(&aimB, &target->m_position, m_faceScale, m_faceScale, 0.0f, 0.0f, &matrix);

    ph_MoveTowardTarget2D(&m_eyeAimA, &aimA.x, m_faceSpeed, g_cm_frameTime);
    ph_MoveTowardTarget2D(&m_eyeAimB, &aimB.x, m_faceSpeed, g_cm_frameTime);

    const AnimClip* const clip = GetFaceClip();
    if (PoseCount(clip) == 9) {
        SampleNinePoses(&m_eyeAimA, m_eyeFrameA, m_eyeScratchA, clip);
        SampleNinePoses(&m_eyeAimB, m_eyeFrameB, m_eyeScratchB, clip);
    } else {
        nop_8240E6D0("pongBlendLookAtDriver::UpdateFace--%i poses not supported.\n", PoseCount(clip));
    }
}

// ---------------------------------------------------------------------------
// Poses
// ---------------------------------------------------------------------------

/** pongBlendLookAtDriver::SampleFivePoses @ 0x820D18B0 | size: 0x300 */
void pongBlendLookAtDriver::SampleFivePoses(const LookAtAim* aim, AnimFrame* frame, AnimFrame* scratch,
                                            const AnimClip* clip) const {
    if (IsNeutral(*aim)) {
        AnimClip_Sample(clip, 0.0f, scratch, true, true);
        AnimFrame_Blend(frame, scratch, nullptr, nullptr, nullptr, 1.0f, AnimDof_BlendCallback, 0);
        return;
    }

    // Poses 1 to 4 look right, up, left and down.
    static constexpr LookAtAim kDirections[4] = {{1.0f, 0.0f}, {0.0f, 1.0f}, {-1.0f, 0.0f}, {0.0f, -1.0f}};
    int first;
    if (aim->x >= 0.0f) {
        first = aim->y >= 0.0f ? 0 : 3;
    } else {
        first = aim->y >= 0.0f ? 1 : 2;
    }
    const int second = (first + 1) % 4;
    const LookAtAim center = {0.0f, 0.0f};
    const float poses[3] = {0.0f, first + 1.0f, second + 1.0f};

    float weights[3];
    CalcTriangleWeights(&weights[0], &weights[1], &weights[2], aim, &center, &kDirections[first], &kDirections[second]);
    weights[1] = weights[1] / (weights[1] + weights[0]);
    weights[0] = 1.0f;
    BlendPoses(weights, poses, frame, scratch, clip, true);
}

/** pongBlendLookAtDriver::SampleNinePoses @ 0x820D1BB0 | size: 0x30C */
void pongBlendLookAtDriver::SampleNinePoses(const LookAtAim* aim, AnimFrame* frame, AnimFrame* scratch,
                                            const AnimClip* clip) const {
    if (IsNeutral(*aim)) {
        AnimClip_Sample(clip, 0.0f, scratch, true, false);
        AnimFrame_Blend(frame, scratch, nullptr, nullptr, nullptr, 1.0f, AnimDof_BlendCallback, 0);
        return;
    }

    // Poses 1 to 8 go around in steps of 45 degrees, from right over up to left and down.
    static constexpr LookAtAim kDirections[8] = {{1.0f, 0.0f},  {1.0f, 1.0f},   {0.0f, 1.0f},  {-1.0f, 1.0f},
                                                 {-1.0f, 0.0f}, {-1.0f, -1.0f}, {0.0f, -1.0f}, {1.0f, -1.0f}};
    const float turn = std::atan2(aim->y, aim->x) * kInversePi + 1.0f;
    const int sector = std::min(static_cast<int>(std::floor(turn * 4.0f)), 7);  // 0: begins at the left
    const int first = (sector + 4) % 8;
    const int second = (first + 1) % 8;
    const LookAtAim center = {0.0f, 0.0f};
    const float poses[3] = {0.0f, static_cast<float>(first + 1), static_cast<float>(second + 1)};

    float weights[3];
    CalcTriangleWeights(&weights[0], &weights[1], &weights[2], aim, &center, &kDirections[first], &kDirections[second]);
    weights[1] = weights[1] / (weights[1] + weights[0]);
    weights[0] = 1.0f;
    BlendPoses(weights, poses, frame, scratch, clip, false);
}

/** Blends a pose into a frame, as far as the filter and the driver's weight say. */
void pongBlendLookAtDriver::ApplyFiltered(AnimFrame* frame, const AnimFrame* pose, const AnimBoneWeightFilter* filter,
                                          float weight) {
    AnimFrame_Blend(frame, pose, nullptr, AnimFilter_BoneWeight, filter, ClampUnit(weight * GetWeight()),
                    AnimDof_BlendCallback, 0);
}

/** Turns a bone about its x axis and moves it. */
void pongBlendLookAtDriver::OffsetBone(const AnimBone* bone, float angle, float y, float z) {
    phMat44* const local = reinterpret_cast<phMat44*>(m_skeleton->m_localBones[bone->m_index].m_matrix);
    Matrix_RotateLocalX(local, angle);
    local->row[3].y = y;
    local->row[3].z = z;
}

/** pongBlendLookAtDriver::ApplyToFrame @ 0x820D12B0 | size: 0x448 [vtable slot 4] */
void pongBlendLookAtDriver::ApplyToFrame(AnimFrame* frame, bool isFace) {
    if (isFace) {
        ApplyFiltered(frame, m_eyeFrameA, m_eyeFilterA, m_faceWeight);
        ApplyFiltered(frame, m_eyeFrameB, m_eyeFilterB, m_faceWeight);
        AnimSkeleton_ApplyFrame(m_skeleton, frame);
        AnimSkeleton_CalcBoneMatricesFrom(m_skeleton, m_eyeBones[0]);
        AnimSkeleton_CalcBoneMatricesFrom(m_skeleton, m_eyeBones[1]);
        return;
    }

    ApplyFiltered(frame, m_bodyFrame, m_bodyFilter, m_bodyWeight);
    AnimSkeleton_ApplyFrame(m_skeleton, frame);
    AnimSkeleton_CalcBoneMatricesFrom(m_skeleton, m_bentBones[0]);

    // While the creature crouches, three bones share what it is bent forwards
    // more than usual, so that it looks up.
    const phMat44 reference = *WorldMatrix(m_skeleton, m_referenceBone);
    float eulers[4];
    Matrix_GetEulers(&reference, eulers);
    const float pitch = eulers[0] - m_restPitch;
    const float weight = std::min(GetWeight(), 1.0f - m_upright);
    const float bendY = m_bendY * weight;
    const float bendZ = m_bendZ * weight;
    const float angle = weight * pitch * (-1.0f / 3.0f);
    for (int i = 0; i < 3; ++i) {
        OffsetBone(m_bentBones[i], angle, m_bentBoneRest[i][0] + bendY, m_bentBoneRest[i][1] - bendZ);
    }
    AnimSkeleton_CalcBoneMatricesFrom(m_skeleton, m_bentBones[0]);
    for (int i = 0, count = frame->m_dofs.m_count; i < count; ++i) {
        AnimSkeleton_ReadDof(frame->m_dofs[i], 0.0f, m_skeleton);
    }
}
