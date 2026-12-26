/**
 * motion_points.cpp - poses as points, and where a root stands
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "motion_points.hpp"

#include "motion_clip_factory.hpp"
#include "rage/animation/anim_math.hpp"
#include "rage/math/refined_estimate.hpp"

#include <cfloat>
#include <cmath>
#include <cstring>

extern void ph_BuildRotationMatrixY(void* matrix, float angle);  // @ 0x820C3F98
extern void Vector_RotateY(float* vector, float angle);          // @ 0x8223AB70
extern void* AnimSkeletonData_FindBone(void* skeletonData, const char* boneName, unsigned int unused1,
                                       unsigned int unused2);    // @ 0x8214B8D8

namespace rage {

namespace {

constexpr float kTwoPi = 6.2831854820251465f;    // @ 0x8202C02C
constexpr float kHalfPi = 1.5707963705062866f;   // @ 0x8202CFF0
constexpr float kDegreesPerRadian = 57.2957764f;

/** The sum is rounded once, as the vector unit does it. */
float Dot(const float* a, const float* b) {
    return static_cast<float>(static_cast<double>(a[0]) * b[0] + static_cast<double>(a[1]) * b[1] +
                              static_cast<double>(a[2]) * b[2]);
}

/** Unit vector; zero stays zero. */
void Normalize(float* out, const float* vector) {
    const float scale = RefinedInverseRoot(Dot(vector, vector));
    for (int i = 0; i < 3; ++i) {
        out[i] = vector[i] * scale;
    }
}

mfPoint GetBonePoint(const AnimSkeleton* skeleton, const crBoneData* bone) {
    const AnimLocalBone& local = skeleton->m_localBones[bone->m_index];
    mfPoint point;
    std::memcpy(point.m_values, &local.m_skeleton->m_boneMatrices[local.m_boneIndex][12], sizeof(point.m_values));
    return point;
}

crBoneData* FindBone(const AnimSkeleton* skeleton, const char* name) {
    return static_cast<crBoneData*>(AnimSkeletonData_FindBone(skeleton->m_data, name, 0, 0));
}

}  // namespace

/** mfRootSample::Set @ 0x822347E8 | size: 0x84 */
void mfRootSample::Set(const float* matrix) {
    std::memcpy(m_position, matrix + 12, sizeof(m_position));

    alignas(16) float eulers[4];
    Matrix_GetEulersXZY(matrix, eulers);
    m_heading = eulers[1];
    if (m_heading < 0.0f) {
        m_heading += kTwoPi;
    }
}

/** Matrix_FlattenY @ 0x822344B8 | size: 0x60 */
mfMatrix Matrix_FlattenY(const float* matrix) {
    mfMatrix out;
    alignas(16) mfRootSample root;
    root.Set(matrix);
    ph_BuildRotationMatrixY(out, root.m_heading);
    std::memcpy(&out[12], root.m_position, sizeof(root.m_position));
    out[13] = 0.0f;
    return out;
}

// ── Point clouds ────────────────────────────────────────────────────────────

/** mfBox::Expand @ 0x82237C18 | size: 0xE0 */
void mfBox::Expand(const float* point) {
    for (int i = 0; i < 3; ++i) {
        m_min[i] = point[i] < m_min[i] ? point[i] : m_min[i];
        m_max[i] = m_max[i] < point[i] ? point[i] : m_max[i];
    }
}

/** mfPointCloud::Add @ 0x82237F60 | size: 0x88 (growing the vector: 0x822384C0) */
void mfPointCloud::Add(const mfPoint& point) {
    m_box.Expand(point.m_values);
    m_points.push_back(point);
}

/** mfPointCloud::AddBones @ 0x82237FE8 | size: 0xE0 */
void mfPointCloud::AddBones(const AnimSkeleton* skeleton, crBoneData* first, crBoneData* last) {
    crBoneData* bone = first;
    for (; bone != last; bone = AnimBone_Next(bone, first)) {
        Add(GetBonePoint(skeleton, bone));
    }
    if (bone != nullptr) {
        Add(GetBonePoint(skeleton, bone));
    }
}

/** mfPointCloud::AddLowerBody @ 0x822380C8 | size: 0xF0 */
void mfPointCloud::AddLowerBody(const AnimSkeleton* skeleton) {
    Add(GetBonePoint(skeleton, FindBone(skeleton, "pelvis")));
    AddBones(skeleton, FindBone(skeleton, "hip_r"), nullptr);
    AddBones(skeleton, FindBone(skeleton, "hip_l"), nullptr);
}

/** mfPointCloud::AddBody @ 0x822381B8 | size: 0x1F8 */
void mfPointCloud::AddBody(const AnimSkeleton* skeleton) {
    const crBoneData* root = &skeleton->m_data->m_bones[0];
    crBoneData* spineBottom = FindBone(skeleton, "spine00");
    crBoneData* spineTop = FindBone(skeleton, "spine03");
    crBoneData* hipRight = FindBone(skeleton, "hip_r");
    crBoneData* hipLeft = FindBone(skeleton, "hip_l");
    crBoneData* clavicleRight = FindBone(skeleton, "clavicle_r");
    crBoneData* clavicleLeft = FindBone(skeleton, "clavicle_l");
    crBoneData* wristRight = FindBone(skeleton, "wrist_r");
    crBoneData* wristLeft = FindBone(skeleton, "wrist_l");
    crBoneData* neck = FindBone(skeleton, "neck");
    crBoneData* head = FindBone(skeleton, "head");

    Add(GetBonePoint(skeleton, root));
    AddBones(skeleton, hipRight, nullptr);
    AddBones(skeleton, hipLeft, nullptr);
    AddBones(skeleton, spineBottom, spineTop);
    AddBones(skeleton, clavicleRight, wristRight);
    AddBones(skeleton, clavicleLeft, wristLeft);
    AddBones(skeleton, neck, head);
}

/** mfPointCloud::AddFrame @ 0x822383B0 | size: 0x10C */
void mfPointCloud::AddFrame(const crAnimFrame* frame) {
    const auto* hierarchy = static_cast<const mfHierarchyRAGE*>(mfMotionClipFactory_Get()->m_hierarchy);
    crSkeletonData* bones = hierarchy->m_skeleton->m_data;

    AnimSkeleton skeleton;
    AnimSkeleton_Construct(&skeleton, bones->m_boneCount, 1);
    AnimSkeleton_Init(&skeleton, bones, nullptr);
    AnimSkeleton_ApplyFrame(&skeleton, frame);
    AnimSkeleton_CalcBoneMatrices(&skeleton);
    AddBody(&skeleton);
    AnimSkeleton_Destroy(&skeleton);
}

// ── Comparing poses ─────────────────────────────────────────────────────────

/** GetGroundCenter @ 0x82237CF8 | size: 0x90 */
void GetGroundCenter(const std::vector<mfPoint>& points, float* x, float* z) {
    *x = 0.0f;
    *z = 0.0f;
    if (points.empty()) {
        return;
    }
    const float scale = 1.0f / static_cast<float>(points.size());
    float centerX = 0.0f;
    float centerZ = 0.0f;
    for (const mfPoint& point : points) {
        centerX += point.m_values[0] * scale;
        centerZ += point.m_values[2] * scale;
    }
    *x = centerX;
    *z = centerZ;
}

/**
 * FitPoints @ 0x82234870 | size: 0x170
 *
 * The least squares solution of Kovar, Gleicher and Pighin, "Motion Graphs",
 * with the same weight for every point.
 */
void FitPoints(mfRootSample* fit, const std::vector<mfPoint>& a, const std::vector<mfPoint>& b) {
    float centerAx, centerAz, centerBx, centerBz;
    GetGroundCenter(a, &centerAx, &centerAz);
    GetGroundCenter(b, &centerBx, &centerBz);

    const int count = static_cast<int>(a.size());
    const float scale = 1.0f / static_cast<float>(count);
    float sine = 0.0f;
    float cosine = 0.0f;
    for (int i = 0; i < count; ++i) {
        const float* pointA = a[i].m_values;
        const float* pointB = b[i].m_values;
        cosine += (pointB[2] * pointA[2] + pointB[0] * pointA[0]) * scale;
        sine += (pointB[2] * pointA[0] - pointA[2] * pointB[0]) * scale;
    }

    fit->m_heading = atan2f(sine - (centerBz * centerAx - centerBx * centerAz),
                            cosine - (centerBx * centerAx + centerBz * centerAz));
    fit->m_position[0] = centerAx - cosf(fit->m_heading) * centerBx - sinf(fit->m_heading) * centerBz;
    fit->m_position[1] = 0.0f;
    fit->m_position[2] = centerAz + sinf(fit->m_heading) * centerBx - cosf(fit->m_heading) * centerBz;
}

/** GetPointDistance @ 0x82237D88 | size: 0x1D8 */
float GetPointDistance(const std::vector<mfPoint>& a, const std::vector<mfPoint>& b,
                       const mfRootSample& fit) {
    const float scale = 1.0f / static_cast<float>(static_cast<int>(a.size()));
    const bool isFitted = fit.m_heading * kDegreesPerRadian == 0.0f && fit.m_position[0] == 0.0f &&
                          fit.m_position[2] == 0.0f;
    float distance = 0.0f;
    for (size_t i = 0; i < a.size(); ++i) {
        float point[3] = {b[i].m_values[0], b[i].m_values[1], b[i].m_values[2]};
        if (!isFitted) {
            const float sine = sinf(fit.m_heading);
            const float cosine = cosf(fit.m_heading);
            const float x = point[0];
            const float z = point[2];
            point[0] = x * cosine + RoundedProduct(z, sine) + fit.m_position[0];
            point[1] += fit.m_position[1];
            point[2] = cosine * z - RoundedProduct(x, sine) + fit.m_position[2];
        }
        const float difference[3] = {a[i].m_values[0] - point[0], a[i].m_values[1] - point[1],
                                     a[i].m_values[2] - point[2]};
        const float length = RefinedLength(Dot(difference, difference));
        distance += length * length * scale;
    }
    return distance;
}

/** GetPoseDistance @ 0x82234518 | size: 0x110 */
float GetPoseDistance(const crAnimFrame* a, const crAnimFrame* b) {
    alignas(16) mfPointCloud pointsA;
    alignas(16) mfPointCloud pointsB;
    pointsA.AddFrame(a);
    pointsB.AddFrame(b);

    alignas(16) mfRootSample fit;
    fit.m_heading = 0.0f;
    fit.m_position[0] = 0.0f;
    fit.m_position[1] = 0.0f;
    fit.m_position[2] = 0.0f;
    FitPoints(&fit, pointsA.m_points, pointsB.m_points);
    return GetPointDistance(pointsA.m_points, pointsB.m_points, fit);
}

/** GetSignedAngle @ 0x82234628 | size: 0x150 */
float GetSignedAngle(const float* a, const float* b) {
    alignas(16) float directionA[4];
    float directionB[3];
    Normalize(directionA, a);
    Normalize(directionB, b);
    float cosine = Dot(directionB, directionA);

    Vector_RotateY(directionA, kHalfPi);
    const float side = Dot(directionB, directionA);

    cosine = cosine >= -1.0f ? cosine : -1.0f;
    cosine = cosine >= 1.0f ? 1.0f : cosine;
    const float angle = acosf(cosine);
    return side < 0.0f ? -angle : angle;
}

/** GetJointPosition @ 0x82234778 | size: 0x70 */
void GetJointPosition(float* position, const AnimLocalBone* bone) {
    const AnimSkeleton* skeleton = bone->m_skeleton;
    const float* offset = skeleton->m_skinOrigins != nullptr
                              ? skeleton->m_skinOrigins->m_offsets[bone->m_boneIndex]
                              : skeleton->m_data->m_bones[bone->m_boneIndex].m_restTranslation;
    const float* origin = &skeleton->m_boneMatrices[bone->m_boneIndex][12];
    for (int i = 0; i < 4; ++i) {
        position[i] = origin[i] + offset[i];
    }
}

}  // namespace rage
