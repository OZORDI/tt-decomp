/**
 * ph_rope.hpp — a rope of mass points that carries the capsules of a composite
 * bound. Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"
#include "ph_impact_list.hpp"
#include "ph_inst_behavior.hpp"

namespace rage {

/** A mass point. The rows of m_constraint are 3x3; their fourth lanes are not meaningful. */
struct phRopeVertex {
    phMat44  m_constraint;       // +0x000 — takes the forbidden directions out of a change, if held or in contact
    phVec4   m_force;            // +0x040 — change of m_totalForce in this iteration
    phVec4   m_move;             // +0x050 — change of the position in this iteration
    phVec4   m_velocityChange;   // +0x060
    phVec4   m_position;         // +0x070
    phVec4   m_velocity;         // +0x080
    phVec4   m_restPosition;     // +0x090 — in the world, from Init
    phVec4   m_lastPosition;     // +0x0A0 — at the start of the step
    phVec4   m_lastVelocity;     // +0x0B0
    phVec4   m_totalForce;       // +0x0C0
    phVec4   m_reservedAfterTotalForce;  // +0x0D0 — only cleared, purpose unknown
    phVec4   m_outsideForce;     // +0x0E0 — m_totalForce at the start of the step
    phVec4   m_holdVelocity;     // +0x0F0 — change of the velocity that stops a held vertex
    phVec4   m_holdMove;         // +0x100 — movement that brings it to its place
    phVec4   m_normal;           // +0x110 — of the contact
    float    m_contactSpeed;     // +0x120 — of the vertex towards the surface, not negative
    float    m_contactDepth;     // +0x124
    float    m_surfaceSpeed;     // +0x128 — of the surface along the normal
    uint8_t  m_paddingAfterSurfaceSpeed[4];
    phVec4   m_holdVelocityPerIteration;   // +0x130
    phVec4   m_holdMovePerIteration;       // +0x140
    float    m_contactSpeedPerIteration;   // +0x150
    float    m_contactDepthPerIteration;   // +0x154
    float    m_mass;             // +0x158
    float    m_invMass;          // +0x15C
    float    m_restMass;         // +0x160 — from Init; Reset goes back to it
    int32_t  m_next;             // +0x164 — vertex, or -1
    int32_t  m_restNext;         // +0x168
    uint8_t  m_isInContact;      // +0x16C
    uint8_t  m_isHeld;           // +0x16D
    uint8_t  m_isPinned;         // +0x16E — held at its rest position in every step

    void    HoldAt(const phVec4* position, const phVec4* velocity);                    // @ 0x82342068
    bool    AddContact(const phVec4* normal, float depth, const phVec4* velocity);     // @ 0x82342138
    int32_t BeginIterations(const phVec4* gravity, float drag, float unused);          // @ 0x82342238
    int32_t Predict(float timeStep, float drag);                                       // @ 0x82342340
    int32_t Advance(float timeStep, float drag);                                       // @ 0x82342680
};
PH_CHECK_OFFSET(phRopeVertex, m_position, 0x70);
PH_CHECK_OFFSET(phRopeVertex, m_totalForce, 0xC0);
PH_CHECK_OFFSET(phRopeVertex, m_holdVelocityPerIteration, 0x130);
PH_CHECK_OFFSET(phRopeVertex, m_next, 0x164);
static_assert(sizeof(phRopeVertex) == 0x170, "phRopeVertex");

/** A spring between two vertices, with one part of the bound around it. */
struct phRopeEdge {
    phVec4   m_side;             // +0x00 — a direction across the edge
    phVec4   m_restSide;         // +0x10
    float    m_reservedAfterRestSide;  // +0x20 — only cleared, purpose unknown
    float    m_reservedBeforeLengths;  // +0x24 — only cleared, purpose unknown
    float    m_reservedLength;   // +0x28 — Reset gives it the rest length; purpose unknown
    float    m_length;           // +0x2C — that the spring wants
    float    m_restLength;       // +0x30
    int32_t  m_vertex[2];        // +0x34
    int32_t  m_previous;         // +0x3C — edge, or -1
    int32_t  m_next;             // +0x40
    int32_t  m_restVertex[2];    // +0x44
    int32_t  m_restPrevious;     // +0x4C
    int32_t  m_restNext;         // +0x50
    int32_t  m_part;             // +0x54 — of the composite bound
    uint8_t  m_paddingAfterPart[8];
};
PH_CHECK_OFFSET(phRopeEdge, m_vertex, 0x34);
PH_CHECK_OFFSET(phRopeEdge, m_part, 0x54);
static_assert(sizeof(phRopeEdge) == 0x60, "phRopeEdge");

/** rage::phRope [vtable @ 0x820650B0]. Edge 0 and vertex 0 are the start of the rope. */
class phRope : public phInstBehavior {
public:
    /** Room for 128 edges and vertices. Without Init the rope has none. Expanded inline in the original. */
    phRope();
    ~phRope() override;                                                                  // [0] @ 0x82342A38, body @ 0x82342A88
    phRope(const phRope&) = delete;
    phRope& operator=(const phRope&) = delete;

    void Reset() override;                                                               // [1] @ 0x823433A0
    bool vfn_2() override { return true; }                                               // [2] shared
    bool IsAtRest() const override { return m_isAsleep; }                                // [3] @ 0x82342060
    void Update(float timeStep) override;                                                // [5] @ 0x823435D8
    bool AcceptsImpacts(phImpactList* impacts, phInstBehavior* other) override;          // [6] @ 0x823454A0
    bool CanActivate() const override { return false; }                                  // [7] shared
    bool AcceptsConstraint(phPointConstraint* constraint, float invTimeStep, phImpact* impact) override;  // [8] @ 0x82344AF8

    void Init(phInst* instance, phMat44* matrices, phMat44* lastMatrices, float density);  // @ 0x82342AE8
    void RemoveEdge(int32_t edge);                                                       // @ 0x823453C0
    void AddForce(const phVec4* force, const phVec4* position, int32_t edge);            // @ 0x823458F0

    static constexpr int32_t MAX_IGNORED = 4;
    static constexpr int32_t MAX_IGNORED_PARTS = 6;

    // m_pInst has a composite bound of capsules.
    phRopeEdge*   m_pEdges;          // +0x08 — [m_edgeCount]
    phRopeVertex* m_pVertices;       // +0x0C — [m_vertexCount]
    phMat44* m_pMatrices;            // +0x10 — of the parts
    phMat44* m_pLastMatrices;        // +0x14 — one step before
    phMat44* m_pOwnMatrices;         // +0x18 — used if Init gets none
    phMat44* m_pOwnLastMatrices;     // +0x1C
    phInst*  m_pIgnored[MAX_IGNORED];                          // +0x20 — instances that parts of the rope pass through
    int32_t  m_ignoredPartCount[MAX_IGNORED];                  // +0x30 — -1: all
    int32_t  m_ignoredParts[MAX_IGNORED][MAX_IGNORED_PARTS];   // +0x40 — of the rope
    int32_t  m_ignoredCount;         // +0xA0
    int32_t* m_pEdgeOfPart;          // +0xA4 — -1: none
    int32_t  m_vertexCount;          // +0xA8
    int32_t  m_edgeCount;            // +0xAC
    float    m_reservedAfterEdgeCount;  // +0xB0 — 64 from Init; purpose unknown
    float    m_damping;              // +0xB4 — of the springs
    float    m_reservedAfterDamping;  // +0xB8 — 0 from Init; purpose unknown
    float    m_stiffness;            // +0xBC — of the springs
    float    m_drag;                 // +0xC0
    float    m_density;              // +0xC4 — mass per length
    float    m_sleepDistance;        // +0xC8
    float    m_sleepSpeed;           // +0xCC
    bool     m_isAsleep;             // +0xD0
    alignas(16) phVec4 m_instanceOffset;    // +0xE0 — position of the instance at Init
    int32_t  m_freeEdge;             // +0xF0 — first of the unused ones
    int32_t  m_freeVertex;           // +0xF4
    int32_t  m_restFreeEdge;         // +0xF8
    int32_t  m_restFreeVertex;       // +0xFC

private:
    void UpdateMatrices();                                                               // @ 0x82344EA8
    void UpdateBound(int32_t vertexCount);                                               // @ 0x82345170

    const phBoundComposite* Bound() const;
    phBoundCapsule* Capsule(int32_t part) const;
    int32_t NearerVertex(const phRopeEdge& edge, const phVec4& position, float* distanceSq) const;
    bool    IgnoresPart(int32_t ignored, int32_t part) const;
    bool    IsHoldSmall(const phRopeVertex& vertex) const;
    void    ShortenEdges();
    bool    FinishStep(int32_t* vertexCount);
};
PH_CHECK_OFFSET32(phRope, m_ignoredCount, 0xA0);
PH_CHECK_OFFSET32(phRope, m_isAsleep, 0xD0);
PH_CHECK_OFFSET32(phRope, m_instanceOffset, 0xE0);
static_assert(sizeof(void*) != 4 || sizeof(phRope) == 0x100, "phRope");

/** fragCacheEntry::CreateRope is the only place that makes one. m_pEdgeOfPart is not set. */
inline phRope::phRope()
    : m_pEdges(nullptr), m_pVertices(nullptr), m_pMatrices(nullptr), m_pLastMatrices(nullptr), m_pOwnMatrices(nullptr),
      m_pOwnLastMatrices(nullptr), m_ignoredCount(0), m_vertexCount(128), m_edgeCount(128), m_reservedAfterEdgeCount(0.0f),
      m_damping(0.0f), m_reservedAfterDamping(0.0f), m_stiffness(0.0f), m_drag(0.0f), m_density(0.0f), m_sleepDistance(0.008f),
      m_sleepSpeed(0.04f), m_isAsleep(false) {
    for (int32_t i = 0; i < MAX_IGNORED; i++) {
        m_pIgnored[i] = nullptr;
        m_ignoredPartCount[i] = -1;
        for (int32_t& part : m_ignoredParts[i]) {
            part = 0;
        }
    }
}

}  // namespace rage
