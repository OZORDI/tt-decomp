/**
 * ph_capsule_impacts.hpp — contacts of a capsule with a sphere or a capsule.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Shared by rage::phBoundCapsule and rage::phBoundTaperedCapsule, see
 * ph_capsule_shape.hpp. Object B is always a plain capsule.
 */

#pragma once

#include "ph_capsule_shape.hpp"

/** Slot 28. First looks for the moment of contact during the step, then for an overlap at its end. */
inline bool phCapsule_FindImpactsToSphere(phBound* capsule, phImpactListLayout* impacts) {
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const phBound* other = phGuestPtr<phBound>(impacts->m_pBound[1]);
    const float otherRadius = other->m_radiusAboutCentroid;

    const phVec4 separation = matrixB->row[3] - matrixA->row[3];
    phVec4 travel;
    phImpactList_RelativeTravel(matrixA, &impacts->m_lastMatrix[0], &impacts->m_lastMatrix[1].row[3], &separation,
                                &travel);
    const phVec4 localTravel = phUnrotate(*matrixA, travel);
    const phVec4 center = other->m_hasCentroidOffset ? separation + other->m_centroidOffset : separation;
    const phVec4 localCenter = phUnrotate(*matrixA, center);

    phSegmentHit hit;
    phSegmentHit_Reset(&hit);
    phVec4 positionB = {0.0f, 0.0f, 0.0f, 0.0f};
    bool found = false;
    const float travelSq = phDot3(localTravel, localTravel);
    if (travelSq > 1e-6f) {
        const phVec4 start = localCenter - localTravel;
        if (capsule->TestMovingSphere(&start, &localTravel, otherRadius, sqrtf(travelSq), &hit, true)) {
            positionB = phAddScaled(hit.m_position, phNormalize3(localTravel), hit.m_depth);
            found = true;
        }
    }
    if (!found && capsule->TestSphere(&localCenter, otherRadius, &hit)) {
        positionB = phSubtractScaled(hit.m_position, hit.m_normal, hit.m_depth);
        found = true;
    }
    if (!found) {
        return false;
    }

    const int part = hit.m_normal.y > 1e-12f ? 1 : hit.m_normal.y < -1e-12f ? 0 : 2;
    const phVec4 position = phTransformPoint(*matrixA, hit.m_position);
    positionB = phTransformPoint(*matrixA, positionB);
    const phVec4 normal = phRotate(*matrixA, -hit.m_normal);
    phImpactList_Add(impacts, &position, &positionB, &normal, hit.m_depth, PH_IMPACT_GENERAL, part, 0, nullptr, 0);
    return true;
}

/** Ends of a capsule axis in world space. */
struct CapsuleAxis {
    phVec4 center;
    phVec4 delta;  // from the -y end to the +y end
    phVec4 low;
    phVec4 high;
};

template <class Capsule>
inline CapsuleAxis WorldAxis(const Capsule* capsule, const phMat44* matrix) {
    CapsuleAxis axis;
    axis.center = capsule->m_hasCentroidOffset ? phTransformPoint(*matrix, capsule->m_centroidOffset) : matrix->row[3];
    axis.delta = matrix->row[1] * capsule->m_length.x;
    axis.low = axis.center - phRoundedScale(axis.delta, 0.5f);
    axis.high = axis.center + phRoundedScale(axis.delta, 0.5f);
    return axis;
}

/** An end cap of one capsule that moves into the other one during a step. */
struct MovingCap {
    phBound* target;           // the other capsule
    const phMat44* matrix;     // its matrix
    const phVec4* start;       // where the cap center was, in the space of `matrix`
    const phVec4* travel;      // how it moved since, in the same space
    float radius;
    phVec4 inward;             // from this cap to the opposite one, in the same space
};

/** Runs the moving sphere test and accepts it if the cap, not the side, can touch there. */
inline bool TestMovingCap(const MovingCap& cap, bool lowEnd, float earliest, bool parallel, phSegmentHit* hit) {
    if (!cap.target->TestMovingSphere(cap.start, cap.travel, cap.radius, sqrtf(phDot3(*cap.travel, *cap.travel)),
                                      hit, true)) {
        return false;
    }
    if (!(hit->m_t < earliest) && !parallel) {
        return false;
    }
    const float facing = phDot3(hit->m_normal, cap.inward);
    return lowEnd ? facing > -0.035f : facing < 0.035f;  // the second one is at 0x825C8140
}

/** Before a contact at an earlier time is added: removes the one it replaces. Parallel capsules keep both. */
inline void DropLaterImpact(phImpactListLayout* impacts, float earliest, bool parallel) {
    if (earliest <= 1.0f && !parallel) {
        impacts->m_count--;
    }
}

/**
 * Contacts during the step: first the sides, then each cap of B against A, then
 * each cap of A against B. Only the earliest one stays unless the capsules are
 * parallel.
 */
template <class Capsule>
inline void FindMovingCapsuleImpacts(Capsule* capsuleA, phBoundCapsule* capsuleB,
                                     const CapsuleAxis& a, const CapsuleAxis& b, const phVec4& separation,
                                     const phVec4& travelB, phImpactListLayout* impacts) {
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const float radiusA = phCapsuleTraits<Capsule>::Radius(capsuleA);
    const float radiusB = capsuleB->m_radius.x;

    const phVec4 cross = phCross3(a.delta, b.delta);
    const float crossSq = phDot3(cross, cross);
    const float lengths = capsuleA->m_length.x * capsuleB->m_length.x;
    const bool parallel = crossSq < lengths * lengths * 0.001225f;
    float earliest = 3.40282347e+38f;
    if (!parallel) {
        phVec4 normal = cross * (crossSq == 0.0f ? 0.0f : 1.0f / sqrtf(crossSq));
        if (phDot3(normal, travelB) < 0.0f) {
            normal = -normal;
        }
        const phVec4 startA = a.low - phRoundedScale(normal, radiusA);
        const phVec4 endA = a.high - phRoundedScale(normal, radiusA);
        const phVec4 startB = b.low + phRoundedScale(normal, radiusB);
        const phVec4 endB = b.high + phRoundedScale(normal, radiusB);
        phVec4 positionA;
        phVec4 positionB;
        if (phEdges_TestMoving(&startA, &endA, &a.delta, &startB, &endB, &b.delta, &travelB, &positionA, &positionB)) {
            const float overlap = -phDot3(positionA - positionB, normal);
            const float depth = phSelect(overlap, overlap, 0.0f);
            phImpactList_Add(impacts, &positionA, &positionB, &normal, depth, PH_IMPACT_GENERAL, 2, 2, nullptr, 0);
            const float approach = phDot3(travelB, normal);
            earliest = approach > 1e-6f ? (approach - depth) / approach : 0.5f;
        }
    }

    phSegmentHit hit;
    hit.m_pInstance = 0;
    for (int end = 0; end < 2; end++) {
        const phVec4& cap = end == 0 ? b.low : b.high;
        // The motion of B alone, in the present frame of A.
        const phVec4 inB = phUnrotate(*matrixB, cap - matrixB->row[3]);
        const phVec4 before = phTransformPoint(impacts->m_lastMatrix[1], inB) - matrixA->row[3];
        const phVec4 start = phUnrotate(*matrixA, before);
        const phVec4 travel = phUnrotate(*matrixA, cap - matrixA->row[3]) - start;
        if (!(phDot3(travel, travel) > 1e-6f)) {
            continue;
        }
        const MovingCap moving = {capsuleA, matrixA, &start, &travel, radiusB, phUnrotate(*matrixA, b.delta)};
        if (!TestMovingCap(moving, end == 0, earliest, end == 1 && parallel, &hit)) {
            continue;
        }
        DropLaterImpact(impacts, earliest, end == 1 && parallel);
        const phVec4 normal = -phRotate(*matrixA, hit.m_normal);
        const phVec4 worldTravel = phRotate(*matrixA, travel);
        const float remaining = 1.0f - hit.m_t;
        const float depth = phDot3(normal, worldTravel) * remaining;
        const phVec4 positionA = phTransformPoint(*matrixA, hit.m_position);
        const phVec4 positionB = phAddScaled(positionA, worldTravel, remaining);
        phImpactList_Add(impacts, &positionA, &positionB, &normal, phSelect(depth, depth, 0.0f), PH_IMPACT_GENERAL,
                         static_cast<int16_t>(hit.m_part), end, nullptr, 0);
        earliest = end == 0 ? hit.m_t : phSelect(hit.m_t - earliest, earliest, hit.m_t);
    }

    phVec4 travelA;  // the way the contacts are apart, from B to A
    phVec4 travel;   // of A, in the space of B
    if (phCapsuleTraits<Capsule>::kMeasuresTravelOfA) {
        phVec4 relative;
        phImpactList_RelativeTravel(matrixB, &impacts->m_lastMatrix[1], &impacts->m_lastMatrix[0].row[3], &separation,
                                    &relative);
        travelA = -relative;
        travel = phUnrotate(*matrixB, relative);
    } else {
        travelA = travelB;
        travel = -phUnrotate(*matrixB, travelB);
    }
    const float shortestForHighEnd = phCapsuleTraits<Capsule>::kMeasuresTravelOfA ? 1e-12f : 1e-6f;
    float length = phDot3(travel, travel);
    for (int end = 0; end < 2; end++) {
        if (end == 0 ? !(length > 1e-6f) : !(length > shortestForHighEnd)) {
            continue;
        }
        const phVec4& cap = end == 0 ? a.low : a.high;
        const phVec4 start = phUnrotate(*matrixB, cap - matrixB->row[3]) - travel;
        const MovingCap moving = {capsuleB, matrixB, &start, &travel, radiusA, phUnrotate(*matrixB, a.delta)};
        length = sqrtf(phDot3(travel, travel));
        if (!TestMovingCap(moving, end == 0, earliest, parallel, &hit)) {
            continue;
        }
        DropLaterImpact(impacts, earliest, parallel);
        const phVec4 normal = phRotate(*matrixB, hit.m_normal);
        const float remaining = 1.0f - hit.m_t;
        const float depth = phDot3(normal, travelA) * remaining;
        const phVec4 positionB = phTransformPoint(*matrixB, hit.m_position);
        const phVec4 positionA = phSubtractScaled(positionB, travelA, remaining);
        phImpactList_Add(impacts, &positionA, &positionB, &normal, phSelect(depth, depth, 0.0f), PH_IMPACT_GENERAL, end,
                         static_cast<int16_t>(hit.m_part), nullptr, 0);
        earliest = phSelect(hit.m_t - earliest, earliest, hit.m_t);
    }
}

/** Part of a capsule for a place along its axis. */
inline int PartAt(float along) {
    return along <= 0.0f ? 0 : along >= 1.0f ? 1 : 2;
}

/** Adds the contact at a point of the axis of A. `normal` points from B to A, in the space of A. */
inline bool AddAxisImpact(phImpactListLayout* impacts, const phMat44* matrixA, float radiusA, const phVec4& onAxis,
                          const phVec4& normal, float depth, int partA, int partB) {
    const phVec4 worldNormal = phRotate(*matrixA, normal);
    const phVec4 positionA = phSubtractScaled(phTransformPoint(*matrixA, onAxis), worldNormal, radiusA);
    const phVec4 positionB = phAddScaled(positionA, worldNormal, depth);
    return phImpactList_Add(impacts, &positionA, &positionB, &worldNormal, depth, PH_IMPACT_GENERAL, partA, partB,
                            nullptr, 0);
}

/** Slot 29. If the bounds moved, first looks for contacts during the step. Parallel capsules can get two contacts. */
template <class Capsule>
inline bool phCapsule_FindImpactsToCapsule(Capsule* capsuleA, phImpactListLayout* impacts) {
    phBoundCapsule* capsuleB = phGuestPtr<phBoundCapsule>(impacts->m_pBound[1]);
    const phMat44* matrixA = phGuestPtr<phMat44>(impacts->m_pMatrix[0]);
    const phMat44* matrixB = phGuestPtr<phMat44>(impacts->m_pMatrix[1]);
    const CapsuleAxis a = WorldAxis(capsuleA, matrixA);
    const CapsuleAxis b = WorldAxis(capsuleB, matrixB);
    const float radiusA = phCapsuleTraits<Capsule>::Radius(capsuleA);
    const float reach = radiusA + capsuleB->m_radius.x;

    const phVec4 separation = matrixB->row[3] - matrixA->row[3];
    phVec4 travelB;
    phImpactList_RelativeTravel(matrixA, &impacts->m_lastMatrix[0], &impacts->m_lastMatrix[1].row[3], &separation,
                                &travelB);
    const bool still = phDot3(travelB, travelB) < 1e-6f;
    if (!still) {
        FindMovingCapsuleImpacts(capsuleA, capsuleB, a, b, separation, travelB, impacts);
    }
    if (impacts->m_count != impacts->m_firstOfPair) {
        return true;
    }

    // Both axes in the space of A.
    const float lengthA = capsuleA->m_length.x;
    const float lengthB = capsuleB->m_length.x;
    phVec4 lowA = {0.0f, lengthA * -0.5f, 0.0f, 0.0f};
    if (capsuleA->m_hasCentroidOffset) {
        lowA = {capsuleA->m_centroidOffset.x, lowA.y + capsuleA->m_centroidOffset.y, capsuleA->m_centroidOffset.z, 0.0f};
    }
    const phVec4 deltaA = {0.0f, lengthA, 0.0f, 0.0f};
    const phVec4 lowB = phUnrotate(*matrixA, b.low - matrixA->row[3]);
    const phVec4 deltaB = phUnrotate(*matrixA, b.delta);
    float alongA;
    float alongB;
    phSegments_Nearest(&lowA, &deltaA, &lowB, &deltaB, &alongA, &alongB);
    const phVec4 nearestA = phAddScaled(lowA, deltaA, alongA);
    const phVec4 nearestB = phAddScaled(lowB, deltaB, alongB);
    const phVec4 between = nearestA - nearestB;
    const float distanceSq = phDot3(between, between);

    phVec4 normal;
    float depth;
    int partA = 2;
    int partB = 2;
    if (distanceSq > 1e-6f) {
        const float distance = sqrtf(distanceSq);
        depth = reach - distance;
        if (depth < 0.0f) {
            return false;
        }
        normal = phDivide3(between, distance);
        if (!still) {
            // Where the nearest point of B was before the step. If it has passed the axis of A, push it back.
            const phVec4 inB = phUnrotate(*matrixB, phTransformPoint(*matrixA, nearestB) - matrixB->row[3]);
            const phVec4 before =
                phTransformPoint(impacts->m_lastMatrix[1], inB) - impacts->m_lastMatrix[0].row[3];
            const phVec4 moved = nearestB - phUnrotate(impacts->m_lastMatrix[0], before);
            if (phDot3(normal, moved) < -distance) {
                depth = reach * 2.0f - depth;
                normal = -normal;
            }
        }

        const phVec4 cross = phCross3(deltaA, deltaB);
        const float lengths = lengthA * lengthB;
        const bool parallel = !(phDot3(cross, cross) > lengths * lengths * 0.001225f);
        const bool endOfA = alongA <= 0.0f || alongA >= 1.0f;
        const bool endOfB = alongB <= 0.0f || alongB >= 1.0f;
        if (parallel && !(endOfA && endOfB)) {
            // Side by side: one contact at each end of the common part.
            const float lowBy = lowB.y - lowA.y;
            const float highBy = deltaB.y + lowB.y - lowA.y;
            float first;
            float second;
            int firstPartA = 2, firstPartB;
            int secondPartA = 2, secondPartB;
            if (lowA.y < lowB.y) {
                first = lengthA > 1e-6f ? lowBy / lengthA : 0.5f;
                firstPartB = 0;
                second = lengthA > 1e-6f ? highBy / lengthA : 0.5f;
                secondPartB = 1;
                if (second > 1.0f) {
                    second = 1.0f;
                    secondPartA = 1;
                    secondPartB = 2;
                }
            } else if (lowA.y > deltaB.y + lowB.y) {
                const float inverse = 1.0f / lengthA;
                first = highBy * inverse;
                firstPartB = 1;
                second = lowBy * inverse;
                secondPartB = 0;
                if (second < 0.0f) {
                    second = 0.0f;
                    secondPartA = 1;  // the original's value; part 0 is at this end
                    secondPartB = 2;
                }
            } else {
                first = 0.0f;
                firstPartA = 0;
                firstPartB = 2;
                const float highOnB = (deltaA.y + lowA.y - lowB.y) / lengthB;
                if (highOnB < 0.0f) {
                    second = lowBy / lengthA;
                    secondPartB = 0;
                } else if (highOnB > 1.0f) {
                    second = highBy / lengthA;
                    secondPartB = 1;
                } else {
                    second = 1.0f;
                    secondPartA = 1;
                    secondPartB = 2;
                }
            }
            if (AddAxisImpact(impacts, matrixA, radiusA, phAddScaled(lowA, deltaA, first), normal, depth, firstPartA,
                              firstPartB)) {
                return true;
            }
            const phVec4 secondOnA = phAddScaled(lowA, deltaA, second);
            const phVec4 toB = lowB - secondOnA;
            const float secondDepth = reach - phLine_DistanceToOrigin(&toB, &deltaB, nullptr);
            if (secondDepth >= 0.0f) {
                AddAxisImpact(impacts, matrixA, radiusA, secondOnA, normal, secondDepth, secondPartA, secondPartB);
            }
            return true;
        }
        partA = PartAt(alongA);
        partB = PartAt(alongB);
    } else {
        // The axes cross: push A sideways, away from the longer part of B.
        depth = reach;
        if (alongA > 0.0f && alongA < 1.0f) {
            if (alongB <= 0.0f) {
                normal = {deltaB.x, 0.0f, deltaB.z, 0.0f};
            } else if (alongB >= 1.0f) {
                normal = {-deltaB.x, 0.0f, -deltaB.z, 0.0f};
            } else {
                normal = {-deltaB.z, 0.0f, deltaB.x, 0.0f};
            }
        } else {
            const float side = -(deltaB.z * deltaB.x);
            normal = {side, deltaB.z * deltaB.z + deltaB.x * deltaB.x, side, 0.0f};
        }
        const float lengthSq = phDot3(normal, normal);
        if (lengthSq > 1e-6f) {
            normal = normal * (1.0f / sqrtf(lengthSq));
            // Here and below the original uses the world position of the +y end of A as a direction.
            if (!still && phDot3(normal, a.high) < 0.0f) {
                normal = -normal;
            }
        } else if (phDot3(a.high, a.high) > 1e-6f) {
            normal = phDivide3(a.high, sqrtf(phDot3(a.high, a.high)));
        } else {
            normal = {1.0f, 0.0f, 0.0f, 0.0f};
        }
    }

    phVec4 onAxis = nearestA;
    phMat44_TransformPoint(matrixA, &onAxis);
    const phVec4 worldNormal = phRotate(*matrixA, normal);
    const phVec4 positionA = phSubtractScaled(onAxis, worldNormal, radiusA);
    const phVec4 positionB = phSubtractScaled(onAxis, worldNormal, radiusA - depth);
    phImpactList_Add(impacts, &positionA, &positionB, &worldNormal, depth, PH_IMPACT_GENERAL, partA, partB, nullptr, 0);
    return true;
}
