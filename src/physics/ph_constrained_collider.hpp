/**
 * ph_constrained_collider.hpp — rage::phConstrainedCollider: a collider that can
 * move and turn in some directions only.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The slots that are not listed are those of phCollider.
 */
#pragma once

#include "ph_collider.hpp"

namespace rage {

/** rage::phConstrainedCollider [vtable @ 0x82059DAC] */
struct phConstrainedCollider : phCollider {
    /** Directions in which the object can move, or axes about which it can turn. */
    enum Freedom : int32_t {
        FREEDOM_NONE = 0,
        FREEDOM_ALONG_AXIS = 1,
        FREEDOM_ACROSS_AXIS = 2,  // perpendicular to it
        FREEDOM_ALL = 3,
    };

    enum PositionLimit : int32_t {
        POSITION_INSIDE = 1,   // stay inside the box; a bound of FLT_MAX is not used
        POSITION_OUTSIDE = 2,  // stay outside of it
    };

    enum TurnLimit : int32_t {
        TURN_FROM_REST = 1,  // m_maxAngle.x is the largest angle from m_restRotation
        TURN_PER_AXIS = 2,   // m_minAngle and m_maxAngle limit the angles about x, y and z
    };

    phVec4  m_pushAxis;           // +0x1D0  axis for m_pushFreedom, in the world
    phVec4  m_turnAxis;           // +0x1E0  axis for m_turnFreedom
    int32_t m_pushFreedom;        // +0x1F0  Freedom
    int32_t m_turnFreedom;        // +0x1F4  Freedom
    uint8_t m_paddingAfterTurnFreedom[8];  // +0x1F8
    float   m_restRotation[4];    // +0x200  quaternion
    phVec4  m_maxAngle;           // +0x210
    phVec4  m_minAngle;           // +0x220
    float   m_turnRestitution;    // +0x230  part of the speed kept at a turn limit
    int32_t m_turnLimit;          // +0x234  TurnLimit or 0
    uint8_t m_paddingAfterTurnLimit[8];  // +0x238
    phVec4  m_gravityPoint;       // +0x240  where gravity acts, in the axes of m_matrix
    phVec4  m_maxPosition;        // +0x250
    phVec4  m_minPosition;        // +0x260
    float   m_pushRestitution;    // +0x270  part of the speed kept at a position limit
    int32_t m_positionLimit;      // +0x274  PositionLimit or 0
    uint8_t m_paddingAfterPositionLimit[8];  // +0x278

    phConstrainedCollider();                                                   // @ 0x822DA7E8
    ~phConstrainedCollider() override;                                              // [0]  @ 0x822DA918
    void Update(float timeStep) override;                                         // [5]  @ 0x822DCB08
    void Move(float timeStep) override;                                           // [6]  @ 0x822DCD78
    void ApplyForces(float timeStep) override;                                    // [8]  @ 0x822DCE28
    void MoveInstance() override;                                                 // [11] @ 0x822DCDB8
    void GetInvMassMatrix(phMat44* out, const phVec4* pointA, const phVec4* pointB, int unused7,
                            int unused8, const phVec4* direction) const override;   // [15] @ 0x822DC258
    void GetInvInertiaCrossMatrix(phMat44* /*out*/, const phVec4* /*point*/) const override {}  // [16] shared
    phVec4 GetPointForceVelocity(const phVec4* point, float timeStep, int component) const override;  // [19] @ 0x822DBBE8
    phVec4 GetForceAngVelocity(float timeStep, int component) const override;       // [20] @ 0x822DBDB8
    void GetPointAcceleration(const phVec4* point, phVec4* out) const override;   // [21] @ 0x822DBED8
    void ApplyLevelGravity() override;                                            // [22] @ 0x822DCE68
    void ApplyPush(float scale, const phVec4* push, const phVec4* point, int component) override;  // [36] @ 0x822DCF90
    bool IsConstrained() const override { return true; }                          // [45] shared
    void ConstrainVelocity() override;                                            // [67] @ 0x822DCB38
    void ConstrainAngVelocity() override;                                         // [68] @ 0x822DCC18

    bool CanMove(const phVec4* direction) const;                               // @ 0x822DA960
    bool CanTurn(const phVec4* push, const phVec4* offset) const;              // @ 0x822DABF8
    void KeepPositionInLimits();                                               // @ 0x822DB098
    void KeepRotationInLimits();                                               // @ 0x822DB398
    void BounceTurn(const phVec4* axis);                                       // @ 0x822DB940
    float GetAngleFromRest(float* outRotation) const;                          // @ 0x822DB9F8
    void ConstrainPush(phVec4* push) const;                                    // @ 0x822DBAA8
    void ConstrainTurn(phVec4* turn) const;                                    // @ 0x822DBB48
    void GetPushResponse(phMat44* out, const phVec4* pointA, const phVec4* pointB, int unused7,
                         int unused8, const phVec4* direction) const;          // @ 0x822DC2F0
    void GetTurnResponse(phMat44* out, const phVec4* pointA, const phVec4* pointB, int unused7,
                         int unused8, const phVec4* direction) const;          // @ 0x822DC508
    float GetAngleAboutAxis(int axis) const;                                   // @ 0x822DD1C8
};
PH_CHECK_OFFSET32(phConstrainedCollider, m_pushFreedom, 0x1F0);
PH_CHECK_OFFSET32(phConstrainedCollider, m_turnLimit, 0x234);
PH_CHECK_OFFSET32(phConstrainedCollider, m_positionLimit, 0x274);
static_assert(sizeof(void*) != 4 || sizeof(phConstrainedCollider) == 0x280, "phConstrainedCollider");

} // namespace rage
