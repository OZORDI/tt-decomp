/**
 * motion_points.hpp - poses as points, and where a root stands
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The motion framework compares two poses by the distance between the joints,
 * after it has moved one of them over the ground so that they fit best.
 *
 * Offsets are those of the original 32-bit layout; pointers are native.
 */
#pragma once

#include "rage/animation/anim_frame.hpp"

#include <cstdint>
#include <cstring>
#include <cfloat>
#include <vector>

namespace rage {

/** Where a root stands and which way it faces. Only the ground plane counts. */
struct mfRootSample {
    float             m_heading;      // +0x00  radians
    alignas(16) float m_position[4];  // +0x10

    mfRootSample() = default;
    /** Copies the two members and not what lies between them, as the original does. */
    mfRootSample(const mfRootSample& other) : m_heading(other.m_heading) {
        std::memcpy(m_position, other.m_position, sizeof(m_position));
    }
    mfRootSample& operator=(const mfRootSample& other) = default;

    /** Reads both from a root matrix; the heading is from 0 to 2 pi. @ 0x822347E8 */
    void Set(const float* matrix);
};

struct alignas(16) mfMatrix {
    operator float*() { return m_values; }
    operator const float*() const { return m_values; }

    /** Leaves the last number of the three axes as it is. Inlined in the original. */
    void SetIdentity() {
        for (int row = 0; row < 3; ++row) {
            for (int column = 0; column < 3; ++column) {
                m_values[4 * row + column] = row == column ? 1.0f : 0.0f;
            }
        }
        for (int column = 0; column < 4; ++column) {
            m_values[12 + column] = 0.0f;
        }
    }

    float m_values[16];
};

/** Keeps the heading and the place on the ground of a matrix. @ 0x822344B8 */
mfMatrix Matrix_FlattenY(const float* matrix);

struct mfPoint {
    float m_values[4];
};

struct mfBox {
    /** The starting maximum is the smallest positive float, so it has to be reached first. */
    mfBox() {
        for (int i = 0; i < 3; ++i) {
            m_min[i] = FLT_MAX;
            m_max[i] = FLT_MIN;
        }
    }
    void Expand(const float* point);  // @ 0x82237C18

    float m_min[4];  // +0x00
    float m_max[4];  // +0x10
};

/** The joints of a pose. */
struct mfPointCloud {
    std::vector<mfPoint> m_points;              // +0x00
    uint32_t             m_paddingAfterPoints;  // +0x0C
    mfBox                m_box;                 // +0x10

    void Add(const mfPoint& point);  // @ 0x82237F60
    /** The joints from one bone up to and with another, or everything below the first. @ 0x82237FE8 */
    void AddBones(const AnimSkeleton* skeleton, crBoneData* first, crBoneData* last);
    /** The 13 joints of hips and legs. @ 0x822380C8 */
    void AddLowerBody(const AnimSkeleton* skeleton);
    /** The 31 joints of the whole body, without hands and face. @ 0x822381B8 */
    void AddBody(const AnimSkeleton* skeleton);
    /** The body in the pose of a frame, on the skeleton of the clip factory. @ 0x822383B0 */
    void AddFrame(const crAnimFrame* frame);
};

/** Mean x and z. @ 0x82237CF8 */
void GetGroundCenter(const std::vector<mfPoint>& points, float* x, float* z);

/** The turn and the shift on the ground that bring b as near to a as possible. @ 0x82234870 */
void FitPoints(mfRootSample* fit, const std::vector<mfPoint>& a, const std::vector<mfPoint>& b);

/** Mean square distance of a to b, once that is applied to b. @ 0x82237D88 */
float GetPointDistance(const std::vector<mfPoint>& a, const std::vector<mfPoint>& b,
                       const mfRootSample& fit);

/** How much the bodies of two frames differ, wherever they stand. @ 0x82234518 */
float GetPoseDistance(const crAnimFrame* a, const crAnimFrame* b);

/** The angle from a to b, positive in the direction from +z to +x. @ 0x82234628 */
float GetSignedAngle(const float* a, const float* b);

/** Where a joint is in the current pose, moved by the offset of its bone. @ 0x82234778 */
void GetJointPosition(float* position, const AnimLocalBone* bone);

}  // namespace rage
