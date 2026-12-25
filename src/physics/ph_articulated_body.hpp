/**
 * ph_articulated_body.hpp — rage::phArticulatedBody, the links and joints that
 * a phArticulatedCollider simulates.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 *
 * Link positions are relative to the collider's position, and all moments and
 * linear parts of motions refer to the point there.
 */
#pragma once

#include <stdint.h>

#include "ph_joint.hpp"
#include "ph_spatial_math.hpp"

namespace rage {

/** One rigid part. Only the fields that are used here are named. */
struct phArticulatedLink {
    int32_t         m_responseAxis;      // +0x000  row of m_axisResponse in use
    uint8_t         m_paddingAfterResponseAxis[0x0C];  // +0x004
    phSpatialVector m_axisResponse[3];   // +0x010
    float           m_mass;              // +0x070
    uint8_t         m_paddingAfterMass[0x0C];  // +0x074
    phVec4          m_angInertia;        // +0x080  about the link's own axes
    phMat44         m_matrix;            // +0x090  axes in columns, row 3 is the position
    phMat44         m_startMatrix;       // +0x0D0  restored by ResetPose
    phVec4          m_velocity;          // +0x110  of the link's position
    phVec4          m_angVelocity;       // +0x120
    phSpatialVector m_motion;            // +0x130  the same velocities about the collider's position
    phLinkForce     m_force;             // +0x150
    phLinkForce     m_impulse;           // +0x170
    phSpatialMatrix m_inertia;           // +0x190
    phSpatialMatrix m_chainInertia;      // +0x250  m_inertia plus what the joints pass on
    phSpatialMatrix m_invChainInertia;   // +0x310
    phLinkForce     m_velocityForce;     // +0x3D0  m_motion x (m_inertia * m_motion), plus what the joints pass on
    phSpatialVector m_motionChange;      // +0x3F0  added to m_motion by ApplyMotionChange
    phSpatialVector m_savedMotion;       // +0x410
    phSpatialVector m_expectedChange;    // +0x430  set by UpdateExpectedChange, not applied

    /** Response of the link that belongs to m_responseAxis. */
    phSpatialVector*       Response() { return &m_axisResponse[m_responseAxis]; }
    const phSpatialVector* Response() const { return &m_axisResponse[m_responseAxis]; }

    phArticulatedLink* Init();             // @ 0x82126B10
    void ClearMotion();                    // @ 0x82126BD0
    void UpdateMotion();                   // @ 0x8211D048
    void ResetPose();                      // @ 0x82258DD8
    void UpdateInertia();                  // @ 0x82258E48
    void Rotate(const phVec4* rotation);   // @ 0x82258FC0
    void OrthonormalizeMatrix();           // @ 0x82259278
};
PH_CHECK_OFFSET(phArticulatedLink, m_mass, 0x70);
PH_CHECK_OFFSET(phArticulatedLink, m_matrix, 0x90);
PH_CHECK_OFFSET(phArticulatedLink, m_velocity, 0x110);
PH_CHECK_OFFSET(phArticulatedLink, m_impulse, 0x170);
PH_CHECK_OFFSET(phArticulatedLink, m_chainInertia, 0x250);
PH_CHECK_OFFSET(phArticulatedLink, m_expectedChange, 0x430);

/** What is known about a link's response. The Update methods use only bit 0, as "done". */
enum phResponseFlags : uint32_t {
    PH_RESPONSE_PENDING = 1,  // m_axisResponse[1] has not been passed to the parent
    PH_RESPONSE_VALID   = 2,  // m_axisResponse[0] differs from what the children know
};

/** The joint `i` connects link `i + 1` to link `m_parentLink[i]`. Link 0 is the root. */
struct phArticulatedBody {
    float    m_gravityFactor;     // +0x000
    int32_t  m_linkCount;         // +0x004
    uint8_t  m_jointState[32];    // +0x008  result of joint slot 11
    uint32_t m_pLinks[32];        // +0x028  phArticulatedLink
    uint32_t m_pJoints[31];       // +0x0A8  phJoint
    int32_t  m_parentLink[31];    // +0x124
    uint32_t m_reservedAfterParentLinks;  // +0x1A0  purpose unknown
    uint32_t m_responseFlags[32]; // +0x1A4  phResponseFlags, one word for each link
    int32_t  m_impulseLink;       // +0x224  link of the last test impulse, -1: none
    int32_t  m_impulseRoot;       // +0x228  uppermost link reached so far
    int32_t  m_pathLength;        // +0x22C  used entries of m_path
    int32_t  m_path[32];          // +0x230  links on the way down to the wanted link. The size is not known

    phArticulatedLink* Link(int index) const { return phGuestPtr<phArticulatedLink>(m_pLinks[index]); }
    phJoint* Joint(int index) const { return phGuestPtr<phJoint>(m_pJoints[index]); }
    int   JointCount() const { return m_linkCount - 1; }

    // ph_articulated_body.cpp
    void ResetPose();                                         // @ 0x822557F0
    void RemoveLink(int link);                                // @ 0x82255940
    void ClearVelocities();                                   // @ 0x82255A40
    void ClearForces();                                       // @ 0x82255B50
    void ApplyGravity();                                      // @ 0x82255C60
    void ApplyMotionChange();                                 // @ 0x82255FE0
    void DampVelocities(float maxSpeed, float maxAngSpeed, float timeStep);  // @ 0x822560F8
    void UpdateMotionChange();                                // @ 0x82256300
    void UpdateExpectedChange(float timeStep, bool withImpulses);  // @ 0x82256518
    void ApplyForces(float timeStep);                         // @ 0x822567D8
    void UpdatePositions(float timeStep);                     // @ 0x82256968
    void RestoreVelocities();                                 // @ 0x82256B40
    void Rotate(const phVec4* rotation);                      // @ 0x82256C28
    void ApplyJointLimits(float timeStep);                    // @ 0x82256D30
    void BuildRotation(phMat44* out, const phVec4* axis, float angle);  // @ 0x82256D98
    void UpdateVelocityForces();                              // @ 0x82256E90
    void PlaceLinks();                                        // @ 0x82258450
    void SetRootVelocity(const phVec4* velocity);             // @ 0x82258A30
    void SetRootAngVelocity(const phVec4* angVelocity);       // @ 0x82258B10
    int  GetJointLimits(int32_t* joints, int32_t* dofs, float* ranges, float* maxOffsets, float* values);  // @ 0x82258C98

    // ph_articulated_response.cpp
    void UpdateChainInertia();                                // @ 0x82255D58
    void UpdateAxisResponse(int link, const phVec4* impulse, const phVec4* offset);  // @ 0x822571C8
    void UpdateAngAxisResponse(int link, const phVec4* impulse);                     // @ 0x82257368
    void UpdateJointResponse(int joint, const phVec4* impulse);                      // @ 0x822574F0
    void UpdateResponse(int link, const phVec4* offset);      // @ 0x822577F0
    void UpdateAngResponse(int link);                         // @ 0x82257918
    void GetResponseMatrix(int link, const phVec4* offset, phMat44* out) const;      // @ 0x82257A30
    void GetJointResponses(int joint, const phVec4* axis, phVec4* out) const;        // @ 0x82257BD0
    void ClearTestImpulses();                                 // @ 0x82257D10
    void AddTestLimitImpulse(int joint, int dof, float impulse);  // @ 0x82257E10
    void AddTestImpulse(int link, const phLinkForce* impulse);    // @ 0x82257F10
    float GetTestLimitSpeed(int joint, int dof);              // @ 0x82257FE8
    void PassTestImpulses(int link);                          // @ 0x822580F0
    void PassTestImpulseUp(int link, int parent);             // @ 0x822581E0
    void PassTestImpulseDown(int link, int parent);           // @ 0x82258340
    void GetPointResponse(int link, const phVec4* offset, phMat44* out) const;       // @ 0x82258538
    void GetCrossResponse(int link, const phVec4* offset, int otherLink, const phVec4* otherOffset, phMat44* out);  // @ 0x82258788
    void GetCrossAxisResponse(int link, const phVec4* offset, const phVec4* impulse, int otherLink,
                              const phVec4* otherOffset, phVec4* outChange);         // @ 0x82258870
};
PH_CHECK_OFFSET(phArticulatedBody, m_pJoints, 0xA8);
PH_CHECK_OFFSET(phArticulatedBody, m_parentLink, 0x124);
PH_CHECK_OFFSET(phArticulatedBody, m_responseFlags, 0x1A4);
PH_CHECK_OFFSET(phArticulatedBody, m_path, 0x230);

void phInertia_RotateDiagonal(const phMat44* matrix, const phVec4* diagonal, phMat44* out);  // @ 0x82259108

} // namespace rage
