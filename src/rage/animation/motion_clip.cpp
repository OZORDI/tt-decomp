/**
 * motion_clip.cpp - clips of the motion framework and the skeletons that play them
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "motion_clip.hpp"

#include "rage/animation/anim_math.hpp"
#include "rage/data/resource_map.hpp"
#include "rage/debug_log.h"
#include "rage/math/refined_estimate.hpp"
#include "rage/memory/alternate_allocator.hpp"
#include "rage/misc/rage_cm_types.hpp"

#include <cmath>
#include <cstring>


namespace rage {

namespace {

constexpr float kFrameRate = 30.0f;
constexpr float kSecondsPerFrame = 1.0f / 30.0f;
constexpr int kMeasureSteps = 10;
constexpr float kPerStep = 0.1f;
constexpr float kTimeTolerance = 1e-4f;
constexpr float kDistanceSmoothing = 0.05f;

/** Distance over the ground. Also gives the direction, zero for no distance. */
float MeasureStep(const float* from, const float* to, float* direction) {
    const float x = to[0] - from[0];
    const float z = to[2] - from[2];
    const float lengthSquared = static_cast<float>(static_cast<double>(x) * x + static_cast<double>(z) * z);
    const float scale = RefinedInverseRoot(lengthSquared);
    direction[0] = x * scale;
    direction[1] = 0.0f;
    direction[2] = z * scale;
    direction[3] = 0.0f;
    return RoundedProduct(lengthSquared, scale);
}

bool IsZero(const float* vector) {
    return !(vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2] > 0.0f);
}

}  // namespace

// ── mfMotionClip ────────────────────────────────────────────────────────────

void mfName::Set(const char* first, const char* last) {
    m_text.assign(first, last);
}

mfMotionClip::mfMotionClip(int id) : m_id(id) {}

/**
 * mfMotionClip::mfMotionClip(map) @ 0x822DF348 | size: 0x1B8
 *
 * The boxes and the strings start over; the rest keeps the values that were
 * loaded.
 */
mfMotionClip::mfMotionClip(const ResourceMap& map)
    : m_travel(m_travel),
      m_stepTravel(m_stepTravel),
      m_turn(m_turn),
      m_cycleCount(m_cycleCount),
      m_id(m_id),
      m_frameRate(m_frameRate),
      m_firstFrame(m_firstFrame),
      m_lastFrame(m_lastFrame),
      m_reservedFlag(m_reservedFlag),
      m_clouds(RestoreVector(m_clouds, map)),
      m_reservedValues(RestoreVector(m_reservedValues, map)) {}

/**
 * mfMotionClip::~mfMotionClip @ 0x822DF238 | size: 0xC0, deleting destructor @ 0x822DF2F8
 *
 * Erasing m_clouds: 0x822DF500, 0x822DF558.
 */
mfMotionClip::~mfMotionClip() = default;

// ── mfMotionClipRAGE ────────────────────────────────────────────────────────

/** mfMotionClipRAGE::mfMotionClipRAGE @ 0x822DF910 | size: 0x188 */
mfMotionClipRAGE::mfMotionClipRAGE(int id) : mfMotionClip(id) {
    std::memset(m_reservedMatrix, 0, sizeof(m_reservedMatrix));
    m_displacement.SetIdentity();
}

/** mfMotionClipRAGE::~mfMotionClipRAGE @ 0x822DFAE8 | size: 0xC8 */
mfMotionClipRAGE::~mfMotionClipRAGE() {
    AnimFrame_Clear(&m_frame);
    if (!m_isBorrowed && --m_animation->m_refCount == 0) {
        delete m_animation;
    }
}

/** mfMotionClipRAGE::GetPointCount @ 0x822E02B0 | size: 0x18 */
int mfMotionClipRAGE::GetPointCount() const {
    return m_isLowerBody ? 13 : 31;
}

/** mfMotionClipRAGE::GetBoneCount @ 0x822E02C8 | size: 0x18 */
int mfMotionClipRAGE::GetBoneCount() const {
    return m_hierarchy->GetBoneCount();
}

/** mfMotionClipRAGE::GetPoints @ 0x822E02E0 | size: 0x178 */
int mfMotionClipRAGE::GetPoints(mfPointCloud* points, int frame) {
    crAnimFrame pose;
    AnimFrame_InitFromClip(&pose, m_animation);
    AnimClip_Sample(m_animation, static_cast<float>(frame) * kSecondsPerFrame, &pose, true, true);

    AnimSkeleton* skeleton = m_hierarchy->m_skeleton;
    AnimSkeleton_ApplyFrame(skeleton, &pose);
    AnimSkeleton_CalcBoneMatrices(skeleton);
    if (m_isLowerBody) {
        points->AddLowerBody(m_hierarchy->m_skeleton);
    } else {
        points->AddBody(m_hierarchy->m_skeleton);
    }
    AnimFrame_Clear(&pose);
    return skeleton->m_boneCount;
}

/**
 * mfMotionClipRAGE::Init @ 0x822DFBB0 | size: 0x170
 *
 * Measure takes its memory from the thread's alternate allocator.
 */
bool mfMotionClipRAGE::Init(crAnimation* animation, mfHierarchyRAGE* hierarchy, int frameRate, int /*unused*/) {
    m_frameRate = frameRate;
    m_animation = animation;
    if ((animation->m_flags & crAnimation::kLoops) != 0) {
        rage_DebugLog("MF doesnt like looping .anim files - reexport %s\n", animation->m_name);
        return false;
    }

    AnimFrame_InitFromClip(&m_frame, animation);
    m_hierarchy = hierarchy;
    m_firstFrame = 0;
    m_lastFrame = static_cast<int>(m_animation->m_duration * kFrameRate + 1.5f) - 1;
    if (const char* const name = m_animation->m_name) {
        m_name.Set(name, name + std::strlen(name));
    }
    {
        AlternateAllocatorScope alternateAllocator;
        Measure();
    }
    return true;
}

/** mfMotionClipRAGE::SetTime @ 0x822E0458 | size: 0x178 */
void mfMotionClipRAGE::SetTime(float time) {
    if (time < 0.0f || time > GetLength() + kTimeTolerance) {
        rage_DebugLog("time out of range:%f not in [0, %f]\n", time, GetLength());
    }
    AnimClip_Sample(m_animation, GetFirstTime() + time, &m_frame, !m_interpolates, true);
    m_time = time;
}

/** mfMotionClipRAGE::GetMoverMatrix @ 0x822E05D0 | size: 0xDC */
mfMatrix mfMotionClipRAGE::GetMoverMatrix(float frame) const {
    mfMatrix matrix;
    crAnimFrame pose;
    AnimFrame_InitMover(&pose);
    AnimClip_Sample(m_animation, GetFirstTime() + frame / static_cast<float>(m_frameRate), &pose, false, true);
    AnimFrame_GetMoverMatrix(matrix, &pose);
    return matrix;
}

/** mfMotionClipRAGE::GetRootMatrix @ 0x822E06B0 | size: 0xFC */
mfMatrix mfMotionClipRAGE::GetRootMatrix(float frame) const {
    mfMatrix matrix;
    crAnimFrame pose;
    AnimFrame_AddDof(&pose, kAnimDofTranslation, 0, kAnimDofVector);
    AnimFrame_AddDof(&pose, kAnimDofRotation, 0, kAnimDofQuaternion);
    AnimClip_Sample(m_animation, GetFirstTime() + frame / static_cast<float>(m_frameRate), &pose, false, true);
    AnimFrame_GetMatrix(&pose, kAnimDofTranslation, kAnimDofRotation, 0, matrix);
    return matrix;
}

/**
 * mfMotionClipRAGE::CountPoseTurns @ 0x822DF6E8 | size: 0x228
 *
 * Follows how much the pose differs from the first one and counts how often
 * that goes from growing to shrinking or back, starting at one.
 */
int mfMotionClipRAGE::CountPoseTurns() {
    mfNativeAnimationController controller(this);
    const int count = m_lastFrame - m_firstFrame + 1;
    crAnimFrame first;
    AnimFrame_InitFromClip(&first, m_animation);
    AnimClip_Sample(m_animation, 0.0f, &first, true, true);

    int turns = 1;
    float average = 0.0f;
    float lastDifference = 0.0f;
    for (int i = 0; i < count; ++i) {
        mfMotionClipRAGE* clip = controller.m_clip;
        clip->SetTime(clip->GetLength() * (static_cast<float>(i) / static_cast<float>(count - 1)));
        const float distance = GetPoseDistance(&clip->m_frame, &first);
        if (i > 0) {
            const float difference = distance - average;
            if (difference * lastDifference < 0.0f) {
                ++turns;
            }
            lastDifference = difference;
        } else {
            average = distance;
        }
        average += (distance - average) * kDistanceSmoothing;
    }
    return turns;
}

/** mfMotionClipRAGE::Measure @ 0x822DFD20 | size: 0x590 */
void mfMotionClipRAGE::Measure() {
    m_turn = 0.0f;
    m_travel = 0.0f;
    {
        mfNativeAnimationController controller(this);
        controller.Start();
        const AnimLocalBone* root = &controller.m_skeleton.m_localBones[0];
        controller.Start();

        alignas(16) float position[4];
        GetJointPosition(position, root);
        alignas(16) float lastDirection[4] = {0.0f, 0.0f, 0.0f, 0.0f};
        const float step = GetLength() * kPerStep;
        int turnCount = 0;
        for (float time = step; time <= GetLength(); time += step) {
            controller.Update(step);
            alignas(16) float nextPosition[4];
            GetJointPosition(nextPosition, root);
            alignas(16) float direction[4];
            m_travel += MeasureStep(position, nextPosition, direction);
            if (!IsZero(lastDirection) && !IsZero(direction)) {
                m_turn += GetSignedAngle(lastDirection, direction);
                ++turnCount;
            }
            std::memcpy(lastDirection, direction, sizeof(lastDirection));
            std::memcpy(position, nextPosition, sizeof(position));
        }
        if (turnCount > 0) {
            m_turn *= kPerStep;
        }
        m_stepTravel = m_travel * kPerStep;
    }
    {
        mfNativeAnimationController controller(this);
        SetTime(0.0f);
        controller.ApplyFrame(controller.GetFrame());
        m_cycleCount = static_cast<int>(std::floor(static_cast<float>(CountPoseTurns()) * 0.5f));
    }

    const mfMatrix first = GetRootMatrix(static_cast<float>(m_firstFrame));
    mfMatrix last = GetRootMatrix(static_cast<float>(m_lastFrame));
    mfMatrix inverse;
    Matrix_Invert(inverse, first);
    Matrix_Multiply(m_displacement, inverse, last);
    const mfMatrix movement = m_displacement;
    Matrix_Invert(m_displacement, movement);
}

// ── mfHierarchyRAGE ─────────────────────────────────────────────────────────

/** mfHierarchyRAGE::~mfHierarchyRAGE @ 0x822E07F8 | size: 0x78 */
mfHierarchyRAGE::~mfHierarchyRAGE() {
    if (m_skeleton != nullptr) {
        AnimSkeleton_Delete(m_skeleton);
    }
}

/** mfHierarchyRAGE::GetBoneCount @ 0x822E0870 | size: 0x10 */
int mfHierarchyRAGE::GetBoneCount() const {
    return m_skeleton->m_boneCount;
}

/** mfHierarchyRAGE::FreeWork @ 0x822E0880 | size: 0x18 */
void mfHierarchyRAGE::FreeWork(void* /*unused*/, void** work) {
    ::operator delete(*work);
}

// ── Controllers ─────────────────────────────────────────────────────────────

mfAnimationController::mfAnimationController(crSkeletonData* bones) {
    AnimSkeleton_Construct(&m_skeleton, bones->m_boneCount, 1);
    AnimSkeleton_Init(&m_skeleton, bones, nullptr);
}

/** mfAnimationController::~mfAnimationController @ 0x822DF5D8 | size: 0x5C */
mfAnimationController::~mfAnimationController() {
    AnimSkeleton_Destroy(&m_skeleton);
}

/** mfAnimationController::ApplyFrame @ 0x822E1118 | size: 0xA8 */
void mfAnimationController::ApplyFrame(const crAnimFrame* frame) {
    AnimSkeleton_ApplyFrame(&m_skeleton, frame);
    AnimSkeleton_CalcBoneMatrices(&m_skeleton);
}

/** mfNativeAnimationController::mfNativeAnimationController @ 0x822E0CF0 | size: 0x70 */
mfNativeAnimationController::mfNativeAnimationController(mfMotionClipRAGE* clip)
    : mfAnimationController(clip->m_hierarchy->m_skeleton->m_data), m_clip(clip) {}

/** mfNativeAnimationController::Start @ 0x822E0D60 | size: 0x68 */
void mfNativeAnimationController::Start() {
    m_clip->SetTime(0.0f);
    ApplyFrame(GetFrame());
}

/** mfNativeAnimationController::Update @ 0x822E0DC8 | size: 0x1E8 */
void mfNativeAnimationController::Update(float timeStep) {
    float time = m_clip->m_time + timeStep;
    if (time > m_clip->GetLength()) {
        const float length = m_clip->GetLength();
        while (time > length) {
            time -= m_clip->GetLength();
        }
    }
    m_clip->SetTime(time);
    ApplyFrame(GetFrame());
}

/** mfNativeAnimationController::GetLength @ 0x822E0FB0 | size: 0x60 */
float mfNativeAnimationController::GetLength() const {
    return m_clip->GetLength();
}

/** mfNativeAnimationController::GetFrame @ 0x822E1010 | size: 0x10 */
crAnimFrame* mfNativeAnimationController::GetFrame() {
    return &m_clip->m_frame;
}

}  // namespace rage
