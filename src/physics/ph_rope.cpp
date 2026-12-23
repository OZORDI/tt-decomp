/**
 * ph_rope.cpp — construction of a rope from a composite bound of capsules, its
 * contacts and constraints, and the way back from the vertices to the bound.
 * The simulation itself is in ph_rope_solver.cpp.
 */

#include "ph_rope.hpp"
#include "ph_contact_groups.hpp"
#include "ph_field_access.hpp"
#include "ph_heap.hpp"
#include "ph_level.hpp"
#include "ph_shapes.hpp"
#include "ph_world.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);

void phMatrix33_TurnTowards(phMat44* matrix, const phVec4* from, const phVec4* to);  // @ 0x820FE860

extern void* g_phSimulatorPtr;  // @ 0x825F5BD0
extern void* lbl_826065E4;      // @ 0x826065E4, the physics level

namespace rage {
namespace {

constexpr uint32_t kRopeVtable = 0x820650B0;
constexpr uint32_t kBehaviorVtable = 0x82065080;
constexpr int32_t  kMaxParts = 128;            // room for part numbers in Init
constexpr float    kContactSlack = 0.001f;     // depth that a contact may keep
constexpr float    kMinEdgeLengthSq = 1e-06f;
constexpr float    kMinEdgeLength = 0.01f;

const phVec4 kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const phVec4 kUp = {0.0f, 1.0f, 0.0f, 0.0f};

const phMat44& InstanceMatrix(const void* instance) {
    return FieldAt<phMat44>(instance, 0x10);
}

void* InstanceBound(const void* instance) {
    return PointerAt(PointerAt(instance, 0x04), 0x0C);
}

/** Velocity of an instance at a point; its collider, if it has one, knows better. */
void GetVelocityAt(void* instance, void* collider, const phVec4* position, int32_t part, phVec4* out) {
    if (collider != nullptr) {
        phGuestVCall<18, void, const phVec4*, phVec4*, int32_t>(collider, position, out, part);
    } else {
        phGuestVCall<6, void, const phVec4*, phVec4*, int32_t>(instance, position, out, part);
    }
}

/** Index of the smallest component. */
int SmallestAxis(const phVec4& v) {
    const float x = fabsf(v.x);
    const float y = fabsf(v.y);
    const float z = fabsf(v.z);
    if (!(x <= y)) {
        return y <= z ? 1 : 2;
    }
    return x <= z ? 0 : 2;
}

void ClearEdge(phRopeEdge* edge, int32_t next) {
    edge->m_restVertex[0] = -1;
    edge->m_restVertex[1] = -1;
    edge->m_restPrevious = -1;
    edge->m_restNext = next;
    edge->m_part = -1;
    edge->m_vertex[0] = -1;
    edge->m_vertex[1] = -1;
    edge->m_previous = -1;
    edge->m_next = next;
}

void InitVertex(phRopeVertex* vertex, int32_t next) {
    vertex->m_restNext = next;
    vertex->m_next = next;
    vertex->m_isHeld = 0;
    vertex->m_isInContact = 0;
    vertex->m_isPinned = 0;
}

}  // namespace

const phBoundCompositeLayout* phRopeLayout::Bound() const {
    return phLayout<phBoundCompositeLayout>(static_cast<const void*>(InstanceBound(phGuestPtr(m_pInstance))));
}

phBoundCapsuleLayout* phRopeLayout::Capsule(int32_t part) const {
    return phGuestPtr<phBoundCapsuleLayout>(phGuestPtr<const uint32_t>(Bound()->m_pChildren)[part]);
}

// ── Construction ────────────────────────────────────────────────────────────

/** phRope destructor (rage_2A88) @ 0x82342A88 | size: 0x60. The base vtable is left installed. */
void phRopeLayout::Destruct() {
    m_pVtable = kRopeVtable;
    rage_free(phGuestPtr(m_pOwnLastMatrices));
    rage_free(phGuestPtr(m_pOwnMatrices));
    rage_free(phGuestPtr(m_pVertices));
    rage_free(phGuestPtr(m_pEdges));
    m_pVtable = kBehaviorVtable;
}

/** phRope slot 0 @ 0x82342A38 | size: 0x50 */
phRopeLayout* phRopeLayout::ScalarDestructor(uint32_t flags) {
    Destruct();
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/**
 * phRope::Init (cmOperatorCtor_2AE8_w) @ 0x82342AE8 | size: 0x8B4
 *
 * Gives the instance's bound a chain of vertices: one at the +y end of the
 * first capsule and one at the -y end of each. m_edgeCount and m_vertexCount
 * are set before, as are the own matrices for the case that `matrices` is
 * null. The original takes the density and more constants after it, but uses
 * its own.
 */
void phRopeLayout::Init(void* instance, uint32_t matrices, uint32_t lastMatrices, float /* density */) {
    m_pInstance = AddressOf(instance);
    phBoundCompositeLayout* bound = phLayout<phBoundCompositeLayout>(InstanceBound(instance));
    m_instanceOffset = InstanceMatrix(instance).row[3];
    m_pMatrices = matrices != 0 ? matrices : m_pOwnMatrices;
    m_pLastMatrices = matrices != 0 ? lastMatrices : m_pOwnLastMatrices;

    m_pEdges = phHeap_Allocate(phHeap_ArraySize(m_edgeCount, sizeof(phRopeEdge)));
    m_pVertices = phHeap_Allocate(phHeap_ArraySize(m_vertexCount, sizeof(phRopeVertex)));
    m_pEdgeOfPart = phHeap_Allocate(phHeap_ArraySize(m_edgeCount, sizeof(int32_t)));

    m_unkB0 = 64.0f;
    m_damping = 4.0f;
    m_drag = 0.07f;
    m_unkB8 = 0.0f;
    m_stiffness = 6000.0f;

    int32_t parts[kMaxParts];
    int32_t usedCount = 0;
    int32_t* edgeOfPart = phGuestPtr<int32_t>(m_pEdgeOfPart);
    for (int32_t part = 0; part < bound->m_childCount; part++) {
        if (phGuestPtr<const uint32_t>(bound->m_pChildren)[part] != 0) {
            parts[usedCount] = part;
            edgeOfPart[part] = usedCount++;
        } else {
            edgeOfPart[part] = -1;
        }
    }

    phRopeEdge* edges = Edges();
    phRopeVertex* vertices = Vertices();
    for (int32_t i = 0; i < usedCount; i++) {
        phRopeEdge& edge = edges[i];
        edge.m_restVertex[0] = i;
        edge.m_restVertex[1] = i + 1;
        edge.m_restPrevious = i - 1;
        edge.m_restNext = i < usedCount - 1 ? i + 1 : -1;
        edge.m_part = parts[i];
        edge.m_vertex[0] = i;
        edge.m_vertex[1] = i + 1;
        edge.m_previous = i - 1;
        edge.m_next = edge.m_restNext;
        InitVertex(&vertices[i], i + 1);
    }
    InitVertex(&vertices[usedCount], -1);

    // The rest goes into the lists of unused edges and vertices. If there is no
    // rest, the original writes one entry behind the array, and it puts just
    // one vertex into its list.
    int32_t freeEdge = usedCount;
    m_restFreeEdge = freeEdge;
    m_freeEdge = freeEdge;
    for (; freeEdge < m_edgeCount - 1; freeEdge++) {
        ClearEdge(&edges[freeEdge], freeEdge + 1);
    }
    ClearEdge(&edges[freeEdge], -1);
    m_restFreeVertex = usedCount + 1;
    m_freeVertex = usedCount + 1;
    InitVertex(&vertices[usedCount + 1], -1);

    // Rest positions: the ends of the capsules.
    const phMat44& instanceMatrix = InstanceMatrix(instance);
    const phMat44* childMatrices = phGuestPtr<const phMat44>(bound->m_pChildMatrices);
    int32_t index = 0;
    int32_t last;
    do {
        const phRopeEdge& edge = edges[index];
        const phMat44& matrix = childMatrices[edge.m_part];
        const phVec4 top = matrix.row[1] * (Capsule(edge.m_part)->m_length.x * 0.5f) + matrix.row[3];
        vertices[edge.m_vertex[0]].m_restPosition = phTransformPoint(instanceMatrix, top);
        last = index;
        index = edge.m_next;
    } while (index != -1);
    {
        const phRopeEdge& edge = edges[last];
        const phMat44& matrix = childMatrices[edge.m_part];
        const phVec4 bottom = matrix.row[3] - matrix.row[1] * (Capsule(edge.m_part)->m_length.x * 0.5f);
        vertices[edge.m_vertex[1]].m_restPosition = phTransformPoint(instanceMatrix, bottom);
    }

    bound->m_pChildMatrices = m_pMatrices;
    bound->m_pLastChildMatrices = m_pLastMatrices;

    // A direction across each edge that turns as little as possible from edge to edge.
    phVec4 difference = vertices[vertices[0].m_next].m_restPosition - vertices[0].m_restPosition;
    phVec4 axis = kZero;
    (&axis.x)[SmallestAxis(difference)] = 1.0f;
    phVec4 side = phNormalize3(phCross3(difference, axis));
    edges[0].m_restLength = sqrtf(phDot3(difference, difference));
    edges[0].m_restSide = side;
    for (index = edges[0].m_next; index != -1; index = edges[index].m_next) {
        phRopeEdge& edge = edges[index];
        difference = vertices[edge.m_vertex[1]].m_restPosition - vertices[edge.m_vertex[0]].m_restPosition;
        side = phNormalize3(phCross3(phCross3(difference, side), difference));
        edge.m_restSide = side;
        edge.m_restLength = sqrtf(phDot3(difference, difference));
    }

    // Each vertex gets half the mass of the edges around it.
    m_density = 0.4f;
    float previousHalf = 0.0f;
    index = 0;
    do {
        const phRopeEdge& edge = edges[index];
        const float half = edge.m_restLength * 0.5f;
        phRopeVertex& vertex = vertices[edge.m_vertex[0]];
        vertex.m_restMass = (half + previousHalf) * m_density;
        vertex.m_totalForce = kZero;
        vertex.m_unk0D0 = kZero;
        previousHalf = half;
        last = index;
        index = edge.m_next;
    } while (index != -1);
    phRopeVertex& end = vertices[edges[last].m_vertex[1]];
    end.m_restMass = m_density * previousHalf;
    end.m_totalForce = kZero;
    end.m_unk0D0 = kZero;

    phGuestVCall<1>(this);  // Reset
}

/** phRope slot 1, Reset (phRope_vfn_1) @ 0x823433A0 | size: 0x238 — back to the state after Init */
void phRopeLayout::Reset() {
    for (int32_t i = 0; i < m_vertexCount; i++) {
        phRopeVertex& vertex = Vertices()[i];
        vertex.m_velocity = kZero;
        vertex.m_totalForce = kZero;
        vertex.m_unk0D0 = kZero;
        vertex.m_outsideForce = kZero;
        vertex.m_position = vertex.m_restPosition;
        vertex.m_force = kZero;
        vertex.m_velocityChange = kZero;
        vertex.m_move = kZero;
        vertex.m_isHeld = 0;
        vertex.m_isInContact = 0;
        vertex.m_mass = vertex.m_restMass;
        vertex.m_invMass = 1.0f / vertex.m_restMass;
        vertex.m_lastPosition = vertex.m_position;
        vertex.m_lastVelocity = vertex.m_velocity;
    }
    for (int32_t i = 0; i < m_edgeCount; i++) {
        phRopeEdge& edge = Edges()[i];
        edge.m_side = edge.m_restSide;
        edge.m_unk20 = 0.0f;
        edge.m_unk24 = 0.0f;
        edge.m_length = edge.m_restLength;
        edge.m_unk28 = edge.m_restLength;
        edge.m_vertex[0] = edge.m_restVertex[0];
        edge.m_vertex[1] = edge.m_restVertex[1];
        edge.m_previous = edge.m_restPrevious;
        edge.m_next = edge.m_restNext;
    }
    m_freeEdge = m_restFreeEdge;
    m_freeVertex = m_restFreeVertex;

    const phMat44* childMatrices = phGuestPtr<const phMat44>(Bound()->m_pChildMatrices);
    int32_t index = 0;
    do {
        const phRopeEdge& edge = Edges()[index];
        phGuestPtr<phMat44>(m_pMatrices)[edge.m_part] = childMatrices[edge.m_part];
        phGuestPtr<phMat44>(m_pLastMatrices)[edge.m_part] = childMatrices[edge.m_part];
        index = edge.m_next;
    } while (index != -1);
    m_isAsleep = 0;
}

/** phRope slot 3 (phRope_vfn_3) @ 0x82342060 | size: 0x8 */
bool phRopeLayout::IsAsleep() const {
    return m_isAsleep;
}

/** phRope::RemoveEdge (phArticulatedCollider_53C0_2hr) @ 0x823453C0 | size: 0xE0 — with its second vertex */
void phRopeLayout::RemoveEdge(int32_t index) {
    phRopeEdge* edges = Edges();
    phRopeVertex* vertices = Vertices();
    phRopeEdge& edge = edges[index];
    int32_t followingVertex = -1;
    if (edge.m_next != -1) {
        phRopeEdge& next = edges[edge.m_next];
        next.m_previous = edge.m_previous;
        followingVertex = next.m_vertex[1];
        next.m_vertex[0] = edge.m_vertex[0];
    }
    if (edge.m_previous != -1) {
        edges[edge.m_previous].m_next = edge.m_next;
    }

    vertices[edge.m_vertex[0]].m_next = followingVertex;
    vertices[edge.m_vertex[1]].m_next = m_freeVertex;
    m_freeVertex = edge.m_vertex[1];
    phGuestPtr<int32_t>(m_pEdgeOfPart)[edge.m_part] = -1;
    ClearEdge(&edge, m_freeEdge);
    m_freeEdge = index;
}

// ── From the vertices to the bound ──────────────────────────────────────────

/** phRope::UpdateMatrices (phBoundCapsule_4EA8_g) @ 0x82344EA8 | size: 0x2C4 — puts each capsule around its edge */
void phRopeLayout::UpdateMatrices() {
    const phMat44& instanceMatrix = InstanceMatrix(phGuestPtr(m_pInstance));
    phVec4 start = Vertices()[0].m_position;
    int32_t index = 0;
    do {
        const phRopeEdge& edge = Edges()[index];
        const phVec4 end = Vertices()[edge.m_vertex[1]].m_position;
        const phVec4 difference = end - start;
        const phVec4 middle = difference * 0.5f + start;
        alignas(16) phVec4 up = phUnrotate(instanceMatrix, difference);
        const float lengthSq = phDot3(up, up);
        float length;
        if (lengthSq > kMinEdgeLengthSq) {
            length = sqrtf(lengthSq);
            up = phScale3(up, 1.0f / -length);
        } else {
            nop_8240E6D0("A rope edge has nearly zero length.");
            length = kMinEdgeLength;
            up = kUp;
        }

        phMat44& partMatrix = phGuestPtr<phMat44>(m_pMatrices)[edge.m_part];
        alignas(16) phMat44 matrix;
        matrix.row[0] = partMatrix.row[0];
        matrix.row[1] = partMatrix.row[1];
        matrix.row[2] = partMatrix.row[2];
        matrix.row[3] = phUnrotate(instanceMatrix, middle - instanceMatrix.row[3]);
        matrix.row[3].w = matrix.row[3].y;  // as the vector code leaves it
        phMatrix33_TurnTowards(&matrix, &partMatrix.row[1], &up);
        phGuestPtr<phMat44>(m_pLastMatrices)[edge.m_part] = partMatrix;
        partMatrix = matrix;

        phBoundCapsuleLayout* capsule = Capsule(edge.m_part);
        reinterpret_cast<phBoundCapsule*>(capsule)->InitializeCapsule(capsule->m_radius.x, length);
        start = end;
        index = edge.m_next;
    } while (index != -1);
}

/**
 * phRope::UpdateBound (phBoundCapsule_5170_g) @ 0x82345170 | size: 0x250
 *
 * Moves the instance with the first vertex and gives its bound a sphere around
 * the vertex in the middle.
 */
void phRopeLayout::UpdateBound(int32_t vertexCount) {
    void* instance = phGuestPtr(m_pInstance);
    phMat44& instanceMatrix = FieldAt<phMat44>(instance, 0x10);
    phGuestVCall<3, void, const phMat44*>(instance, &instanceMatrix);

    const phRopeVertex* vertices = Vertices();
    instanceMatrix.row[3] = m_instanceOffset + vertices[0].m_position - vertices[0].m_restPosition;

    int32_t middle = 0;
    for (int32_t i = vertexCount >> 1; i > 0; i--) {
        middle = vertices[middle].m_next;
    }
    const phVec4 centre = vertices[middle].m_position;

    // Not a true bound: the square of the distance is added to the radius of the capsule.
    const phVec4 toStart = centre - vertices[0].m_position;
    float reachSq = Capsule(Edges()[0].m_part)->m_radius.x + phDot3(toStart, toStart);
    float totalLength = 0.0f;
    int32_t index = 0;
    do {
        const phRopeEdge& edge = Edges()[index];
        totalLength = edge.m_length + totalLength;
        const phVec4 toVertex = centre - vertices[edge.m_vertex[1]].m_position;
        const float edgeReachSq = Capsule(edge.m_part)->m_radius.x + phDot3(toVertex, toVertex);
        reachSq = phSelect(reachSq - edgeReachSq, reachSq, edgeReachSq);
        index = edge.m_next;
    } while (index != -1);

    alignas(16) phVec4 localCentre = phUnrotate(instanceMatrix, centre - instanceMatrix.row[3]);
    localCentre.w = localCentre.y;  // as the vector code leaves it
    const float reach = sqrtf(reachSq);
    phBoundLayout* bound = phLayout<phBoundLayout>(InstanceBound(instance));
    const float previousRadius = bound->m_radiusAboutCentroid;
    const float radius = phSelect(reach - totalLength, totalLength, reach);
    bound->m_radiusAboutCentroid = radius;
    phGuestVCall<6, void, const phVec4*>(bound, &localCentre);  // set centroid offset

    phLevelNew* level = static_cast<phLevelNew*>(lbl_826065E4);
    const uint32_t levelIndex = FieldAt<uint16_t>(instance, 0x08);
    if (previousRadius == radius) {
        phGuestVCall<11, void, uint32_t>(level, levelIndex);  // UpdateLocation
    } else {
        level->UpdateRadius(levelIndex, previousRadius);
    }
}

// ── Contacts, constraints and forces ────────────────────────────────────────

/** Vertex of an edge that is nearer to a position; the second one if both are equally near. */
int32_t phRopeLayout::NearerVertex(const phRopeEdge& edge, const phVec4& position, float* distanceSq) const {
    const phVec4 toFirst = Vertices()[edge.m_vertex[0]].m_position - position;
    const phVec4 toSecond = Vertices()[edge.m_vertex[1]].m_position - position;
    const float firstSq = phDot3(toFirst, toFirst);
    const float secondSq = phDot3(toSecond, toSecond);
    const bool isFirst = firstSq < secondSq;
    *distanceSq = isFirst ? firstSq : secondSq;
    return edge.m_vertex[isFirst ? 0 : 1];
}

bool phRopeLayout::IgnoresPart(int32_t ignored, int32_t part) const {
    for (int32_t i = 0; i < m_ignoredPartCount[ignored]; i++) {
        if (m_ignoredParts[ignored][i] == part) {
            return true;
        }
    }
    return false;
}

/**
 * phRope slot 6 (phRope_vfn_6) @ 0x823454A0 | size: 0x44C
 *
 * Turns the impacts of a pair into contacts of the vertices and empties the
 * list. Leaves it alone and returns true if the other behaviour wants it.
 */
bool phRopeLayout::AddImpacts(phImpactListLayout* impacts, void* otherBehavior) {
    if (otherBehavior != nullptr && phGuestVCall<9, bool>(otherBehavior)) {
        return true;
    }

    const phImpactLayout& lastImpact = impacts->m_impacts[impacts->m_count - 1];
    const uint32_t objectA = impacts->m_pInstance[0] != 0 ? impacts->m_pInstance[0] : lastImpact.m_pInstance[0];
    const int own = m_pInstance == objectA ? 0 : 1;
    const int other = 1 - own;
    const uint32_t otherAddress =
        own != 0 ? objectA : (impacts->m_pInstance[1] != 0 ? impacts->m_pInstance[1] : lastImpact.m_pInstance[1]);
    void* otherInstance = phGuestPtr(otherAddress);

    int32_t ignored = -1;
    for (int32_t i = 0; i < m_ignoredCount; i++) {
        if (m_pIgnored[i] == otherAddress) {
            if (m_ignoredPartCount[i] == -1) {
                impacts->m_count = 0;
                return false;
            }
            ignored = i;
            break;
        }
    }

    const phBoundCompositeLayout* bound = Bound();
    void* firstBound = own == 0 ? InstanceBound(phGuestPtr(m_pInstance)) : InstanceBound(otherInstance);
    phGuestVCall<27, void, phImpactListLayout*>(firstBound, impacts);  // fills the list

    const int32_t count = impacts->m_count;
    for (int32_t i = 0; i < count; i++) {
        const phImpactLayout& impact = impacts->m_impacts[i];
        const int32_t part = impact.m_part[own];
        if (ignored != -1 && IgnoresPart(ignored, part)) {
            continue;
        }

        alignas(16) phVec4 normal = own == 0 ? impact.m_normal : kZero - impact.m_normal;
        alignas(16) phVec4 velocity;
        GetVelocityAt(otherInstance, phGuestPtr(phImpactList_GetCollider(impacts, otherAddress)),
                      &impact.m_position[other], impact.m_part[other], &velocity);

        const float capsuleRadius = phGuestPtr<const phBoundCapsuleLayout>(
            phGuestPtr<const uint32_t>(bound->m_pChildren)[part])->m_radius.x;
        const phVec4 onAxis = normal * capsuleRadius + impact.m_position[own];
        float distanceSq;
        const int32_t vertexIndex =
            NearerVertex(Edges()[phGuestPtr<const int32_t>(m_pEdgeOfPart)[part]], onAxis, &distanceSq);
        if (vertexIndex == -1) {
            continue;
        }

        phRopeVertex& vertex = Vertices()[vertexIndex];
        const float depth = impact.m_depth - kContactSlack;
        if (vertex.AddContact(&normal, phSelect(-depth, 0.0f, depth), &velocity) && m_isAsleep) {
            m_isAsleep = vertex.m_contactDepth <= m_sleepDistance && vertex.m_contactSpeed <= m_sleepSpeed;
        }
    }
    impacts->m_count = 0;
    return false;
}

bool phRopeLayout::IsHoldSmall(const phRopeVertex& vertex) const {
    return phDot3(vertex.m_holdMove, vertex.m_holdMove) <= m_sleepDistance * m_sleepDistance &&
           phDot3(vertex.m_holdVelocity, vertex.m_holdVelocity) <= m_sleepSpeed * m_sleepSpeed;
}

/**
 * phRope slot 8 (phRope_vfn_8) @ 0x82344AF8 | size: 0x3B0
 *
 * Keeps a vertex within the length of a point constraint. The vertex is chosen
 * once, near the constrained point. Always returns false.
 */
bool phRopeLayout::SolveConstraint(phPointConstraint* constraint, float invTimeStep) {
    phPointConstraint& c = *constraint;
    alignas(16) phVec4 target;
    int32_t ownPart;
    int32_t otherPart;
    void* otherInstance;
    if (m_pInstance == c.m_pInst[0]) {
        ownPart = c.m_part[0];
        if (c.m_pInst[1] != 0) {
            c.GetWorldPoint(&c.m_target, phGuestPtr(c.m_pInst[1]), c.m_part[1], &target);
        } else {
            target = c.m_target;
        }
        otherInstance = phGuestPtr(c.m_pInst[1]);
        otherPart = c.m_part[1];
    } else {
        ownPart = c.m_part[1];
        c.GetWorldPoint(&c.m_localPoint, phGuestPtr(c.m_pInst[0]), c.m_part[0], &target);
        otherInstance = phGuestPtr(c.m_pInst[0]);
        otherPart = c.m_part[0];
    }

    if (c.m_ropeVertex == -1) {
        alignas(16) phVec4 ownPoint;
        if (m_pInstance == c.m_pInst[0]) {
            c.GetWorldPoint(&c.m_localPoint, phGuestPtr(c.m_pInst[0]), c.m_part[0], &ownPoint);
        } else if (c.m_pInst[1] != 0) {
            c.GetWorldPoint(&c.m_target, phGuestPtr(c.m_pInst[1]), c.m_part[1], &ownPoint);
        } else {
            ownPoint = c.m_target;
        }
        float distanceSq;
        c.m_ropeVertex =
            NearerVertex(Edges()[phGuestPtr<const int32_t>(m_pEdgeOfPart)[ownPart]], ownPoint, &distanceSq);
        c.m_length = sqrtf(distanceSq) + c.m_length;
    }

    phRopeVertex& vertex = Vertices()[c.m_ropeVertex];
    const phVec4 toVertex = vertex.m_position - target;
    const float distanceSq = phDot3(toVertex, toVertex);
    const float lengthSq = c.m_length * c.m_length;
    if (!(distanceSq > lengthSq)) {
        return false;
    }
    target = target + toVertex * sqrtf(lengthSq / distanceSq);

    alignas(16) phVec4 velocity;
    if (otherInstance != nullptr) {
        phLevelNew* level = phGuestPtr<phLevelNew>(static_cast<phSimulator*>(g_phSimulatorPtr)->m_pLevel);
        const uint16_t levelIndex = FieldAt<uint16_t>(otherInstance, 0x08);
        void* collider = nullptr;
        if (phLevel_GetState(level, levelIndex) == PH_LEVEL_ACTIVE) {
            collider = phGuestVCall<4, void*, uint32_t>(level, levelIndex);
        }
        GetVelocityAt(otherInstance, collider, &target, otherPart, &velocity);
    } else {
        velocity = (c.m_target - c.m_lastTarget) * invTimeStep;
    }

    // The original computes the velocity, but passes zero.
    vertex.HoldAt(&target, &kZero);
    if (m_isAsleep) {
        m_isAsleep = IsHoldSmall(vertex);
    }
    return false;
}

/** phRope::AddForce (pongCreatureInst_58F0_wrh) @ 0x823458F0 | size: 0x158 — shares it between the ends of an edge */
void phRopeLayout::AddForce(const phVec4* force, const phVec4* position, int32_t edgeIndex) {
    const phRopeEdge& edge = Edges()[edgeIndex];
    phRopeVertex& first = Vertices()[edge.m_vertex[0]];
    phRopeVertex& second = Vertices()[edge.m_vertex[1]];
    const phVec4 toFirst = *position - first.m_position;
    const phVec4 toSecond = *position - second.m_position;
    const float distanceToFirst = sqrtf(phDot3(toFirst, toFirst));
    const float distanceToSecond = sqrtf(phDot3(toSecond, toSecond));
    const float scale = 1.0f / (distanceToSecond + distanceToFirst);
    first.m_totalForce = first.m_totalForce + *force * (distanceToSecond * scale);
    second.m_totalForce = second.m_totalForce + *force * (distanceToFirst * scale);
}

}  // namespace rage
