/**
 * ph_articulated_body.hpp — rage::phArticulatedBody, the links and joints that
 * a phArticulatedCollider simulates.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 *
 * Link positions are relative to the collider's position. Spatial vectors hold
 * the angular part first.
 */
#pragma once

#include <stdint.h>

#include "ph_bound_layout.hpp"

namespace rage {

/** Angular and linear part of a velocity, force or impulse. */
struct phSpatialVector {
    phVec4 m_angular;  // +0x00
    phVec4 m_linear;   // +0x10
};

/** Force or impulse on a link. Here the linear part comes first. */
struct phLinkForce {
    phVec4 m_linear;   // +0x00
    phVec4 m_angular;  // +0x10
};

/** Three 3x3 blocks that relate spatial vectors. */
struct phSpatialMatrix {
    phMat44 m_block[3];  // +0x00
};

/** One rigid part. Only the fields that are used here are named. */
struct phArticulatedLink {
    int32_t         m_responseAxis;      // +0x000  row of m_axisResponse in use
    uint8_t         _pad004[0x0C];       // +0x004
    phSpatialVector m_axisResponse[3];   // +0x010
    float           m_mass;              // +0x070
    uint8_t         _pad074[0x0C];       // +0x074
    phVec4          m_angInertia;        // +0x080  about the link's own axes
    phMat44         m_matrix;            // +0x090  axes in columns, row 3 is the position
    phMat44         m_startMatrix;       // +0x0D0  restored by ResetPose
    phVec4          m_originVelocity;    // +0x110  of the point at the collider's position
    phVec4          m_angVelocity;       // +0x120
    phSpatialVector m_velocity;          // +0x130  at the link's position
    phLinkForce     m_force;             // +0x150
    phLinkForce     m_impulse;           // +0x170
    phSpatialMatrix m_inertia;           // +0x190
    phSpatialMatrix m_chainInertia;      // +0x250  m_inertia plus what the joints pass on
    phSpatialMatrix m_invChainInertia;   // +0x310
    phSpatialVector m_unk3D0;            // +0x3D0
    phSpatialVector m_velocityChange;    // +0x3F0  added to m_velocity by ApplyVelocityChange
    phSpatialVector m_savedVelocity;     // +0x410
    phSpatialVector m_unk430;            // +0x430
};
PH_CHECK_OFFSET(phArticulatedLink, m_mass, 0x70);
PH_CHECK_OFFSET(phArticulatedLink, m_matrix, 0x90);
PH_CHECK_OFFSET(phArticulatedLink, m_originVelocity, 0x110);
PH_CHECK_OFFSET(phArticulatedLink, m_impulse, 0x170);
PH_CHECK_OFFSET(phArticulatedLink, m_chainInertia, 0x250);
PH_CHECK_OFFSET(phArticulatedLink, m_unk430, 0x430);

/** The joint `i` connects link `i + 1` to link `m_parentLink[i]`. Link 0 is the root. */
struct phArticulatedBody {
    float    m_gravityFactor;     // +0x000
    int32_t  m_linkCount;         // +0x004
    uint8_t  m_jointState[32];    // +0x008  result of joint slot 11
    uint32_t m_pLinks[32];        // +0x028  phArticulatedLink
    uint32_t m_pJoints[31];       // +0x0A8  phJoint
    int32_t  m_parentLink[31];    // +0x124
    uint32_t m_unk1A0;            // +0x1A0
    uint32_t m_unk1A4[32];        // +0x1A4  one word for each link

    phArticulatedLink* Link(int index) const { return phGuestPtr<phArticulatedLink>(m_pLinks[index]); }
    void* Joint(int index) const { return phGuestPtr(m_pJoints[index]); }
    int   JointCount() const { return m_linkCount - 1; }

    void ResetPose();                             // @ 0x822557F0
    void ClearVelocities();                       // @ 0x82255A40
    void ClearForces();                           // @ 0x82255B50
    void ApplyGravity();                          // @ 0x82255C60
    void UpdateChainInertia();                    // @ 0x82255D58
    void ApplyVelocityChange();                   // @ 0x82255FE0
    void UpdatePositions(float timeStep);         // @ 0x82256968
    void RestoreVelocities();                     // @ 0x82256B40
    void UpdateJointStates(float value);          // @ 0x82256D30
    void UpdateResponse(int link, const phVec4* offset);  // @ 0x822577F0
    void UpdateAngResponse(int link);             // @ 0x82257918
    void GetResponseMatrix(int link, const phVec4* offset, phMat44* out) const;  // @ 0x82257A30
    void UpdateLinkVelocities();                  // @ 0x82258450
    void SetRootVelocity(const phVec4* velocity);        // @ 0x82258A30
    void SetRootAngVelocity(const phVec4* angVelocity);  // @ 0x82258B10
    static void BuildRotation(phMat44* out, const phVec4* axis, float angle);  // @ 0x82256D98
    int  GetJointLimits(int32_t* joints, int32_t* dofs, float* ranges, float* maxOffsets, float* values);  // @ 0x82258C98
};
PH_CHECK_OFFSET(phArticulatedBody, m_pJoints, 0xA8);
PH_CHECK_OFFSET(phArticulatedBody, m_parentLink, 0x124);
PH_CHECK_OFFSET(phArticulatedBody, m_unk1A4, 0x1A4);

} // namespace rage
