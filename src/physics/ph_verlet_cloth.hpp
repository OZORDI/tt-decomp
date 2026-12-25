/**
 * ph_verlet_cloth.hpp — a cloth of points that are held together by edges.
 * Private to src/physics.
 */
#pragma once

#include "ph_bound_layout.hpp"

struct netCallback;

namespace rage {

/** Keeps two vertices at a distance. The solver takes these in groups of eight. */
struct phVerletEdge {
    uint16_t m_vertex[2];        // +0x00
    float    m_restLengthSq;     // +0x04
    float    m_share;            // +0x08 — of a correction that the first vertex makes, 0 to 1
    float    m_compressWeight;   // +0x0C — of the correction of an edge that is too short
};
static_assert(sizeof(phVerletEdge) == 0x10, "phVerletEdge");

/** Header of a growable array. */
struct phClothArray {
    uint32_t m_pElements;        // +0x00
    uint16_t m_count;            // +0x04
    uint16_t m_capacity;         // +0x06
};

/** Edges that are tested as lines against one part of the composite bound. */
struct phClothEdgeRange {
    int32_t m_part;              // +0x00
    int32_t m_first;             // +0x04 — in m_edgeRangeIndices
    int32_t m_end;               // +0x08
};

struct phVerletCloth {
    uint32_t     m_pInst;              // +0x000 — phInst that carries the cloth, or null
    int32_t      m_part;               // +0x004 — its part in the composite bound of the instance
    int32_t      m_firstFree;          // +0x008 — the vertices before this one are not simulated
    uint32_t     m_pEdgeVertices;      // +0x00C — address of an array of int32_t[2]
    uint16_t     m_edgeVertexCount;    // +0x010
    uint16_t     m_edgeVertexCapacity; // +0x012
    uint32_t     m_pStartPositions;    // +0x014 — phVec4[]
    uint16_t     m_startPositionCount;    // +0x018
    uint16_t     m_startPositionCapacity; // +0x01A
    uint32_t     m_pPositions;         // +0x01C — phVec4[]
    uint16_t     m_vertexCount;        // +0x020
    uint16_t     m_vertexCapacity;     // +0x022
    uint32_t     m_pLastPositions;     // +0x024 — phVec4[]
    uint16_t     m_lastPositionCount;     // +0x028
    uint16_t     m_lastPositionCapacity;  // +0x02A
    uint32_t     m_pPolygonOfVertex;   // +0x02C — phClothPolygonMap, or null
    int32_t      m_edgeCount;          // +0x030
    int32_t      m_simulatedCount;     // +0x034 — end of the vertices that move
    uint16_t     m_nIterations;         // +0x038 — name from a debug text of fxCloth, like the next one; passes over the edges in one step
    uint16_t     m_nIterationsPerCollision;     // +0x03A
    uint16_t     m_iterationsPerSecondEdges;   // +0x03C
    float        m_keptVelocity;       // +0x040 — part of the movement that stays from step to step
    float        m_instMotionShare;    // +0x044 — of the instance's movement that the vertices make
    float        m_instBrakeShare;     // +0x048 — of its change that is taken back
    float        m_compressWeight;     // +0x04C — of edges without a weight of their own
    phVec4       m_slowFriction;       // +0x050 — splat; part of a slow sliding movement that stops
    phVec4       m_fastFriction;       // +0x060 — splat; length that a fast one loses
    phVec4       m_slowSpeedSq;        // +0x070 — splat; movements below this are slow
    float        m_thickness;          // +0x080
    float        m_margin;             // +0x084 — distance at which a vertex is tested
    float        m_reservedAfterMargin;  // +0x088 — 0.01, purpose unknown
    float        m_edgeDamping;        // +0x08C
    float        m_edgeStiffness;      // +0x090
    float        m_secondCompressWeight;  // +0x094 — of second edges without a weight of their own
    float        m_secondLengthScale;     // +0x098
    uint8_t      m_usesSecondEdges;    // +0x09C
    uint32_t     m_pEdges;             // +0x0A0 — phVerletEdge[]
    uint16_t     m_storedEdgeCount;    // +0x0A4
    uint16_t     m_edgeCapacity;       // +0x0A6
    uint32_t     m_pSecondEdges;       // +0x0A8 — phVerletEdge[]; they only resist compression
    uint16_t     m_secondEdgeCount;    // +0x0AC
    uint16_t     m_secondEdgeCapacity; // +0x0AE
    phMat44      m_lastInstMatrix;     // +0x0B0
    phVec4       m_lastInstPosition;   // +0x0F0 — one step older than the matrix
    phClothArray m_collisionParts;     // +0x100 — int32_t[]
    phClothArray m_verticesOfPart;     // +0x108 — phClothArray of int32_t[] for each part
    phClothArray m_edgeRanges;         // +0x110 — phClothEdgeRange[]; the count is in words
    uint32_t     m_pEdgeRangeIndices;  // +0x118 — int32_t[]
    uint16_t     m_edgeRangeIndexCount;     // +0x11C
    uint16_t     m_edgeRangeIndexCapacity;  // +0x11E
    phVec4       m_center;             // +0x120
    phVec4       m_radius;             // +0x130 — splat; of a sphere at the center around the vertices
    uint32_t     m_pPartMotions;       // +0x140 — phMat44[], from a place in this step to the same in the last
    uint16_t     m_partMotionCount;     // +0x144
    uint16_t     m_partMotionCapacity;  // +0x146
    uint32_t     m_pMotionOfPart;      // +0x148 — int32_t[]
    uint16_t     m_motionOfPartCount;     // +0x14C
    uint16_t     m_motionOfPartCapacity;  // +0x14E
    int32_t      m_currentPart;        // +0x150 — in contact with the cloth now, or -1
    uint8_t      m_paddingAfterCurrentPart[12];
    phVec4       m_instShift;          // +0x160 — movement that the vertices made with the instance
    float        m_lastTimeStep;       // +0x170
    uint8_t      m_paddingAfterLastTimeStep[12];

    void UpdateAttached(float timeStep, const netCallback* callback);                       // @ 0x82341600
    void Update(float timeStep, const phClothArray* instances, const phClothArray* colliders);  // @ 0x82341A50
    void ResetToStart();                                                                    // @ 0x82340878
    void UpdateSphere();                                                                    // @ 0x823405A8

    // ph_verlet_cloth_collision.cpp
    void PushEdgesOutOfParts();                                                             // @ 0x82338D28
    void CollideWithParts(int hasFriction);                                                 // @ 0x82339080
    void CollideOnPath(const phClothArray* instances, const phClothArray* colliders);       // @ 0x82339980
    void CollideWithInstances(const phClothArray* instances);                               // @ 0x82339AC8

private:
    float BeginStep(float timeStep);
    void  Integrate(float timeStep);
    void  FollowInstance();                                                                 // @ 0x823404B0
    void  UpdatePartMotions();

    void CollideWithGeometry(phBoundGeometry* bound, const phVec4* slack, const phVec4* margin,
                             int hasFriction);                                              // @ 0x82339240
    void CollideWithSphere(const phBound* bound, int part, const phVec4* slack, const phVec4* margin,
                           int hasFriction);                                                // @ 0x82338588
    void CollideWithCapsule(const phBoundCapsule* bound, int part, const phVec4* slack, const phVec4* margin,
                            int hasFriction);                                               // @ 0x82338730
    void CollideWithTaperedCapsule(const phBoundTaperedCapsule* bound, int part, const phVec4* slack,
                                   const phVec4* margin, int hasFriction);                  // @ 0x823389E8
    void CollideWithRound(const phBound* bound, int part, const phVec4* slack, const phVec4* margin,
                          int hasFriction);
    void CollideOnPathWithBound(phBound* bound, const phMat44* lastMatrix, const phMat44* matrix,
                                const phVec4* keptVelocity, const phVec4* minLengthSq);     // @ 0x82337360
    void MoveToHit(const phMat44* matrix, const phVec4* position, const phVec4* fraction, const phSegment* path,
                   phVec4* positions, int vertex);                                          // @ 0x82337180
    void PushVertex(phVec4* position, int hasFriction, const phVec4& direction, const phVec4& depth,
                    const phVec4& last);                                                    // @ 0x82337008
};
PH_CHECK_OFFSET(phVerletCloth, m_pEdges, 0xA0);
PH_CHECK_OFFSET(phVerletCloth, m_lastInstPosition, 0xF0);
PH_CHECK_OFFSET(phVerletCloth, m_center, 0x120);
PH_CHECK_OFFSET(phVerletCloth, m_instShift, 0x160);
PH_CHECK_OFFSET(phVerletCloth, m_lastTimeStep, 0x170);
static_assert(sizeof(phVerletCloth) == 0x180, "phVerletCloth");

/** Polygon of the geometry bound that each vertex was over last, and at the start. */
struct phClothPolygonMap {
    uint32_t m_pCurrent;    // +0x00 — uint16_t[]
    uint16_t m_currentCount;      // +0x04
    uint16_t m_currentCapacity;   // +0x06
    uint32_t m_pStart;      // +0x08 — uint32_t[]
    uint16_t m_startCount;        // +0x0C
    uint16_t m_startCapacity;     // +0x0E
    uint32_t m_pReservedArray;    // +0x10 — a pointer; it and the next two have the form of a third array, purpose unknown
    uint16_t m_reservedCount;     // +0x14
    uint16_t m_reservedCapacity;  // +0x16
};
static_assert(sizeof(phClothPolygonMap) == 0x18, "phClothPolygonMap");

/**
 * Moves the vertices of each edge towards its length, and lets the last
 * positions follow so that `damping` of the speed along the edge is lost.
 * `stretchWeight` is the weight of edges that are too long. @ 0x82340DB8
 */
void phVerletEdges_Solve(int count, phVec4* positions, phVec4* lastPositions, const phVerletEdge* edges, int unused,
                         float damping, const phVec4& stretchWeight);

/** Cheaper correction without a square root, and without damping. @ 0x82340900 */
void phVerletEdges_Relax(int count, phVec4* positions, const phVerletEdge* edges, float stiffness);

} // namespace rage
