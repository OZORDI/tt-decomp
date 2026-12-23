/**
 * ph_joint.hpp — rage::phJoint and its one- and three-axis subclasses.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Include "ph_physics.hpp" for every physics class.
 *
 * A joint connects a parent and a child link of a phArticulatedBody. Besides
 * limits and a drive it holds what the solver needs to pass forces and motions
 * from one link to the other: for one axis `a` of freedom and inertia I on one side,
 * a force f passes as f - I a (a . f) / (a . I a), a motion v as v - a (I a . v) / (a . I a).
 *
 * Objects are in guest memory; virtual methods are called with phGuestVCall and
 * listed here with their slot.
 */
#pragma once

#include <stdint.h>

#include "ph_spatial_math.hpp"

namespace rage {

struct phArticulatedBody;
struct phArticulatedLink;

/** What the joint is driven to. */
enum phJointDrive : int32_t {
    PH_JOINT_DRIVE_NONE  = 0,
    PH_JOINT_DRIVE_SPEED = 1,
    PH_JOINT_DRIVE_ANGLE = 2,
    PH_JOINT_DRIVE_BOTH  = 3,
};

// ── rage::phJoint  [vtable @ 0x8204FE9C, abstract] ──────────────────────────
struct phJoint {
    uint32_t m_pVtable;     // +0x000
    uint8_t  _pad04[0x0C];
    float    m_stiffness;   // +0x010  1: moves as one with the parent, 0: free
    int32_t  m_drive;       // +0x014  phJointDrive
    uint32_t m_pParent;     // +0x018  phArticulatedLink
    uint32_t m_pChild;      // +0x01C  phArticulatedLink
    uint8_t  m_type;        // +0x020  0: one axis, 1: three axes. Not set by the base constructor
    uint8_t  _pad21[0x0F];
    phSpatialMatrix m_parentInertia;   // +0x030  of the parent and all that hangs on it, without the child
    phSpatialMatrix m_childInertia;    // +0x0F0  of the child and all that hangs on it, without the parent
    phSpatialVector m_motionToParent;  // +0x1B0  slot 27 of the child's motion
    phSpatialVector m_motionToChild;   // +0x1D0  slot 28 of the parent's motion, or that motion itself during test impulses
    phLinkForce     m_forceToParent;   // +0x1F0  slot 24 of the child's force
    phSpatialVector m_velocityProduct;  // +0x210  parent's motion x child's motion

    phArticulatedLink* Parent() const { return phGuestPtr<phArticulatedLink>(m_pParent); }
    phArticulatedLink* Child() const { return phGuestPtr<phArticulatedLink>(m_pChild); }
    bool DrivesAngle() const { return m_drive == PH_JOINT_DRIVE_ANGLE || m_drive == PH_JOINT_DRIVE_BOTH; }
    bool DrivesSpeed() const { return m_drive == PH_JOINT_DRIVE_SPEED || m_drive == PH_JOINT_DRIVE_BOTH; }

    float GetAxisResponse(const phVec4* axis);                           // @ 0x8225AE38
    void  GetAxisResponseVector(const phVec4* axis, phVec4* outChange);  // @ 0x8225AC88
    void  ClearForces();                                                 // [16] @ 0x82255318
    void  ClearMotions();                                                // [17] @ 0x8225B430
    bool  IsRigid() const;                                               // [32] @ 0x82126CD0
    bool  IsFree() const;                                                // [33] @ 0x82126C80
};
PH_CHECK_OFFSET(phJoint, m_parentInertia, 0x30);
PH_CHECK_OFFSET(phJoint, m_motionToParent, 0x1B0);
static_assert(sizeof(phJoint) == 0x230, "phJoint");

/** Where a joint sits on its two links. */
struct phJointFrames {
    phVec4  m_parentAnchor;  // +0x00  joint position in the parent link
    phMat44 m_parentFrame;   // +0x10  joint axes in the parent link, as columns
    phVec4  m_childAnchor;   // +0x50  the same for the child link
    phMat44 m_childFrame;    // +0x60

    /** From a world point, world axes (columns of `frame`) and the links' matrices. Inlined in the original. */
    void Set(const phVec4& point, const phMat44& frame, const phMat44& parent, const phMat44& child) {
        SetSide(point, frame, parent, &m_parentAnchor, &m_parentFrame);
        SetSide(point, frame, child, &m_childAnchor, &m_childFrame);
    }

private:
    static void SetSide(const phVec4& point, const phMat44& frame, const phMat44& link, phVec4* outAnchor,
                        phMat44* outFrame) {
        *outAnchor = phToWorld(link, point - link.row[3]);
        phTransposeRotation(outFrame, link);
        outFrame->row[3] = link.row[3];
        Matrix_MultiplyColumns(outFrame, &frame);
    }
};
static_assert(sizeof(phJointFrames) == 0xA0, "phJointFrames");

// ── rage::phJoint1Dof  [vtable @ 0x8203315C] ────────────────────────────────
/** A hinge. Its axis is the third axis (column z) of both joint frames. */
struct phJoint1Dof : phJoint {
    phJointFrames m_frames;      // +0x230
    float   m_minLimit;          // +0x2D0
    float   m_maxLimit;          // +0x2D4
    float   m_minSoftLimit;      // +0x2D8  decides whether a limit acts
    float   m_maxSoftLimit;      // +0x2DC
    float   m_angle;             // +0x2E0
    float   m_speed;             // +0x2E4
    int32_t m_limitSide;         // +0x2E8  1: at the upper limit, -1: at the lower one, 0: at none
    uint8_t _pad2EC[4];
    phSpatialVector m_axis;      // +0x2F0  motion of the child for unit speed, in world space
    float   m_angleGain;         // +0x310
    float   m_speedGain;         // +0x314
    float   m_targetAngle;       // +0x318
    float   m_targetSpeed;       // +0x31C
    float   m_maxDrive;          // +0x320  largest and smallest drive torque
    float   m_minDrive;          // +0x324
    uint8_t _pad328[8];
    phLinkForce m_childAxisForce;   // +0x330  m_childInertia * m_axis
    phLinkForce m_parentAxisForce;  // +0x350  m_parentInertia * m_axis
    float   m_childAxisInertia;  // +0x370  m_axis . m_childAxisForce
    float   m_childFactor;       // +0x374  (1 - stiffness) / m_childAxisInertia
    float   m_parentFactor;      // +0x378
    float   m_axisResponse;      // +0x37C  GetAxisResponse of m_axis. FLT_MAX: not known

    void  PlaceChild();                                                              // [0] @ 0x82259FF8
    float GetResponse();                                                             // [1] @ 0x82259AB0
    void  GetWorldAnchor(phVec4* out) const;                                         // [2] @ 0x82126EA0, also of phJoint3Dof
    int   CountActiveLimits();                                                       // [3] @ 0x82259910
    void  GetLimitState(int dof, int32_t* outIndex, float* outAngle, float* outSpeed, float* outLimit,
                        float* outSoftLimit) const;                                  // [4] @ 0x82259958
    void  UpdateLimitResponse(phArticulatedBody* body, int joint) const;             // [5] @ 0x822599C8
    float GetLimitResponse(const phArticulatedBody* body, int joint) const;          // [6] @ 0x82259A40
    void  ApplyLimitImpulse(int dof, float impulse) const;                           // [7] @ 0x82259B78
    void  GetLimitSpeed(int dof, float* outSpeed);                                   // [8] @ 0x82259BE8
    void  GetLimitAxis(int dof, phVec4* outAxis, phVec4* outPosition) const;         // [9] @ 0x82259AB8
    void  GetLimitForce(int dof, phLinkForce* out) const;                            // [10] @ 0x82259B30
    bool  ApplyLimits(float timeStep);                                               // [11] @ 0x82259C50
    void  GetLimitResponses(const phArticulatedBody* body, int joint, int dof, phVec4* out) const;  // [12] @ 0x82259DF8
    void  SetFrames(const phVec4* point, const phVec4* axis, phArticulatedLink* parent, phArticulatedLink* child);  // [13] @ 0x82259428
    void  SetLimits(float minAngle, float maxAngle);                                 // [14] @ 0x822597E0
    phJointFrames* GetFrames();                                                      // [15] @ 0x82126CF8, also of phJoint3Dof
    void  ClearMotions();                                                            // [17] @ 0x8225AB78
    void  ApplyDrive();                                                              // [18] @ 0x82259E58
    void  UpdateParentFactor();                                                      // [19] @ 0x8225A4B0
    void  UpdateChildFactor();                                                       // [20] @ 0x8225A348
    void  GetInertiaForParent(phSpatialMatrix* out) const;                           // [21] @ 0x8225A540
    void  GetInertiaForChild(phSpatialMatrix* out) const;                            // [22] @ 0x8225A590
    void  PassForceToChild(const phLinkForce* in, phLinkForce* out) const;           // [23] @ 0x8225A758
    void  PassForceToParent(const phLinkForce* in, phLinkForce* out) const;          // [24] @ 0x8225A5E0
    void  AddForceToParent(const phLinkForce* in, phLinkForce* inOut) const;         // [25] @ 0x8225A6A0
    void  AddForceToChild(const phLinkForce* in, phLinkForce* inOut) const;          // [26] @ 0x8225A800
    void  PassMotionToParent(const phSpatialVector* in, phSpatialVector* out) const;   // [27] @ 0x8225AA18
    void  PassMotionToChild(const phSpatialVector* in, phSpatialVector* out) const;    // [28] @ 0x8225A8B8
    void  AddMotionToChild(const phSpatialVector* in, phSpatialVector* inOut) const;   // [29] @ 0x8225A960
    void  AddMotionToParent(const phSpatialVector* in, phSpatialVector* inOut) const;  // [30] @ 0x8225AAC0
    void  UpdateResponses();                                                         // [31] @ 0x8225A310

    void  UpdateAngle();                                                             // @ 0x822596C0
    bool  UpdateLimitSide(int32_t* outSide, float* outPastLimit, float* outPastSoftLimit, float* outSpeed);  // @ 0x82259810
};
static_assert(sizeof(phJoint1Dof) == 0x380, "phJoint1Dof");

// ── rage::phJoint3Dof  [vtable @ 0x820331EC] ────────────────────────────────
/** The axes about which limits and impulses of a phJoint3Dof act. */
enum phJoint3DofAxis : int32_t {
    PH_JOINT_SWING     = 0,  // m_swingAxis
    PH_JOINT_SIDE      = 1,  // m_sideAxis
    PH_JOINT_MAX_TWIST = 2,  // m_twistAxis
    PH_JOINT_MIN_TWIST = 3,  // -m_twistAxis
};

/**
 * A ball joint. The third axes (column z) of the two joint frames enclose the swing
 * angle; the twist is the remaining turn about them.
 *
 * "Soft" limits decide whether a limit acts, see phJoint1Dof. Angles, speeds and gains of
 * the drive are about y, about -x (columns of m_worldFrame) and for the twist.
 */
struct phJoint3Dof : phJoint {
    phJointFrames m_frames;        // +0x230
    float   m_swingLimitY;         // +0x2D0  about column y of the parent's frame, or in all directions
    float   m_softSwingLimitY;     // +0x2D4
    float   m_swingLimitX;         // +0x2D8  about column x, only if m_hasOvalSwingLimit
    float   m_softSwingLimitX;     // +0x2DC
    float   m_twistLimit;          // +0x2E0  in both directions
    float   m_softTwistLimit;      // +0x2E4
    uint8_t m_hasOvalSwingLimit;   // +0x2E8
    uint8_t m_hasTwistLimit;       // +0x2E9
    uint8_t m_swingLimitActive;    // +0x2EA
    uint8_t m_twistLimitActive;    // +0x2EB
    float   m_activeSwingLimit;      // +0x2EC  limits in the present direction of the swing
    float   m_activeSoftSwingLimit;  // +0x2F0
    float   m_activeTwistLimit;      // +0x2F4  negative for the lower limit
    float   m_activeSoftTwistLimit;  // +0x2F8
    float   m_swingSpeed;          // +0x2FC
    float   m_twistSpeed;          // +0x300
    float   m_swingAngle;          // +0x304
    float   m_twistAngle;          // +0x308
    uint8_t _pad30C[4];
    phVec4  m_angleGain;           // +0x310
    phVec4  m_speedGain;           // +0x320
    phVec4  m_targetAngles;        // +0x330
    phVec4  m_targetSpeeds;        // +0x340
    phVec4  m_maxDrive;            // +0x350  largest and smallest drive torques
    phVec4  m_minDrive;            // +0x360
    phVec4  m_swingAxis;           // +0x370  normal to both third axes
    phVec4  m_twistAxis;           // +0x380  half way between them
    phVec4  m_sideAxis;            // +0x390  normal to the other two
    float   m_twistAxisScale;      // +0x3A0  2 / |sum of the third axes|: twist speed per speed about m_twistAxis
    uint8_t _pad3A4[0x0C];
    phMat44 m_worldFrame;          // +0x3B0  the parent's joint frame in world space
    phVec4  m_anchor;              // +0x3F0  position relative to the collider
    phSpatialMatrix m_parentInertiaAtAnchor;  // +0x400
    phSpatialMatrix m_childInertiaAtAnchor;   // +0x4C0
    phMat44 m_parentTurnPerLinear;   // +0x580  what the joint does not pass on, 0 if it is rigid
    phMat44 m_childTurnPerLinear;    // +0x5C0
    phMat44 m_parentTurnPerAngular;  // +0x600
    phMat44 m_childTurnPerAngular;   // +0x640
    float   m_stiffnessInertia;    // +0x680  added to the angular inertias
    float   m_swingResponse;       // +0x684  FLT_MAX: not known
    float   m_twistResponse;       // +0x688
    uint8_t _pad68C[4];

    void  PlaceChild();                                                              // [0] @ 0x822551C8
    float GetResponse(int axis);                                                     // [1] @ 0x822526C8
    int   CountActiveLimits();                                                       // [3] @ 0x822520C0
    void  GetLimitState(int limit, int32_t* outAxis, float* outAngle, float* outSpeed, float* outLimit,
                        float* outSoftLimit);                                        // [4] @ 0x822522E0
    void  UpdateLimitResponse(phArticulatedBody* body, int joint, int axis) const;   // [5] @ 0x82252440
    float GetLimitResponse(const phArticulatedBody* body, int joint, int axis) const;  // [6] @ 0x82252508
    void  ApplyLimitImpulse(int axis, float impulse) const;                          // [7] @ 0x82252790
    void  GetLimitSpeed(int axis, float* outSpeed) const;                            // [8] @ 0x82252928
    void  GetLimitAxis(int axis, phVec4* outAxis, phVec4* outPosition) const;        // [9] @ 0x82252AA8
    void  GetLimitForce(int axis, phLinkForce* out) const;                           // [10] @ 0x82252B68
    bool  ApplyLimits(float timeStep);                                               // [11] @ 0x82252C10
    void  GetLimitResponses(const phArticulatedBody* body, int joint, int axis, phVec4* out) const;  // [12] @ 0x82253358
    void  SetAxis(const phVec4* point, const phVec4* axis, phArticulatedLink* parent, phArticulatedLink* child);  // [13] @ 0x82251200
    void  SetLimits(float swingLimit, float twistLimit);                             // [14] @ 0x82251268
    void  ClearMotions();                                                            // [17] @ 0x82255340
    void  ApplyDrive();                                                              // [18] @ 0x82253460
    void  UpdateParentFactor();                                                      // [19] @ 0x82253BB8
    void  UpdateChildFactor();                                                       // [20] @ 0x822539A8
    void  GetInertiaForParent(phSpatialMatrix* out);                                 // [21] @ 0x82253D38
    void  GetInertiaForChild(phSpatialMatrix* out);                                  // [22] @ 0x82254150
    void  PassForceToChild(const phLinkForce* in, phLinkForce* out) const;           // [23] @ 0x82254B40
    void  PassForceToParent(const phLinkForce* in, phLinkForce* out) const;          // [24] @ 0x82254958
    void  AddForceToParent(const phLinkForce* in, phLinkForce* inOut);               // [25] @ 0x82254D28
    void  AddForceToChild(const phLinkForce* in, phLinkForce* inOut);                // [26] @ 0x82254D90
    void  PassMotionToParent(const phSpatialVector* in, phSpatialVector* out) const;  // [27] @ 0x82254F78
    void  PassMotionToChild(const phSpatialVector* in, phSpatialVector* out) const;   // [28] @ 0x82254DF8
    void  AddMotionToChild(const phSpatialVector* in, phSpatialVector* inOut);       // [29] @ 0x822550F8
    void  AddMotionToParent(const phSpatialVector* in, phSpatialVector* inOut);      // [30] @ 0x82255160
    void  UpdateResponses();                                                         // [31] @ 0x82253920

    void  SetFramesAndLimits(const phVec4* point, const phVec4* third, phArticulatedLink* parent,
                             phArticulatedLink* child, const phVec4* first, float swingLimitY, float swingLimitX,
                             float twistLimit);                                      // @ 0x822512A8
    void  SetFrames(const phVec4* point, const phVec4* third, const phVec4* first, const phVec4* second,
                    phArticulatedLink* parent, phArticulatedLink* child);            // @ 0x82251388
    float UpdateAxes();                                                              // @ 0x82251618
    void  UpdateAxesAndTwist();                                                      // @ 0x822518C0
    bool  UpdateSwingLimit();                                                        // @ 0x82251DD8
    bool  GetLimits(uint8_t* outSwingActive, float* outPastSwing, float* outPastSoftSwing, phVec4* outSwingAxis,
                    float* outSwingSpeed, uint8_t* outTwistActive, int32_t* outTwistSide, float* outPastTwist,
                    float* outPastSoftTwist, phVec4* outTwistAxis, float* outTwistSpeed);  // @ 0x82251FA8
    void  GetDriveTorque(const phVec4* wanted, float swingY, float swingX, phVec4* out);   // @ 0x82253780
    void  MoveInertiaFromAnchor(phSpatialMatrix* inOut) const;                       // @ 0x82254800

private:
    bool NeedsTwist() const { return m_hasTwistLimit != 0 || m_drive != PH_JOINT_DRIVE_NONE; }
};
PH_CHECK_OFFSET(phJoint3Dof, m_swingLimitY, 0x2D0);
PH_CHECK_OFFSET(phJoint3Dof, m_swingAngle, 0x304);
PH_CHECK_OFFSET(phJoint3Dof, m_swingAxis, 0x370);
PH_CHECK_OFFSET(phJoint3Dof, m_worldFrame, 0x3B0);
PH_CHECK_OFFSET(phJoint3Dof, m_childInertiaAtAnchor, 0x4C0);
PH_CHECK_OFFSET(phJoint3Dof, m_swingResponse, 0x684);

} // namespace rage

void phJoint_Constructor(void* self);      // @ 0x8225ABE8
void phJoint1Dof_Constructor(void* self);  // @ 0x82126D00
void phJoint3Dof_Constructor(void* self);  // @ 0x82126D98
