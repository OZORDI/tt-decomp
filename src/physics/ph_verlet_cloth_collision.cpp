/**
 * ph_verlet_cloth_collision.cpp — phVerletCloth: contact with bounds.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original tests many vertices at once with vector instructions; its loops
 * run on to the next multiple of 8 or 32, which the index lists are padded for.
 */

#include "ph_verlet_cloth.hpp"

#include "ph_collider_math.hpp"
#include "ph_field_access.hpp"
#include "ph_inst.hpp"
#include "rage/math/scaled_sum.hpp"

namespace rage {

const float kMinLineDeterminant = FLT_EPSILON;  // @ 0x8262F650, a copy of 0x825C46E0

namespace {

const phVec4   kZero = {0.0f, 0.0f, 0.0f, 0.0f};
const phVec4   kOnes = {1.0f, 1.0f, 1.0f, 0.0f};  // @ 0x825CB7C0
const uint8_t  PH_BOUND_MORPH_GEOMETRY = 0x0C;    // handled like PH_BOUND_GEOMETRY
const uint8_t  PH_BOUND_TAPERED_CAPSULE = 0x0D;
const uint16_t kNoPolygon = 0xFFFF;
const int      kMaxPolygonSteps = 8;
const float    kMaxGeometryDepth = -0.05f;        // @ 0x8202C4E0
const float    kMinPushDistance = 1e-6f;          // @ 0x825D0930

int RoundUp(int value, int multiple) {
    return (value + multiple - 1) & -multiple;
}

float Max0(float value) {
    return value > 0.0f ? value : 0.0f;
}

phVec4 Max0(const phVec4& value) {
    return {Max0(value.x), Max0(value.y), Max0(value.z), Max0(value.w)};
}

/** phToLocal as CollideOnPathWithBound has it inline: the fourth float repeats y instead of x. Nothing uses it. */
phVec4 PathPointToLocal(const phMat44& matrix, const phVec4& v) {
    phVec4 local = phToLocal(matrix, v);
    local.w = local.y;
    return local;
}

phBound* BoundOf(const void* instance) {
    return static_cast<const phInst*>(instance)->Bound();
}

/**
 * lvlTable_7D28_2h @ 0x82337D28 | size: 0x860
 *
 * Copies the indices of the vertices nearer to the center than the radius, and
 * returns how many. `count` is a multiple of 32, and `out` needs room for all.
 */
int CollectInSphere(int count, const phVec4* positions, const int32_t* indices, int32_t* out,
                    const phVec4& radiusSq, const phVec4& center) {
    int found = 0;
    for (int i = 0; i < count; i++) {
        const phVec4 difference = positions[indices[i]] - center;
        out[found] = indices[i];
        found += radiusSq.x > phDot3(difference, difference);
    }
    return found;
}

/** The padding of a list repeats its first index, which must not be handled again. */
bool IsPadding(const int32_t* indices, int position, int32_t index) {
    return position > 0 && index == indices[0];
}

/** Edge of the triangle that the point (relative to its first vertex) is farthest outside of, or -1. */
int FindCrossedEdge(const phPolygonLayout& polygon, const phVec4* vertices, const phVec4& point) {
    const phVec4 normal = {polygon.m_normal[0], polygon.m_normal[1], polygon.m_normal[2], 0.0f};
    const phVec4& v0 = vertices[polygon.m_vertex[0]];
    const phVec4& v1 = vertices[polygon.m_vertex[1]];
    const phVec4& v2 = vertices[polygon.m_vertex[2]];
    const float outside0 = phDot3(normal, phCross3(point, v1 - v0));
    const float outside1 = phDot3(normal, phCross3(point - (v1 - v0), v2 - v1));
    const float outside2 = 0.0f - phDot3(normal, phCross3(point, v2 - v0));
    if (!(outside0 > 0.0f || outside1 > 0.0f || outside2 > 0.0f)) {
        return -1;
    }
    if (outside0 > outside1) {
        return outside0 > outside2 ? 0 : 2;
    }
    return outside1 > outside2 ? 1 : 2;
}

} // namespace

/**
 * phVerletCloth::PushVertex (lvlTable_7008_2h) @ 0x82337008 | size: 0x174
 *
 * Moves a vertex by `depth`, and with friction also back along the surface,
 * relative to the movement of the part that is in contact.
 */
void phVerletCloth::PushVertex(phVec4* position, int hasFriction, const phVec4& direction, const phVec4& depth,
                               const phVec4& last) {
    *position = rage::AddScaled(*position, direction, depth);
    if (static_cast<uint16_t>(hasFriction) != 1) {
        return;
    }
    const phVec4 pushed = *position;
    const phMat44& motion =
        phGuestPtr<const phMat44>(m_pPartMotions)[phGuestPtr<const int32_t>(m_pMotionOfPart)[m_currentPart]];
    const phVec4 partMovement = pushed - phTransformPoint(motion, pushed);
    const phVec4 movement = (pushed - last) - (partMovement - m_instShift);
    const float  approach = phDot3(movement, direction);
    const phVec4 sliding = movement - direction * approach;
    const float  slidingSq = phDot3(sliding, sliding);
    if (0.0f > approach) {
        const phVec4 friction = m_slowSpeedSq.x > slidingSq
                                    ? phScale(m_slowFriction, sliding)
                                    : phDivide3(phScale(m_fastFriction, sliding), phLengthFromSquare(slidingSq));
        position->x = pushed.x - friction.x;
        position->y = pushed.y - friction.y;
        position->z = pushed.z - friction.z;
    }
}

/**
 * phVerletCloth::MoveToHit (lvlTable_7180_2hr) @ 0x82337180 | size: 0x1E0
 *
 * Puts a vertex where its path met a bound, but back along the path by the
 * thickness. `position` and `path` are in the space of the bound.
 */
void phVerletCloth::MoveToHit(const phMat44* matrix, const phVec4* position, const phVec4* fraction,
                              const phSegment* path, phVec4* positions, int vertex) {
    phVec4* last = &phGuestPtr<phVec4>(m_pLastPositions)[vertex];
    const phVec4 movement = positions[vertex] - *last;
    phVec4 hit = phTransformPoint(*matrix, *position);
    hit.w = position->x;

    const phVec4 back = path->start - path->end;
    const float  thicknessFraction = m_thickness / phLengthFromSquare(phDot3(back, back));
    const float  backFraction = phSelect(thicknessFraction - fraction->x, fraction->x, thicknessFraction);
    const phVec4 shift = phToWorld(*matrix, back * backFraction);
    positions[vertex] = hit + shift;
    if (phDot3(shift, movement) < 0.0f) {
        *last = rage::AddScaled(*last, movement, kOnes - *fraction);
        positions[vertex] = rage::AddScaled(positions[vertex], movement, kZero - *fraction);
    }
}

/**
 * phVerletCloth::CollideOnPathWithBound (lvlTable_7360_h) @ 0x82337360 | size: 0x9C4
 *
 * Tests the path of each vertex, as seen from the bound, from now to where it
 * would be after the next step.
 */
void phVerletCloth::CollideOnPathWithBound(phBound* bound, const phMat44* lastMatrix, const phMat44* matrix,
                                           const phVec4* keptVelocity, const phVec4* minLengthSq) {
    phVec4* positions = phGuestPtr<phVec4>(m_pPositions);
    const phVec4* lastPositions = phGuestPtr<const phVec4>(m_pLastPositions);
    const int end = RoundUp(m_simulatedCount, 8);
    int32_t* vertices = static_cast<int32_t*>(__builtin_alloca(end * sizeof(int32_t)));
    phSegment* paths = static_cast<phSegment*>(__builtin_alloca(end * sizeof(phSegment)));

    // Paths that are long enough and whose middle is in the sphere of the bound. The original adds half the length squared
    // to the radius squared, but only in x, y and z, and it wants all four lanes to be greater: w decides, without the term.
    const float radiusSq = bound->m_radiusAboutCentroid * bound->m_radiusAboutCentroid;
    int count = 0;
    for (int group = RoundUp(m_firstFree, 8); group < end; group += 8) {
        phSegment groupPaths[8];
        for (int i = 0; i < 8; i++) {
            const phVec4& position = positions[group + i];
            const phVec4 next = rage::AddScaled(position, position - lastPositions[group + i], *keptVelocity);
            groupPaths[i].start = PathPointToLocal(*lastMatrix, position - lastMatrix->row[3]);
            groupPaths[i].end = PathPointToLocal(*matrix, next - matrix->row[3]);
        }
        for (int i = 0; i < 8; i++) {
            const phVec4 path = groupPaths[i].end - groupPaths[i].start;
            const phVec4 middle = phAddScaled(groupPaths[i].start, path, 0.5f) - bound->m_centroidOffset;
            vertices[count] = group + i;
            paths[count] = groupPaths[i];
            if (i == 0) {
                paths[count].end = groupPaths[1].end;  // so in the original, which looks like a mistake
            }
            count += phDot3(path, path) > minLengthSq->x && radiusSq > phDot3(middle, middle);
        }
    }

    int first = 0;
    while (first < count && vertices[first] < m_firstFree) {
        first++;
    }
    for (int i = first; i < count; i++) {
        alignas(16) phSegmentHit hit;
        phSegmentHit_Reset(&hit);
        if (vertices[i] < m_simulatedCount && bound->TestSegment(&paths[i], &hit, 2.0f)) {
            const phVec4 fraction = phSplat(hit.m_t);
            MoveToHit(matrix, &hit.m_position, &fraction, &paths[i], positions, vertices[i]);
        }
    }
}

/**
 * phVerletCloth::CollideWithSphere (lvlTable_8588) @ 0x82338588 | size: 0x1A8
 *
 * As the other shapes: `margin` is added to the radius for the test, and a
 * vertex is pushed until only `slack` of it is left. `part` selects the
 * vertices.
 */
void phVerletCloth::CollideWithSphere(const phBound* bound, int part, const phVec4* slack, const phVec4* margin,
                                      int hasFriction) {
    const phClothArray& list = phGuestPtr<const phClothArray>(m_verticesOfPart.m_pElements)[part];
    if (list.m_count == 0) {
        return;
    }
    phVec4* positions = phGuestPtr<phVec4>(m_pPositions);
    const phVec4* lastPositions = phGuestPtr<const phVec4>(m_pLastPositions);
    const int32_t* indices = phGuestPtr<const int32_t>(list.m_pElements);
    const int paddedCount = RoundUp(list.m_count, 32);
    int32_t* near = static_cast<int32_t*>(__builtin_alloca(paddedCount * sizeof(int32_t)));
    const phVec4 radius = phSplat(bound->m_radiusAboutCentroid) + *margin;
    const int count = CollectInSphere(paddedCount, positions, indices, near, phScale(radius, radius), bound->m_worldCentroid);
    for (int i = 0; i < count; i++) {
        const int vertex = near[i];
        if (vertex < m_firstFree || IsPadding(indices, i, vertex)) {
            continue;
        }
        const phVec4 difference = positions[vertex] - bound->m_worldCentroid;
        const phVec4 distance = phLengthsFromSquare(phDot3(difference, difference));
        const phVec4 depth = Max0(radius - distance - *slack);
        PushVertex(&positions[vertex], hasFriction, phDivide3(difference, distance.x), depth, lastPositions[vertex]);
    }
}

/** phVerletCloth::CollideWithCapsule (lvlTable_8730) @ 0x82338730 | size: 0x2B8 */
void phVerletCloth::CollideWithCapsule(const phBoundCapsule* bound, int part, const phVec4* slack,
                                       const phVec4* margin, int hasFriction) {
    const phClothArray& list = phGuestPtr<const phClothArray>(m_verticesOfPart.m_pElements)[part];
    if (list.m_count == 0) {
        return;
    }
    struct Contact {
        phVec4 m_difference;
        float  m_distanceSq;
        int    m_vertex;
    };
    phVec4* positions = phGuestPtr<phVec4>(m_pPositions);
    const phVec4* lastPositions = phGuestPtr<const phVec4>(m_pLastPositions);
    const int32_t* indices = phGuestPtr<const int32_t>(list.m_pElements);
    const int paddedCount = RoundUp(list.m_count, 32);
    int32_t* near = static_cast<int32_t*>(__builtin_alloca(paddedCount * sizeof(int32_t)));
    const float  sphereRadius = bound->m_radiusAboutCentroid + margin->x;
    const phVec4 radius = bound->m_radius + *margin;
    const int nearCount =
        CollectInSphere(paddedCount, positions, indices, near, phSplat(sphereRadius * sphereRadius),
                        bound->m_worldCentroid);

    // All distances are taken before the first vertex moves.
    Contact* contacts = static_cast<Contact*>(__builtin_alloca((nearCount + 1) * sizeof(Contact)));
    int count = 0;
    for (int i = 0; i < nearCount; i++) {
        if (IsPadding(indices, i, near[i])) {
            continue;
        }
        const phVec4& position = positions[near[i]];
        float along = phDot3(bound->m_worldAxis, position - bound->m_worldEndA);
        along = along > bound->m_length.x ? bound->m_length.x : along;
        along = 0.0f > along ? 0.0f : along;
        Contact& contact = contacts[count];
        contact.m_vertex = near[i];
        contact.m_difference = position - phAddScaled(bound->m_worldEndA, bound->m_worldAxis, along);
        contact.m_distanceSq = phDot3(contact.m_difference, contact.m_difference);
        count += radius.x * radius.x > contact.m_distanceSq;
    }
    for (int i = 0; i < count; i++) {
        const int vertex = contacts[i].m_vertex;
        if (vertex < m_firstFree) {
            continue;
        }
        const phVec4 distance = phLengthsFromSquare(contacts[i].m_distanceSq);
        const phVec4 depth = Max0(radius - distance - *slack);
        PushVertex(&positions[vertex], hasFriction, phDivide3(contacts[i].m_difference, distance.x), depth,
                   lastPositions[vertex]);
    }
}

/**
 * phVerletCloth::CollideWithTaperedCapsule (lvlTable_89E8) @ 0x823389E8 | size: 0x33C
 *
 * The margin is only added on the cone, not at the round ends, and behind end B
 * the slope of the cone is still used for the direction.
 */
void phVerletCloth::CollideWithTaperedCapsule(const phBoundTaperedCapsule* bound, int part, const phVec4* slack,
                                              const phVec4* margin, int hasFriction) {
    const phClothArray& list = phGuestPtr<const phClothArray>(m_verticesOfPart.m_pElements)[part];
    if (list.m_count == 0) {
        return;
    }
    struct Contact {
        phVec4 m_difference;
        float  m_distanceSq;
        float  m_radius;
        float  m_cosine;
        float  m_sine;
        int    m_vertex;
    };
    phVec4* positions = phGuestPtr<phVec4>(m_pPositions);
    const phVec4* lastPositions = phGuestPtr<const phVec4>(m_pLastPositions);
    const int32_t* indices = phGuestPtr<const int32_t>(list.m_pElements);
    const int paddedCount = RoundUp(list.m_count, 32);
    int32_t* near = static_cast<int32_t*>(__builtin_alloca(paddedCount * sizeof(int32_t)));
    const float sphereRadius = bound->m_radiusAboutCentroid + margin->x;
    const float sine = bound->m_taperSine.x;
    const float cosine = bound->m_taperCosine.x;
    const float radiusA = bound->m_radiusA.x + margin->x;
    const float radiusB = bound->m_radiusB.x + margin->x;
    const float coneStart = sine * radiusA;
    const float coneEnd = sine * radiusB + bound->m_length.x;
    const int nearCount =
        CollectInSphere(paddedCount, positions, indices, near, phSplat(sphereRadius * sphereRadius),
                        bound->m_worldCentroid);

    Contact* contacts = static_cast<Contact*>(__builtin_alloca((nearCount + 1) * sizeof(Contact)));
    int count = 0;
    for (int i = 0; i < nearCount; i++) {
        if (IsPadding(indices, i, near[i])) {
            continue;
        }
        const phVec4& position = positions[near[i]];
        const float   along = phDot3(bound->m_worldAxis, position - bound->m_worldEndA);
        Contact& contact = contacts[count];
        contact.m_vertex = near[i];
        contact.m_cosine = cosine;
        contact.m_sine = sine;
        float center;
        if (0.0f > along - coneStart) {
            center = 0.0f;
            contact.m_radius = bound->m_radiusA.x;
            contact.m_cosine = 1.0f;
            contact.m_sine = 0.0f;
        } else if (0.0f > along - coneEnd) {
            center = along;
            contact.m_radius = rage::RoundedProduct(coneStart - along, sine) + rage::RoundedProduct(cosine, radiusA);
        } else {
            center = bound->m_length.x;
            contact.m_radius = bound->m_radiusB.x;
        }
        contact.m_difference = position - phAddScaled(bound->m_worldEndA, bound->m_worldAxis, center);
        contact.m_distanceSq = phDot3(contact.m_difference, contact.m_difference);
        count += contact.m_radius * contact.m_radius > contact.m_distanceSq;
    }
    for (int i = 0; i < count; i++) {
        const Contact& contact = contacts[i];
        if (contact.m_vertex < m_firstFree) {
            continue;
        }
        const phVec4 distance = phLengthsFromSquare(contact.m_distanceSq);
        const phVec4 normal = rage::AddScaled(contact.m_difference, bound->m_worldAxis, distance * contact.m_sine);
        const phVec4 depth = Max0(phSplat(contact.m_radius) - distance * contact.m_cosine - *slack);
        PushVertex(&positions[contact.m_vertex], hasFriction, normal * phEstimateReciprocalRoot(phDot3(normal, normal)), depth,
                   lastPositions[contact.m_vertex]);
    }
}

/** Part of CollideWithInstances and CollideWithParts. The other types do not collide. */
void phVerletCloth::CollideWithRound(const phBound* bound, int part, const phVec4* slack, const phVec4* margin,
                                     int hasFriction) {
    if (bound->m_type == PH_BOUND_SPHERE) {
        CollideWithSphere(bound, part, slack, margin, hasFriction);
    } else if (bound->m_type == PH_BOUND_CAPSULE) {
        CollideWithCapsule(static_cast<const phBoundCapsule*>(bound), part, slack, margin, hasFriction);
    } else if (bound->m_type == PH_BOUND_TAPERED_CAPSULE) {
        CollideWithTaperedCapsule(static_cast<const phBoundTaperedCapsule*>(bound), part, slack, margin,
                                  hasFriction);
    }
}

/**
 * phVerletCloth::PushEdgesOutOfParts (pongCreatureInst_8D28_wrh) @ 0x82338D28 | size: 0x358
 *
 * Moves both ends of an edge out of a capsule by the same amount. Vertices that
 * are not simulated move as well.
 */
void phVerletCloth::PushEdgesOutOfParts() {
    if (m_pInst == 0) {
        return;
    }
    const phBoundComposite* composite = static_cast<const phBoundComposite*>(BoundOf(phGuestPtr(m_pInst)));
    if (composite->m_type != PH_BOUND_COMPOSITE) {
        return;
    }
    phVec4* positions = phGuestPtr<phVec4>(m_pPositions);
    const phClothEdgeRange* ranges = phGuestPtr<const phClothEdgeRange>(m_edgeRanges.m_pElements);
    const int32_t* indices = phGuestPtr<const int32_t>(m_pEdgeRangeIndices);
    const int32_t (*edgeVertices)[2] = phGuestPtr<const int32_t[2]>(m_pEdgeVertices);

    // A part of another type would be tested with the values of the one before.
    phVec4 end = kZero;
    phVec4 axis = kZero;
    float  radius = 0.0f;
    for (int i = 0; i * 3 < m_edgeRanges.m_count; i++) {
        const phBound* child =
            phGuestPtr<const phBound>(phGuestPtr<const uint32_t>(composite->m_pChildren)[ranges[i].m_part]);
        const phBoundTaperedCapsule* tapered = nullptr;
        if (child->m_type == PH_BOUND_CAPSULE) {
            const phBoundCapsule* capsule = static_cast<const phBoundCapsule*>(child);
            end = capsule->m_worldEndA;
            axis = capsule->m_worldAxis;
            radius = capsule->m_radius.x + m_thickness;
        } else if (child->m_type == PH_BOUND_TAPERED_CAPSULE) {
            tapered = static_cast<const phBoundTaperedCapsule*>(child);
            end = tapered->m_worldEndA;
            axis = tapered->m_worldAxis;
        }
        for (int j = ranges[i].m_first; j < ranges[i].m_end; j++) {
            phVec4* first = &positions[edgeVertices[indices[j]][0]];
            phVec4* second = &positions[edgeVertices[indices[j]][1]];
            const phVec4 start = *first;
            const phVec4 edge = *second - start;
            const phVec4 offset = start - end;

            // Nearest points of the line of the edge and that of the axis.
            const float axisOffset = phDot3(offset, axis);
            const float axisEdge = phDot3(axis, edge);
            const float edgeSq = phDot3(edge, edge);
            const float edgeOffset = phDot3(offset, edge);
            const float axisSq = phDot3(axis, axis);
            const float determinant = phProduct(edgeSq, axisSq) - phProduct(axisEdge, axisEdge);
            float alongEdge;
            float alongAxis;
            if (0.0f > determinant - kMinLineDeterminant) {
                alongEdge = 0.0f;
                alongAxis = phDivide3(phSplat(edgeOffset), axisEdge).x;
            } else {
                alongEdge = phDivide3(phSplat(phProduct(axisEdge, axisOffset) - phProduct(axisSq, edgeOffset)), determinant).x;
                alongAxis = phDivide3(phSplat(phProduct(edgeSq, axisOffset) - phProduct(axisEdge, edgeOffset)), determinant).x;
            }
            alongEdge = 0.0f > alongEdge ? 0.0f : alongEdge;
            alongEdge = 0.0f > alongEdge - 1.0f ? alongEdge : 1.0f;

            if (tapered != nullptr) {
                const phVec4 middle = start + edge * 0.5f;
                const float  along = phDot3(tapered->m_worldAxis, middle - tapered->m_worldEndA);
                radius = tapered->m_radiusA.x - phProduct(tapered->m_taperSine.x, along) + m_thickness;
            }
            const phVec4 difference = phAddScaled(start, edge, alongEdge) - phAddScaled(end, axis, alongAxis);
            const float  distance = phLengthFromSquare(phDot3(difference, difference));
            const float  depth = radius - distance;
            const phVec4 direction = kMinPushDistance > distance ? kZero : phDivide3(difference, distance);
            const phVec4 push = direction * (0.0f > depth ? 0.0f : depth);
            phAdd3(first, push);
            phAdd3(second, push);
        }
    }
}

/**
 * phVerletCloth::CollideWithGeometry (pongCreatureInst_9240_2hr) @ 0x82339240 | size: 0x740
 *
 * Follows each vertex from the polygon that it was over last to the one that it
 * is over now, at most eight polygons on. Vertices deeper than 5 cm are taken
 * to be on the other side of the body; they start again from a neighbor.
 */
void phVerletCloth::CollideWithGeometry(phBoundGeometry* bound, const phVec4* slack, const phVec4* margin,
                                        int hasFriction) {
    const phPolygonLayout* polygons = phGuestPtr<const phPolygonLayout>(bound->m_pWorldPolygons);
    const phVec4* corners = phGuestPtr<const phVec4>(bound->m_pWorldVertices);
    phVec4* positions = phGuestPtr<phVec4>(m_pPositions);
    const phVec4* lastPositions = phGuestPtr<const phVec4>(m_pLastPositions);
    uint16_t* polygonOfVertex =
        phGuestPtr<uint16_t>(phGuestPtr<const phClothPolygonMap>(m_pPolygonOfVertex)->m_pCurrent);

    for (int i = m_firstFree; i < m_vertexCount; i++) {
        for (int steps = kMaxPolygonSteps; steps > 0; steps--) {
            const uint16_t current = polygonOfVertex[i];
            if (current == kNoPolygon) {
                break;
            }
            const phPolygonLayout& polygon = polygons[current];
            const phVec4 normal = {polygon.m_normal[0], polygon.m_normal[1], polygon.m_normal[2], polygon.m_area};
            const phVec4 offset = positions[i] - corners[polygon.m_vertex[0]];
            const float  height = phDot3(normal, offset);
            const int    edge = FindCrossedEdge(polygon, corners, phSubtractScaled(offset, normal, height));
            const bool   isAbove = height > margin->x;
            const bool   isTooDeep = !(height >= kMaxGeometryDepth);
            const phVec4 depth = Max0((*margin - *slack) - phSplat(height));

            if (edge < 0) {
                if (!isAbove) {
                    if (isTooDeep) {
                        polygonOfVertex[i] = polygon.m_neighbor[0];
                    } else {
                        PushVertex(&positions[i], hasFriction, normal, depth, lastPositions[i]);
                    }
                }
                break;
            }

            const uint16_t next = polygon.m_neighbor[edge];
            if (next == kNoPolygon) {
                break;
            }
            const phPolygonLayout& nextPolygon = polygons[next];
            const phVec4 nextNormal = {nextPolygon.m_normal[0], nextPolygon.m_normal[1], nextPolygon.m_normal[2],
                                       nextPolygon.m_area};
            const phVec4 nextOffset = positions[i] - corners[nextPolygon.m_vertex[0]];
            const float  nextHeight = phDot3(nextNormal, nextOffset);
            if (nextHeight > margin->x) {
                if (isAbove) {
                    break;
                }
                polygonOfVertex[i] = next;
                continue;
            }
            const int nextEdge = FindCrossedEdge(nextPolygon, corners, phSubtractScaled(nextOffset, nextNormal, nextHeight));
            if (nextEdge < 0) {
                if (!isAbove && isTooDeep) {
                    polygonOfVertex[i] = polygon.m_neighbor[0];
                } else {
                    // The depth is still that of the polygon before.
                    polygonOfVertex[i] = next;
                    PushVertex(&positions[i], hasFriction, nextNormal, depth, lastPositions[i]);
                }
                break;
            }
            // Looks at the neighbors of the polygon before, not of the next one.
            if (isAbove && polygon.m_neighbor[nextEdge] == current) {
                break;
            }
            polygonOfVertex[i] = next;
        }
    }
}

/**
 * phVerletCloth::CollideWithParts (lvlTable_9080) @ 0x82339080 | size: 0x1BC
 *
 * Collides with the bound of the instance that carries the cloth. A part made
 * of polygons only counts if it is the one that the cloth is on.
 */
void phVerletCloth::CollideWithParts(int hasFriction) {
    const phVec4 margin = phSplat(m_margin);
    const phVec4 slack = phSplat(m_margin - m_thickness);
    phBound* bound = BoundOf(phGuestPtr(m_pInst));
    m_currentPart = -1;
    if (bound->m_type == PH_BOUND_GEOMETRY || bound->m_type == PH_BOUND_MORPH_GEOMETRY) {
        CollideWithGeometry(static_cast<phBoundGeometry*>(bound), &slack, &margin, hasFriction);
        return;
    }
    if (bound->m_type != PH_BOUND_COMPOSITE) {
        return;
    }
    const uint32_t* children = phGuestPtr<const uint32_t>(static_cast<phBoundComposite*>(bound)->m_pChildren);
    const int count = m_collisionParts.m_count;
    for (int i = 0; i < count; i++) {
        const int part = phGuestPtr<const int32_t>(m_collisionParts.m_pElements)[i];
        if (children[part] == 0) {
            continue;
        }
        phBound* child = phGuestPtr<phBound>(children[part]);
        m_currentPart = part;
        const bool isGeometry = child->m_type == PH_BOUND_GEOMETRY || child->m_type == PH_BOUND_MORPH_GEOMETRY;
        if (isGeometry && (m_pInst == 0 || m_part == part)) {
            CollideWithGeometry(static_cast<phBoundGeometry*>(child), &slack, &margin, hasFriction);
        } else {
            CollideWithRound(child, part, &slack, &margin, hasFriction);
        }
    }
}

/**
 * phVerletCloth::CollideOnPath (lvlTable_9980_2hr) @ 0x82339980 | size: 0x144
 *
 * Where an instance came from is known by its collider, else by slot 2.
 */
void phVerletCloth::CollideOnPath(const phClothArray* instances, const phClothArray* colliders) {
    const phVec4 minLengthSq = phSplat(m_thickness * m_thickness);
    const phVec4 keptVelocity = phSplat(m_keptVelocity);
    const int count = instances->m_count;
    for (int i = 0; i < count; i++) {
        const phCollider* collider =
            phGuestPtr<const phCollider>(phGuestPtr<const uint32_t>(colliders->m_pElements)[i]);
        phInst* instance = phGuestPtr<phInst>(phGuestPtr<const uint32_t>(instances->m_pElements)[i]);
        const phMat44* lastMatrix = collider != nullptr ? &collider->m_lastMatrix : instance->GetLastMatrix();
        alignas(16) const phMat44 last = *lastMatrix;
        alignas(16) const phMat44 now = instance->m_matrix;
        CollideOnPathWithBound(BoundOf(instance), &last, &now, &keptVelocity, &minLengthSq);
    }
}

/** phVerletCloth::CollideWithInstances (lvlTable_9AC8_2h) @ 0x82339AC8 | size: 0xF4 — with the list for part 0, without friction */
void phVerletCloth::CollideWithInstances(const phClothArray* instances) {
    const phVec4 margin = phSplat(m_margin);
    const phVec4 slack = phSplat(m_margin - m_thickness);
    const int count = instances->m_count;
    for (int i = 0; i < count; i++) {
        const void* instance = phGuestPtr(phGuestPtr<const uint32_t>(instances->m_pElements)[i]);
        CollideWithRound(BoundOf(instance), 0, &slack, &margin, 0);
    }
}

} // namespace rage
