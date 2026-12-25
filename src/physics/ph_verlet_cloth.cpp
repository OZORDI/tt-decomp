/**
 * ph_verlet_cloth.cpp — phVerletCloth: movement of the vertices and the edges
 * between them.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_verlet_cloth.hpp"

#include <float.h>

#include "../game/network/pong_net_message_data.hpp"
#include "../rage/animation/anim_math.hpp"
#include "../rage/math/scaled_sum.hpp"
#include "ph_collider_math.hpp"
#include "ph_field_access.hpp"
#include "ph_inst.hpp"
#include "ph_spatial_math.hpp"

extern float g_gravity[];      // @ 0x825CBCE0  gravity

namespace rage {

namespace {

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const phVec4 kOnes = {1.0f, 1.0f, 1.0f, 0.0f};  // @ 0x825CB7C0
const int    kEdgeGroup = 8;

float DistanceSq(const phVec4& a, const phVec4& b) {
    alignas(16) const phVec4 difference = a - b;
    return phDot3(difference, difference);
}

phMat44* InstMatrix(uint32_t instance) {
    return &phGuestPtr<phInst>(instance)->m_matrix;
}

} // namespace

/**
 * phVerletEdges_Solve (pongCreatureInst_0DB8) @ 0x82340DB8 | size: 0x844
 *
 * All edges of a group see the positions from before the group. The original
 * has this unrolled.
 */
void phVerletEdges_Solve(int count, phVec4* positions, phVec4* lastPositions, const phVerletEdge* edges, int /*unused*/,
                         float damping, const phVec4& stretchWeight) {
    for (int first = 0; first < count; first += kEdgeGroup) {
        phVec4 position[kEdgeGroup][2];
        phVec4 last[kEdgeGroup][2];
        for (int i = 0; i < kEdgeGroup; i++) {
            const phVerletEdge& edge = edges[first + i];
            const phVec4& a = positions[edge.m_vertex[0]];
            const phVec4& b = positions[edge.m_vertex[1]];
            const phVec4& lastA = lastPositions[edge.m_vertex[0]];
            const phVec4& lastB = lastPositions[edge.m_vertex[1]];

            alignas(16) const phVec4 difference = a - b;
            const float  lengthSq = phDot3(difference, difference);
            const float  inverseLength = phEstimateReciprocalRoot(lengthSq);
            alignas(16) const phVec4 direction = difference * inverseLength;
            alignas(16) const phVec4 weight = edge.m_restLengthSq > lengthSq ? phSplat(edge.m_compressWeight) : stretchWeight;
            const float  excess = 1.0f / inverseLength - phLengthFromSquare(edge.m_restLengthSq);
            alignas(16) const phVec4 shareA = kZero - phSplat(edge.m_share);
            alignas(16) const phVec4 shareB = kOnes - phSplat(edge.m_share);

            const float speed = phDot3((lastA - a) - (lastB - b), direction) * damping;
            position[i][0] = rage::AddScaled(a, direction, phScale(shareA, weight) * excess);
            position[i][1] = rage::AddScaled(b, direction, phScale(shareB, weight) * excess);
            last[i][0] = rage::AddScaled(lastA, direction, shareA * speed);
            last[i][1] = rage::AddScaled(lastB, direction, shareB * speed);
        }
        for (int i = 0; i < kEdgeGroup; i++) {
            for (int end = 0; end < 2; end++) {
                positions[edges[first + i].m_vertex[end]] = position[i][end];
                lastPositions[edges[first + i].m_vertex[end]] = last[i][end];
            }
        }
    }
}

/** Adds v * s to x, y and z of `total`. */
static void AddScaled3(phVec4* total, const phVec4& v, float s) {
    const float w = total->w;
    *total = phAddScaled(*total, v, s);
    total->w = w;
}

/** phVerletEdges_Relax (pongCreatureInst_0900) @ 0x82340900 | size: 0x4B8 */
void phVerletEdges_Relax(int count, phVec4* positions, const phVerletEdge* edges, float stiffness) {
    for (int first = 0; first < count; first += kEdgeGroup) {
        phVec4 position[kEdgeGroup][2];
        for (int i = 0; i < kEdgeGroup; i++) {
            const phVerletEdge& edge = edges[first + i];
            const phVec4& a = positions[edge.m_vertex[0]];
            const phVec4& b = positions[edge.m_vertex[1]];
            alignas(16) const phVec4 difference = a - b;
            const float  lengthSq = phDot3(difference, difference);
            const float  weight = edge.m_restLengthSq > lengthSq ? edge.m_compressWeight : 1.0f;
            const float  excess =
                1.0f - phProduct(edge.m_restLengthSq + edge.m_restLengthSq, 1.0f / (edge.m_restLengthSq + lengthSq));

            // w moves by an undefined amount in the original, unless both are equal there.
            position[i][0] = a;
            position[i][1] = b;
            AddScaled3(&position[i][0], difference, excess * (0.0f - edge.m_share * stiffness * weight));
            AddScaled3(&position[i][1], difference, excess * ((1.0f - edge.m_share) * stiffness * weight));
        }
        for (int i = 0; i < kEdgeGroup; i++) {
            positions[edges[first + i].m_vertex[0]] = position[i][0];
            positions[edges[first + i].m_vertex[1]] = position[i][1];
        }
    }
}

/** Part of Update and UpdateAttached. Fits the kept velocity to the time step and returns the old value. */
float phVerletCloth::BeginStep(float timeStep) {
    const float keptVelocity = m_keptVelocity;
    m_keptVelocity = keptVelocity / m_lastTimeStep * timeStep;
    m_lastTimeStep = timeStep;
    return keptVelocity;
}

/** Part of Update and UpdateAttached. */
void phVerletCloth::Integrate(float timeStep) {
    const phVec4 gravity = {g_gravity[0], g_gravity[1], g_gravity[2], g_gravity[3]};
    alignas(16) const phVec4 fall = gravity * timeStep * timeStep;
    phVec4* positions = phGuestPtr<phVec4>(m_pPositions);
    phVec4* lastPositions = phGuestPtr<phVec4>(m_pLastPositions);
    for (int i = m_firstFree; i < m_simulatedCount; i++) {
        alignas(16) const phVec4 last = lastPositions[i];
        lastPositions[i] = positions[i];
        // w stays; the original adds an undefined amount to it.
        phAdd3(&positions[i], phAddScaled(fall, positions[i] - last, m_keptVelocity));
    }
}

/**
 * phVerletCloth::FollowInstance (pongCreatureInst_04B0_wrh) @ 0x823404B0 | size: 0xF4
 *
 * Moves all vertices with the instance, by a part of its movement. A part of
 * its acceleration is taken off again if that is along the movement.
 */
void phVerletCloth::FollowInstance() {
    if (m_pInst == 0) {
        return;
    }
    const phVec4& lastPosition = m_lastInstMatrix.row[3];
    alignas(16) const phVec4 movement = InstMatrix(m_pInst)->row[3] - lastPosition;
    alignas(16) const phVec4 change = movement - (lastPosition - m_lastInstPosition);
    const float brake = phSelect(phDot3(change, movement), -(m_instBrakeShare * m_instMotionShare), 0.0f);
    m_instShift = phAddScaled(movement * m_instMotionShare, change, brake);

    phVec4* positions = phGuestPtr<phVec4>(m_pPositions);
    phVec4* lastPositions = phGuestPtr<phVec4>(m_pLastPositions);
    for (int i = m_firstFree; i < m_vertexCount; i++) {
        positions[i] = positions[i] + m_instShift;
        lastPositions[i] = lastPositions[i] + m_instShift;
    }
}

/** Part of UpdateAttached. */
void phVerletCloth::UpdatePartMotions() {
    alignas(16) phMat44 instMatrix = *InstMatrix(m_pInst);
    alignas(16) phMat44 lastInstMatrix = m_lastInstMatrix;
    const phBoundComposite* bound = static_cast<const phBoundComposite*>(phGuestPtr<const phInst>(m_pInst)->Bound());
    phMat44* motions = phGuestPtr<phMat44>(m_pPartMotions);
    const int count = m_collisionParts.m_count;
    for (int i = 0; i < count; i++) {
        const int part = phGuestPtr<const int32_t>(m_collisionParts.m_pElements)[i];
        alignas(16) phMat44 matrix = phGuestPtr<const phMat44>(bound->m_pChildMatrices)[part];
        alignas(16) phMat44 lastMatrix = phGuestPtr<const phMat44>(bound->m_pLastChildMatrices)[part];
        Matrix_PostMultiply(&matrix, &instMatrix);
        Matrix_PostMultiply(&lastMatrix, &lastInstMatrix);
        phMat44_InvertOrthonormalInPlace(&matrix);
        Matrix_Multiply(&motions[i], &matrix, &lastMatrix);
    }
}

/**
 * phVerletCloth::UpdateAttached (pongCreatureInst_1600_g) @ 0x82341600 | size: 0x450
 *
 * One step of a cloth that hangs on an instance and collides with its parts.
 */
void phVerletCloth::UpdateAttached(float timeStep, const netCallback* callback) {
    const float keptVelocity = BeginStep(timeStep);
    FollowInstance();
    if (m_pInst != 0) {
        UpdatePartMotions();
    }
    Integrate(timeStep);
    if (callback != nullptr) {
        callback->Invoke(nullptr);
    }

    phVec4* positions = phGuestPtr<phVec4>(m_pPositions);
    const phVerletEdge* edges = phGuestPtr<const phVerletEdge>(m_pEdges);
    phVerletEdges_Solve(m_edgeCount, positions, phGuestPtr<phVec4>(m_pLastPositions), edges, 0, m_edgeDamping, kOnes);
    int untilCollision = m_nIterationsPerCollision;
    int sinceSecondEdges = 0;
    for (int i = 1; i < m_nIterations; i++) {
        phVerletEdges_Relax(m_edgeCount, positions, edges, m_edgeStiffness);
        sinceSecondEdges++;
        if (sinceSecondEdges == m_iterationsPerSecondEdges && m_usesSecondEdges == 1) {
            phVerletEdges_Solve(m_secondEdgeCount, positions, phGuestPtr<phVec4>(m_pLastPositions),
                                phGuestPtr<const phVerletEdge>(m_pSecondEdges), 0, m_edgeDamping, kZero);
            sinceSecondEdges = 0;
        }
        untilCollision--;
        if (untilCollision == 0) {
            PushEdgesOutOfParts();
            if (m_pInst != 0) {
                CollideWithParts(1);
            }
            untilCollision = m_nIterationsPerCollision;
        }
    }
    PushEdgesOutOfParts();
    if (m_pInst != 0) {
        CollideWithParts(0);
    }

    m_keptVelocity = keptVelocity;
    if (m_pInst != 0) {
        m_lastInstPosition = m_lastInstMatrix.row[3];
        m_lastInstMatrix = *InstMatrix(m_pInst);
    }
}

/**
 * phVerletCloth::Update (lvlTable_1A50) @ 0x82341A50 | size: 0x238
 *
 * One step of a cloth that collides with the instances in the array.
 */
void phVerletCloth::Update(float timeStep, const phClothArray* instances, const phClothArray* colliders) {
    const float keptVelocity = BeginStep(timeStep);
    CollideOnPath(instances, colliders);
    Integrate(timeStep);

    phVec4* positions = phGuestPtr<phVec4>(m_pPositions);
    const phVerletEdge* edges = phGuestPtr<const phVerletEdge>(m_pEdges);
    phVerletEdges_Solve(m_edgeCount, positions, phGuestPtr<phVec4>(m_pLastPositions), edges, 0, m_edgeDamping, kOnes);
    if (m_usesSecondEdges) {
        phVerletEdges_Solve(m_secondEdgeCount, positions, phGuestPtr<phVec4>(m_pLastPositions),
                            phGuestPtr<const phVerletEdge>(m_pSecondEdges), 0, m_edgeDamping, kZero);
    }
    for (int done = 1; done < m_nIterations; done += m_nIterationsPerCollision) {
        for (int i = 0; i < m_nIterationsPerCollision && done + i < m_nIterations; i++) {
            phVerletEdges_Relax(m_edgeCount, positions, edges, m_edgeStiffness);
        }
        CollideWithInstances(instances);
    }
    CollideWithInstances(instances);
    m_keptVelocity = keptVelocity;
}

/** phVerletCloth::ResetToStart (phBoundTaperedCapsule_0878_p45) @ 0x82340878 | size: 0x88 — without any speed */
void phVerletCloth::ResetToStart() {
    const phClothPolygonMap* map = m_pPolygonOfVertex != 0 ? phGuestPtr<const phClothPolygonMap>(m_pPolygonOfVertex) : nullptr;
    for (int i = 0; i < m_vertexCount; i++) {
        const phVec4 position = phGuestPtr<const phVec4>(m_pStartPositions)[i];
        phGuestPtr<phVec4>(m_pLastPositions)[i] = position;
        phGuestPtr<phVec4>(m_pPositions)[i] = position;
        if (map != nullptr) {
            phGuestPtr<uint16_t>(map->m_pCurrent)[i] = static_cast<uint16_t>(phGuestPtr<const uint32_t>(map->m_pStart)[i]);
        }
    }
}

/**
 * phVerletCloth::UpdateSphere (phBoundTaperedCapsule_05A8_p45) @ 0x823405A8 | size: 0x13C
 *
 * The center is the mean of the vertices, but the radius is half the diagonal
 * of their box, so vertices can lie outside.
 */
void phVerletCloth::UpdateSphere() {
    const phVec4* positions = phGuestPtr<const phVec4>(m_pPositions);
    phVec4 sum = kZero;
    alignas(16) phVec4 smallest = {FLT_MAX, FLT_MAX, FLT_MAX, 0.0f};
    alignas(16) phVec4 largest = {-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f};
    for (int i = 0; i < m_vertexCount; i++) {
        const phVec4& position = positions[i];
        sum = sum + position;
        smallest.x = smallest.x > position.x ? position.x : smallest.x;
        smallest.y = smallest.y > position.y ? position.y : smallest.y;
        smallest.z = smallest.z > position.z ? position.z : smallest.z;
        largest.x = position.x > largest.x ? position.x : largest.x;
        largest.y = position.y > largest.y ? position.y : largest.y;
        largest.z = position.z > largest.z ? position.z : largest.z;
    }
    m_center = sum * (1.0f / static_cast<float>(m_vertexCount));
    const float radius = phLengthFromSquare(DistanceSq(largest, smallest)) * 0.5f;
    m_radius = {radius, radius, radius, 0.0f};
}

} // namespace rage
