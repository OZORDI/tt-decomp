/**
 * ph_rope_solver.cpp — one step of a rope: springs between mass points, solved
 * with a fixed number of implicit iterations.
 */

#include "ph_rope.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"
#include "ph_level.hpp"
#include "ph_world.hpp"
#include "rage/math/rounded_product.hpp"
#include "xam/xe_buffers.h"

struct vec3;

void Vector_ClampLength(vec3* vector, float minimum, float maximum);  // @ 0x821D4EA0


extern "C" float g_gravity[];      // @ 0x825CBCE0  gravity vector

namespace rage {
namespace {

constexpr int32_t kPasses = 2;
constexpr int32_t kIterations = 15;
constexpr float   kPerIteration = 1.0f / 32.0f;
constexpr int32_t kShortenPasses = 4;
constexpr float   kMaxStretch = 0.3f;
constexpr float   kMaxHoldMove = 10.0f;
constexpr float   kMaxHoldSpeed = 60.0f;
constexpr float   kMaxMove = 0.05f;  // of a vertex in one iteration

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};

/** Growable array of 3x3 matrices, one for each edge. Row 3 of the matrices is not used. */
class phRopeMatrices {
public:
    explicit phRopeMatrices(int32_t count) { Allocate64ByteElementBuffer(&m_array, count); }
    ~phRopeMatrices() {
        if (m_array.capacity != 0) {
            rage_free(m_array.data);
        }
    }
    phRopeMatrices(const phRopeMatrices&) = delete;
    phRopeMatrices& operator=(const phRopeMatrices&) = delete;

    phMat44& operator[](int32_t index) const { return static_cast<phMat44*>(m_array.data)[index]; }

private:
    XeBuffer m_array = {};
};

/** How the force of each spring on its first vertex changes. */
struct phRopeSprings {
    phRopeMatrices m_byMove;        // for a relative movement
    phRopeMatrices m_byVelocity;    // for a relative velocity
    phRopeMatrices m_byMoveSq[3];   // second order: one form for each component of the force

    explicit phRopeSprings(int32_t edgeCount)
        : m_byMove(edgeCount),
          m_byVelocity(edgeCount),
          m_byMoveSq{phRopeMatrices(edgeCount), phRopeMatrices(edgeCount), phRopeMatrices(edgeCount)} {}
};

float Larger(float a, float b) {
    return phSelect(a - b, a, b);
}

/** Removes the forbidden directions from a change of a held or touching vertex and puts the wanted change there. */
void Constrain(const phRopeVertex& vertex, phVec4* change, const phVec4& holdChange, float contactChange) {
    if (vertex.m_isHeld) {
        *change = phRotate(vertex.m_constraint, *change) + holdChange;
    } else if (vertex.m_isInContact) {
        const float outward = phDot3(vertex.m_normal, *change);
        *change = phAddScaled(phRotate(vertex.m_constraint, *change), vertex.m_normal, Larger(contactChange, outward));
    }
}

/** Adds the force of the spring of an edge to both vertices and derives its changes, the `spring`th ones. */
void PrepareSpring(const phRope& rope, const phRopeEdge& edge, const phRopeSprings& springs, int32_t spring) {
    phRopeVertex& a = rope.m_pVertices[edge.m_vertex[0]];
    phRopeVertex& b = rope.m_pVertices[edge.m_vertex[1]];
    const phVec4 difference = b.m_position - a.m_position;
    const float distance = sqrtf(phDot3(difference, difference));
    const float shortest = edge.m_length * 0.5f;
    const float longest = RoundedProduct(edge.m_length, 1.5f);
    float length = Larger(distance, shortest);
    length = phSelect(length - longest, longest, length);

    const float invLength = 1.0f / length;
    const float ratio = RoundedProduct(invLength, edge.m_length);
    const float invLengthSq = invLength * invLength;
    const phVec4 direction = phDivide3(difference, distance);
    const phVec4 velocity = b.m_velocity - a.m_velocity;
    const float dampingForce = phDot3(velocity, direction) * rope.m_damping;

    const phVec4 force = phAddScaled(direction * ((length - edge.m_length) * rope.m_stiffness), direction, dampingForce);
    a.m_totalForce = a.m_totalForce + force;
    b.m_totalForce = b.m_totalForce - force;

    const float dampingPerLength = rope.m_damping * invLength;
    const float forcePerLength = RoundedProduct(invLength, dampingForce);
    const float stretchStiffness = RoundedProduct(1.0f - ratio, rope.m_stiffness);
    const phVec4 bend = difference * (rope.m_stiffness * ratio * invLengthSq);

    const float d[3] = {difference.x, difference.y, difference.z};
    const float n[3] = {direction.x, direction.y, direction.z};
    const float v[3] = {velocity.x, velocity.y, velocity.z};
    const float s[3] = {bend.x, bend.y, bend.z};
    for (int i = 0; i < 3; i++) {
        phVec4 row = bend * -d[i];
        (&row.x)[i] -= stretchStiffness;
        row = phSubtractScaled(row, direction, v[i] * dampingPerLength);
        row = phAddScaled(row, direction, n[i] * (forcePerLength * 2.0f));
        (&row.x)[i] -= forcePerLength;
        springs.m_byMove[spring].row[i] = row;
        springs.m_byVelocity[spring].row[i] = direction * -(rope.m_damping * n[i]);
    }

    const float threeInvLengthSq = invLengthSq * 3.0f;
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) {
            const float product = threeInvLengthSq * d[i > j ? i : j] * d[i > j ? j : i];
            phVec4 row = bend * (i == j ? 1.0f - product : -product);
            if (i == j) {
                (&row.x)[i] += s[i] * 2.0f;
            } else {
                (&row.x)[i] += s[j];
                // The original leaves this out for the y form and z row; an oversight, as the x and z forms have it.
                if (!(i == 1 && j == 2)) {
                    (&row.x)[j] += s[i];
                }
            }
            springs.m_byMoveSq[i][spring].row[j] = row;
        }
    }
}

/** Adds the force that a spring gains by the current change of its vertices. */
void ApplySpring(const phRope& rope, const phRopeEdge& edge, const phRopeSprings& springs, int32_t spring) {
    phRopeVertex& a = rope.m_pVertices[edge.m_vertex[0]];
    phRopeVertex& b = rope.m_pVertices[edge.m_vertex[1]];
    const phVec4 move = a.m_move - b.m_move;
    const phVec4 velocity = a.m_velocityChange - b.m_velocityChange;

    const phVec4 byMove = phRotate(springs.m_byMove[spring], move);
    a.m_force = a.m_force + byMove;
    b.m_force = b.m_force - byMove;

    const phVec4 byVelocity = phRotate(springs.m_byVelocity[spring], velocity);
    a.m_force = a.m_force + byVelocity;
    b.m_force = b.m_force - byVelocity;

    const phVec4 byMoveSq = {phDot3(move, phRotate(springs.m_byMoveSq[0][spring], move)),
                             phDot3(move, phRotate(springs.m_byMoveSq[1][spring], move)),
                             phDot3(move, phRotate(springs.m_byMoveSq[2][spring], move)), byVelocity.w};
    a.m_force = a.m_force + byMoveSq;
    b.m_force = b.m_force - byMoveSq;
}

void ApplySprings(const phRope& rope, const phRopeSprings& springs) {
    const phRopeEdge* edges = rope.m_pEdges;
    int32_t spring = 0;
    int32_t index = 0;
    do {
        ApplySpring(rope, edges[index], springs, spring++);
        index = edges[index].m_next;
    } while (index != -1);
}

void LimitSpeed(phVec4* velocity) {
    const float speedSq = phDot3(*velocity, *velocity);
    if (speedSq > 1.0f) {
        *velocity = *velocity * (1.0f / phLengthFromSquare(speedSq));
    }
}

/** Forgets everything but place and velocity. */
void StopChanges(phRopeVertex* vertex) {
    vertex->m_totalForce = kZero;
    vertex->m_reservedAfterTotalForce = kZero;
    vertex->m_outsideForce = kZero;
    vertex->m_force = kZero;
    vertex->m_velocityChange = kZero;
    vertex->m_move = kZero;
    vertex->m_lastPosition = vertex->m_position;
    vertex->m_lastVelocity = vertex->m_velocity;
}

}  // namespace

// ── Vertices ────────────────────────────────────────────────────────────────

/**
 * phRopeVertex::HoldAt (phRope_2068) @ 0x82342068 | size: 0xCC
 *
 * Moves the vertex to a position in this step and stops it there. The original
 * takes a velocity too, but always uses zero.
 */
void phRopeVertex::HoldAt(const phVec4* position, const phVec4* /* velocity */) {
    m_holdMove = *position - m_position;
    Vector_ClampLength(reinterpret_cast<vec3*>(&m_holdMove), 0.0f, kMaxHoldMove);
    m_holdVelocity = kZero - m_velocity;
    Vector_ClampLength(reinterpret_cast<vec3*>(&m_holdVelocity), 0.0f, kMaxHoldSpeed);
    m_constraint = {{kZero, kZero, kZero, kZero}};
    m_isHeld = 1;
}

/**
 * phRopeVertex::AddContact (phRope_2138_wrh) @ 0x82342138 | size: 0xFC
 *
 * `velocity` is that of the surface. Only the first contact of a step counts.
 */
bool phRopeVertex::AddContact(const phVec4* normal, float depth, const phVec4* velocity) {
    if (m_isInContact) {
        return false;
    }
    m_normal = *normal;
    m_contactDepth = depth;
    const float outwardSpeed = phDot3(m_normal, m_velocity - *velocity);
    m_contactSpeed = phSelect(outwardSpeed, 0.0f, -outwardSpeed);
    m_surfaceSpeed = phDot3(*velocity, m_normal);

    // Unit matrix minus the outer product of the normal; the fourth lanes stay.
    const float x = normal->x;
    const float y = normal->y;
    const float z = normal->z;
    phVec4* row = m_constraint.row;
    row[0] = {1.0f - x * x, -(y * x), -(z * x), row[0].w};
    row[1] = {row[0].y, 1.0f - y * y, -(z * y), row[1].w};
    row[2] = {row[0].z, row[1].z, 1.0f - z * z, row[2].w};
    m_isInContact = 1;
    return true;
}

/** phRopeVertex::BeginIterations (phRope_2238_wrh) @ 0x82342238 | size: 0x108 — returns the next vertex */
int32_t phRopeVertex::BeginIterations(const phVec4* gravity, float drag, float /* unused */) {
    m_totalForce = phAddScaled(m_outsideForce, *gravity, m_mass);
    m_totalForce = phSubtractScaled(m_totalForce, m_velocity, drag);
    m_force = kZero;
    if (m_isHeld) {
        m_holdVelocityPerIteration = m_holdVelocity * kPerIteration;
        m_holdMovePerIteration = m_holdMove * kPerIteration;
    } else if (m_isInContact) {
        m_contactSpeedPerIteration = m_contactSpeed * kPerIteration;
        m_contactDepthPerIteration = m_contactDepth * kPerIteration;
    }
    return m_next;
}

/**
 * phRopeVertex::Predict (phRope_2340_wrh) @ 0x82342340 | size: 0x33C
 *
 * First half of an iteration: takes in the force of the last one and halves
 * the resulting change. Returns the next vertex.
 */
int32_t phRopeVertex::Predict(float timeStep, float drag) {
    m_totalForce = m_totalForce + m_force;
    m_velocityChange = m_totalForce * m_invMass * timeStep;
    Constrain(*this, &m_velocityChange, m_holdVelocityPerIteration, m_contactSpeedPerIteration);
    m_move = (m_velocityChange + m_velocity) * timeStep;
    Constrain(*this, &m_move, m_holdMovePerIteration, m_contactDepthPerIteration);

    m_velocityChange = m_velocityChange * 0.5f;
    m_move = m_move * 0.5f;
    m_force = m_velocityChange * -drag;
    return m_next;
}

/** phRopeVertex::Advance (phRope_2680_wrh) @ 0x82342680 | size: 0x3B4 — second half: moves the vertex */
int32_t phRopeVertex::Advance(float timeStep, float drag) {
    m_velocityChange = (m_totalForce + m_force) * m_invMass * timeStep;
    Constrain(*this, &m_velocityChange, m_holdVelocityPerIteration, m_contactSpeedPerIteration);
    m_velocity = m_velocity + m_velocityChange;
    m_move = m_velocity * timeStep;
    Constrain(*this, &m_move, m_holdMovePerIteration, m_contactDepthPerIteration);

    const float distanceSq = phDot3(m_move, m_move);
    if (distanceSq > 0.0025000002f) {  // @ 0x82079F70, the square of kMaxMove
        m_move = m_move * (kMaxMove / phLengthFromSquare(distanceSq));
    }
    m_position = m_position + m_move;
    m_force = m_velocityChange * -drag;
    return m_next;
}

// ── Rope ────────────────────────────────────────────────────────────────────

/** Pulls the ends of edges together that are still too long. */
void phRope::ShortenEdges() {
    int32_t index = 0;
    do {
        const phRopeEdge& edge = m_pEdges[index];
        phRopeVertex& a = m_pVertices[edge.m_vertex[0]];
        phRopeVertex& b = m_pVertices[edge.m_vertex[1]];
        const phVec4 difference = b.m_position - a.m_position;
        const float distance = sqrtf(phDot3(difference, difference));
        const phVec4 direction = phDivide3(difference, distance);
        const float stretch = distance - edge.m_length;
        if (stretch > kMaxStretch) {
            float shareA = 0.5f;
            float shareB = 0.5f;
            if (a.m_isHeld) {
                shareA = 0.0f;
                shareB = 1.0f;
            } else if (b.m_isHeld) {
                shareA = 1.0f;
                shareB = 0.0f;
            }
            a.m_position = phAddScaled(a.m_position, direction, shareA * stretch);
            b.m_position = phAddScaled(b.m_position, direction, -(shareB * stretch));
            LimitSpeed(&a.m_velocity);
            LimitSpeed(&b.m_velocity);
            StopChanges(&a);
            StopChanges(&b);
        }
        index = edge.m_next;
    } while (index != -1);
}

/** Prepares the vertices for the next step. Returns whether one of them moved. */
bool phRope::FinishStep(int32_t* vertexCount) {
    const float sleepDistanceSq = m_sleepDistance * m_sleepDistance;
    const float sleepSpeedSq = m_sleepSpeed * m_sleepSpeed;
    bool moved = false;
    int32_t count = 0;
    int32_t index = 0;
    do {
        phRopeVertex& vertex = m_pVertices[index];
        count++;
        const phVec4 move = vertex.m_position - vertex.m_lastPosition;
        const phVec4 change = vertex.m_velocity - vertex.m_lastVelocity;
        if (phDot3(move, move) > sleepDistanceSq || phDot3(change, change) > sleepSpeedSq) {
            moved = true;
        }

        vertex.m_outsideForce = vertex.m_totalForce;
        vertex.m_totalForce = kZero;
        vertex.m_reservedAfterTotalForce = kZero;
        vertex.m_isHeld = 0;
        if (vertex.m_isInContact) {
            const float outwardSpeed = phDot3(vertex.m_velocity, vertex.m_normal);
            vertex.m_velocity = phAddScaled(vertex.m_velocity, vertex.m_normal, vertex.m_surfaceSpeed - outwardSpeed);
            vertex.m_isInContact = 0;
        }
        index = vertex.m_next;
    } while (index != -1);
    *vertexCount = count;
    return moved;
}

/** phRope slot 5, Update (phRope_vfn_5) @ 0x823435D8 | size: 0x151C */
void phRope::Update(float timeStep) {
    if (m_isAsleep) {
        return;
    }

    const phVec4* gravity = reinterpret_cast<const phVec4*>(g_gravity);
    int32_t index = 0;
    do {
        phRopeVertex& vertex = m_pVertices[index];
        vertex.m_lastPosition = vertex.m_position;
        vertex.m_lastVelocity = vertex.m_velocity;
        vertex.m_outsideForce = vertex.m_totalForce;
        vertex.m_totalForce = kZero;
        if (vertex.m_isPinned) {
            vertex.HoldAt(&vertex.m_restPosition, &kZero);
        }
        index = vertex.m_next;
    } while (index != -1);

    int32_t edgeCount = 0;
    index = 0;
    do {
        edgeCount++;
        index = m_pEdges[index].m_next;
    } while (index != -1);

    const float iterationTime = timeStep * kPerIteration;
    const phRopeSprings springs(edgeCount);

    for (int32_t pass = 0; pass < kPasses; pass++) {
        index = 0;
        do {
            index = m_pVertices[index].BeginIterations(gravity, m_drag, kPerIteration);
        } while (index != -1);

        int32_t spring = 0;
        index = 0;
        do {
            const phRopeEdge& edge = m_pEdges[index];
            PrepareSpring(*this, edge, springs, spring++);
            index = edge.m_next;
        } while (index != -1);

        for (int32_t iteration = 0; iteration < kIterations; iteration++) {
            index = 0;
            do {
                index = m_pVertices[index].Predict(iterationTime, m_drag);
            } while (index != -1);
            ApplySprings(*this, springs);

            index = 0;
            do {
                index = m_pVertices[index].Advance(iterationTime, m_drag);
            } while (index != -1);
            ApplySprings(*this, springs);
        }

        for (int32_t shortenPass = 0; shortenPass < kShortenPasses; shortenPass++) {
            ShortenEdges();
        }
    }

    int32_t vertexCount;
    m_isAsleep = !FinishStep(&vertexCount);
    UpdateBound(vertexCount);
    UpdateMatrices();
    static_cast<phSimulator*>(g_phSimulatorPtr)->TestInactive(m_pInst->m_levelIndex);
}

}  // namespace rage
