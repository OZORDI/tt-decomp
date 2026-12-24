/**
 * ik_parts.cpp - the parts of a body and their bones
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ik_parts.hpp"

#include "physics/ph_heap.hpp"
#include "rage/animation/anim_math.hpp"

#include <math.h>

extern "C" void rage_DebugLog(const char* format, ...);  // debug print, empty in this build @ 0x8240E6D0

namespace rage {

// ── Bone lists ──────────────────────────────────────────────────────────────

/**
 * crIKBoneList::Allocate @ 0x821379C8 | size: 0x94
 *
 * The original constructs each pointer with 0x82121B00, which sets it to null
 * unless the object is part of a resource that is being loaded.
 */
void crIKBoneList::Allocate(uint16_t capacity) {
    m_bones = capacity != 0 ? new AnimBone*[capacity]() : nullptr;
    m_capacity = capacity;
}

/** Empties the list and makes room. Inline in both callers. */
void crIKBoneList::Reset(uint16_t capacity) {
    rage_free(m_bones);
    m_bones = nullptr;
    m_count = 0;
    m_capacity = 0;
    Allocate(capacity);
}

// ── Spine ───────────────────────────────────────────────────────────────────

/** crIKSpine::~crIKSpine @ 0x82135A28 | size: 0x78 */
crIKSpine::~crIKSpine() {
    if (m_spineBones.m_capacity != 0) {
        rage_free(m_spineBones.m_bones);
    }
}

/** crIKSpine::Init @ 0x821366D0 | size: 0x1A8 */
bool crIKSpine::Init(const AnimSkeletonData* skeleton, crIKBodyBoneFinder* finder) {
    m_rootBone = finder->FindBone(skeleton, 0, 0, 0);
    if (m_rootBone == nullptr) {
        rage_DebugLog("crIKSpine::Init - failed to find root bone");
        return false;
    }

    const int count = finder->GetBoneCount(skeleton, 1, 0);
    if (count < 1) {
        rage_DebugLog("crIKSpine::Init - spine bone count < 1");
        return false;
    }
    m_spineBones.Reset(static_cast<uint16_t>(count));
    for (int i = 0; i < count; i++) {
        m_spineBones.Add(finder->FindBone(skeleton, 1, i, 0));
        if (m_spineBones.m_bones[i] == nullptr) {
            rage_DebugLog("crIKSpine::Init - failed to find spine bone %d", i);
            return false;
        }
    }

    m_pelvisBone = finder->FindBone(skeleton, 2, 0, 0);
    if (m_pelvisBone == nullptr) {
        rage_DebugLog("crIKSpine::Init - failed to find pelvis bone");
        return false;
    }
    return true;
}

/** crIKSpine::GetBoneCount @ 0x821359E0 | size: 0xC */
int crIKSpine::GetBoneCount() const {
    return m_spineBones.m_count + 2;
}

/** crIKSpine::GetBone @ 0x82136878 | size: 0x50 */
AnimBone* crIKSpine::GetBone(int index) const {
    if (index == 0) {
        return m_rootBone;
    }
    if (index - 1 < m_spineBones.m_count) {
        return m_spineBones.m_bones[index - 1];
    }
    return index - m_spineBones.m_count + 1 == 2 ? m_pelvisBone : nullptr;
}

/** crIKSpine::GetEndBone @ 0x821359F0 | size: 0x34 — the last bone of the spine */
AnimBone* crIKSpine::GetEndBone() const {
    const int last = m_spineBones.m_count - 1;
    return last < m_spineBones.m_count ? m_spineBones.m_bones[last] : nullptr;
}

// ── Head ────────────────────────────────────────────────────────────────────

/** crIKHead::~crIKHead @ 0x82135AA0 | size: 0x78 */
crIKHead::~crIKHead() {
    if (m_neckBones.m_capacity != 0) {
        rage_free(m_neckBones.m_bones);
    }
}

/** crIKHead::Init @ 0x82136930 | size: 0x1A8 */
bool crIKHead::Init(const AnimSkeletonData* skeleton, crIKBodyBoneFinder* finder) {
    m_spineBone = finder->FindBone(skeleton, 0, 0, 0);
    if (m_spineBone == nullptr) {
        rage_DebugLog("crIKHead::Init - failed to find spine bone");
        return false;
    }

    const int count = finder->GetBoneCount(skeleton, 1, 0);
    if (count < 1) {
        rage_DebugLog("crIKHead::Init - neck bone count < 1");
        return false;
    }
    m_neckBones.Reset(static_cast<uint16_t>(count));
    for (int i = 0; i < count; i++) {
        m_neckBones.Add(finder->FindBone(skeleton, 1, i, 0));
        if (m_neckBones.m_bones[i] == nullptr) {
            rage_DebugLog("crIKHead::Init - failed to find neck bone %d", i);
            return false;
        }
    }

    m_headBone = finder->FindBone(skeleton, 2, 0, 0);
    if (m_headBone == nullptr) {
        rage_DebugLog("crIKHead::Init - failed to find head bone");
        return false;
    }
    return true;
}

/** crIKHead::GetBone @ 0x82136AD8 | size: 0x48 */
AnimBone* crIKHead::GetBone(int index) const {
    if (index == 0) {
        return m_spineBone;
    }
    const int headIndex = m_neckBones.m_count + 1;
    if (index < headIndex) {
        return m_neckBones.m_bones[index - 1];
    }
    return index == headIndex ? m_headBone : nullptr;
}

// ── Limbs ───────────────────────────────────────────────────────────────────

/**
 * crIKLimb::Init @ 0x82136B98 | size: 0x5E0
 *
 * The roll axis is the axis of the lower bone that points to the appendage, the
 * bend axis the first other one with limits. If one is not found, the value of
 * the constructor stays.
 */
bool crIKLimb::Init(const AnimSkeletonData* skeleton, crIKBodyBoneFinder* finder) {
    // The messages print whether it is an arm, and the side.
    m_bones[kSpineBone] = finder->FindBone(skeleton, kSpineBone, 0, m_side);
    if (m_bones[kSpineBone] == nullptr) {
        rage_DebugLog("crIKLimb::Init - failed to find spine bone (isArm %d, isLeftRight %c)", IsArm(), m_side);
        return false;
    }
    m_bones[kJoint] = finder->FindBone(skeleton, kJoint, 0, m_side);
    if (m_bones[kJoint] == nullptr) {
        rage_DebugLog("crIKLimb::Init - failed to find joint bone (isArm %d, isLeftRight %c)", IsArm(), m_side);
        return false;
    }
    m_bones[kUpper] = finder->FindBone(skeleton, kUpper, 0, m_side);
    if (m_bones[kUpper] == nullptr) {
        rage_DebugLog("crIKLimb::Init - failed to find upper limb bone (isArm %d, isLeftRight %c)", IsArm(), m_side);
        return false;
    }
    m_bones[kUpperRoll] = finder->FindBone(skeleton, kUpperRoll, 0, m_side);
    m_bones[kLower] = finder->FindBone(skeleton, kLower, 0, m_side);
    if (m_bones[kLower] == nullptr) {
        rage_DebugLog("crIKLimb::Init - failed to find lower limb bone (isArm %d, isLeftRight %c)", IsArm(), m_side);
        return false;
    }
    m_bones[kLowerRoll] = finder->FindBone(skeleton, kLowerRoll, 0, m_side);
    m_bones[kAppendage] = finder->FindBone(skeleton, kAppendage, 0, m_side);
    if (m_bones[kAppendage] == nullptr) {
        rage_DebugLog("crIKLimb::Init - failed to find appendage bone (isArm %d, isLeftRight %c)", IsArm(), m_side);
        return false;
    }
    m_bones[kTip] = finder->FindBone(skeleton, kTip, 0, m_side);

    FindRollAxis();
    FindBendAxis();
    return true;
}

/** Part of Init, inline in the original. */
void crIKLimb::FindRollAxis() {
    const float kTolerance = 1e-6f;

    alignas(16) phVec4 offset;
    AnimBone_GetRestOffset(m_bones[kAppendage], &offset.x);
    const phVec4 direction = phNormalize3(offset);
    const uint32_t axes = m_bones[kLower]->m_flags;
    float* const roll = &m_rollAxis.x;

    const float along[3] = {direction.x, direction.y, direction.z};
    for (int axis = 0; axis < 3; axis++) {
        if ((axes & (AnimBone::kTurnsAboutX << axis)) == 0) {
            continue;
        }
        for (float sign = 1.0f; sign >= -1.0f; sign -= 2.0f) {
            if (fabsf(along[axis] - sign) < kTolerance) {
                roll[0] = roll[1] = roll[2] = 0.0f;
                roll[axis] = sign;
                return;
            }
        }
    }
    rage_DebugLog("Unable to determine roll axis, using defaults\n");
}

/** Part of Init, inline in the original. */
void crIKLimb::FindBendAxis() {
    const AnimBone* lower = m_bones[kLower];
    const float* const roll = &m_rollAxis.x;
    float* const bend = &m_bendAxis.x;

    for (int axis = 0; axis < 3; axis++) {
        if (roll[axis] == 0.0f && (lower->m_flags & (AnimBone::kTurnsAboutX << axis)) != 0 &&
            (lower->m_lowEulers[axis] < 0.0f || lower->m_highEulers[axis] > 0.0f)) {
            bend[0] = bend[1] = bend[2] = 0.0f;
            bend[axis] = lower->m_highEulers[axis] > 0.0f ? -1.0f : 1.0f;
            return;
        }
    }
    rage_DebugLog("Unable to determine bend axis (missing joint limits), using defaults\n");
}

/** crIKLimb::GetBone @ 0x82137178 | size: 0x88 */
AnimBone* crIKLimb::GetBone(int index) const {
    return static_cast<uint32_t>(index) < kBoneCount ? m_bones[index] : nullptr;
}

// ── Bodies ──────────────────────────────────────────────────────────────────

/**
 * crIKBodyBase::Init @ 0x82135B68 | size: 0x104
 *
 * A wrong number of finders is only reported: the result is true all the same.
 */
bool crIKBodyBase::Init(const AnimSkeletonData* skeleton, const crIKFinderList& finders) {
    m_skeleton = skeleton;
    const int partCount = GetPartCount();
    if (finders.m_count != partCount) {
        rage_DebugLog("crIKBodyBase::Init - mismatch between number of bone finders %d and body parts %d", finders.m_count,
                      partCount);
        return true;
    }

    bool complete = true;
    for (int i = 0; i < partCount; i++) {
        crIKBodyBoneFinder* finder = finders.m_finders[i];
        complete = complete && finder != nullptr && GetPart(i)->Init(skeleton, finder);
        if (finder == nullptr) {
            rage_DebugLog("crIKBodyBase::Init - missing bone finder for body part %d", i);
        }
    }
    return complete;
}

/** crIKBodyHumanoid::~crIKBodyHumanoid @ 0x82135D50, body @ 0x82135C70 | size: 0xE0 */
crIKBodyHumanoid::~crIKBodyHumanoid() {
    delete m_arms;
    delete m_legs;
}

/** crIKBodyHumanoid::GetPart @ 0x82136248 | size: 0x88 */
crIKPart* crIKBodyHumanoid::GetPart(int index) {
    switch (index) {
        case 0:
            return &m_spine;
        case 1:
            return &m_head;
        case 2:
        case 3:
            return &m_arms->m_sides[index - 2];
        case 4:
        case 5:
            return &m_legs->m_sides[index - 4];
        default:
            return nullptr;
    }
}

/**
 * crIKBodyHumanoid::InitByName @ 0x82135EC0 | size: 0x384
 *
 * Finds the bones by the names that this game gives them. The finders are only
 * needed meanwhile and come from the base heap.
 */
bool crIKBodyHumanoid::InitByName(const AnimSkeletonData* skeleton) {
    static const char* const kSpineNames[] = {"#0", "spine", "pelvis"};     // @ 0x825C9344
    static const char* const kHeadNames[] = {"spine+", "neck", "head"};     // @ 0x825C9350
    static const char* const kArmNames[] = {"spine+", "clavicle", "arm", "armroll",
                                            "elbow", "wristroll", "wrist", nullptr};  // @ 0x825C935C
    static const char* const kLegNames[] = {"spine", "pelvis", "hip", "hiproll",
                                            "knee", nullptr, "ankle", "ball"};        // @ 0x825C937C

    typedef crIKBodyBoneFinderByName Finder;
    crIKBodyBoneFinder* spineFinder;
    crIKBodyBoneFinder* headFinder;
    crIKBodyBoneFinder* armFinder;
    crIKBodyBoneFinder* legFinder;
    crIKFinderList finders;
    {
        phBaseHeapScope baseHeap;
        spineFinder = new Finder(kSpineNames, 3, Finder::kPatterns, Finder::kPatternCount);
        headFinder = new Finder(kHeadNames, 3, Finder::kPatterns, Finder::kPatternCount);
        armFinder = new Finder(kArmNames, 8, Finder::kPatterns, Finder::kPatternCount);
        legFinder = new Finder(kLegNames, 8, Finder::kPatterns, Finder::kPatternCount);

        finders.m_finders = new crIKBodyBoneFinder*[6];
        finders.m_capacity = 6;
        crIKBodyBoneFinder* const forPart[] = {spineFinder, headFinder, armFinder, armFinder, legFinder, legFinder};
        for (crIKBodyBoneFinder* finder : forPart) {
            finders.m_finders[finders.m_count++] = finder;
        }
    }

    const bool complete = Init(skeleton, finders);

    phBaseHeapScope baseHeap;
    delete[] finders.m_finders;
    delete spineFinder;
    delete headFinder;
    delete armFinder;
    delete legFinder;
    return complete;
}

}  // namespace rage
