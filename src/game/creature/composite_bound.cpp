/**
 * composite_bound.cpp - extents of rage::phBoundComposite
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A creature's collision shape is a composite with one child bound per bone.
 * These functions refresh its box, center and radii after the children or
 * their matrices have moved. The rest of the class is in
 * src/physics/ph_bound_composite.cpp.
 */

#include "physics/ph_bound.hpp"
#include "rage/math/refined_estimate.hpp"

#include <float.h>

namespace {

/** One lane of a transformed box corner: the smaller or larger product per axis. X adds the translation last. */
float BoxEdge(const phMat44& matrix, const phBound& child, int lane, bool upper) {
    const float* boxMin = &child.m_boxMin.x;
    const float* boxMax = &child.m_boxMax.x;
    float products[3];
    for (int axis = 0; axis < 3; axis++) {
        const float scale = (&matrix.row[axis].x)[lane];
        const float a = scale * boxMin[axis];
        const float b = scale * boxMax[axis];
        products[axis] = upper ? phSelect(b - a, b, a) : phSelect(b - a, a, b);
    }
    const float translation = (&matrix.row[3].x)[lane];
    return lane == 0 ? products[2] + products[1] + products[0] + translation
                     : translation + products[2] + products[1] + products[0];
}

/** Makes one axis of the box symmetric about zero, keeping the larger side. */
void MirrorAxis(float& upper, float& lower) {
    if (fabsf(upper) < fabsf(lower)) {
        upper = -lower;
    } else {
        lower = -upper;
    }
}

}  // namespace

/**
 * @ 0x8228E888 | size: 0x424
 *
 * Also computes the radius about the origin. Without children the box is empty.
 */
void phBoundComposite::FitBox() {
    float* boxMin = &m_boxMin.x;
    float* boxMax = &m_boxMax.x;
    for (int lane = 0; lane < 3; lane++) {
        boxMin[lane] = FLT_MAX;
        boxMax[lane] = -FLT_MAX;
    }

    bool hasChild = false;
    const phMat44* matrices = phGuestPtr<const phMat44>(m_pChildMatrices);
    for (int i = m_childCount - 1; i >= 0; i--) {
        const phBound* child = GetChild(i);
        if (!child) {
            continue;
        }
        for (int lane = 0; lane < 3; lane++) {
            const float lower = BoxEdge(matrices[i], *child, lane, false);
            const float upper = BoxEdge(matrices[i], *child, lane, true);
            boxMin[lane] = phSelect(boxMin[lane] - lower, lower, boxMin[lane]);
            boxMax[lane] = phSelect(boxMax[lane] - upper, boxMax[lane], upper);
        }
        hasChild = true;
    }

    if (!hasChild) {
        m_boxMin = phSplat(0.0f);
        m_boxMax = phSplat(0.0f);
    }

    m_centroidOffset = phScale(m_boxMax + m_boxMin, {0.5f, 0.5f, 0.5f, 0.0f});  // @ 0x825CB7D0
    m_hasCentroidOffset = phAnyNonZero3(m_centroidOffset);

    const float minSq = phDot3(m_boxMin, m_boxMin);
    const float maxSq = phDot3(m_boxMax, m_boxMax);
    m_radiusAboutOrigin = sqrtf(phSelect(maxSq - minSq, maxSq, minSq));
}

/** @ 0x8228ECB0 | size: 0x150 */
float phBoundComposite::CalculateRadius(const phMat44* matrices, const phVec4* center) const {
    float radius = 0.0f;
    for (int i = m_childCount - 1; i >= 0; i--) {
        const phBound* child = GetChild(i);
        if (child) {
            const phVec4 offset = phTransformPoint(matrices[i], child->m_centroidOffset) - *center;
            const float reach = child->m_radiusAboutCentroid + RefinedLength(phDot3(offset, offset));
            radius = phSelect(radius - reach, radius, reach);
        }
    }
    return radius;
}

/** @ 0x8228F3E0 | size: 0x128. m_hasCentroidOffset is left as it was. */
void phBoundComposite::MakeSymmetric() {
    MirrorAxis(m_boxMax.x, m_boxMin.x);
    MirrorAxis(m_boxMax.y, m_boxMin.y);
    MirrorAxis(m_boxMax.z, m_boxMin.z);

    const phVec4 diagonal = m_boxMax - m_boxMin;
    const float radius = RefinedLength(phDot3(diagonal, diagonal)) * 0.5f;
    m_radiusAboutCentroid = radius;
    m_radiusAboutOrigin = radius;
    m_centroidOffset = phSplat(0.0f);
}

/** @ 0x8228E828 | size: 0x60 */
void phBoundComposite::UpdateExtents(bool centered) {
    FitBox();
    m_radiusAboutCentroid = CalculateRadius(phGuestPtr<const phMat44>(m_pChildMatrices), &m_centroidOffset);
    if (centered) {
        MakeSymmetric();
    }
}

/** @ 0x8228E7B8 | size: 0x64 */
void phBoundComposite::SetChild(int index, phBound* child) {
    if (child) {
        child->AddRef();
    }
    phBound* old = GetChild(index);
    if (old) {
        old->Release(true);
    }
    phGuestPtr<uint32_t>(m_pChildren)[index] = phGuestAddress(child);
}
