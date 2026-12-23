/**
 * composite_bound.cpp - extents of rage::phBoundComposite
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A creature's collision shape is a composite with one child bound per bone.
 * These functions refresh its box, centre and radii after the children or
 * their matrices have moved. The rest of the class is in
 * src/physics/ph_bound_composite.cpp.
 */

#include "physics/ph_bound_layout.hpp"

#include <float.h>

extern uint8_t g_phBoundRefCounting;                     // @ 0x826064E1
int phBound_Release(void* bound, int destroyAtZero);      // @ 0x8228CEE0 (was ph_CEE0)  drops one reference

namespace {

const phBoundLayout* GetChild(const phBoundCompositeLayout* composite, int index) {
    const uint32_t* children = phGuestPtr<const uint32_t>(composite->m_pChildren);
    return phGuestPtr<const phBoundLayout>(children[index]);
}

/** One lane of a transformed box corner: the smaller or larger product per axis. */
float BoxEdge(const phMat44& matrix, const phBoundLayout& child, int lane, bool upper) {
    const float* boxMin = &child.m_boxMin.x;
    const float* boxMax = &child.m_boxMax.x;
    float edge = (&matrix.row[3].x)[lane];
    for (int axis = 2; axis >= 0; axis--) {
        const float scale = (&matrix.row[axis].x)[lane];
        const float a = scale * boxMin[axis];
        const float b = scale * boxMax[axis];
        edge += upper ? phSelect(b - a, b, a) : phSelect(b - a, a, b);
    }
    return edge;
}

/** Makes one axis of the box symmetric about zero, keeping the larger side. */
void MakeSymmetric(float& upper, float& lower) {
    if (fabsf(upper) < fabsf(lower)) {
        upper = -lower;
    } else {
        lower = -upper;
    }
}

}  // namespace

/**
 * phBoundComposite_CalculateExtents @ 0x8228E888 (was util_E888) | size: 0x424
 *
 * Fits the box round the boxes of all children, then takes the centre and the
 * radius about the origin from it. Without children the box is empty.
 */
void phBoundComposite_CalculateExtents(phBoundCompositeLayout* composite) {
    float* boxMin = &composite->m_boxMin.x;
    float* boxMax = &composite->m_boxMax.x;
    for (int lane = 0; lane < 3; lane++) {
        boxMin[lane] = FLT_MAX;
        boxMax[lane] = -FLT_MAX;
    }

    bool hasChild = false;
    const phMat44* matrices = phGuestPtr<const phMat44>(composite->m_pChildMatrices);
    for (int i = composite->m_childCount - 1; i >= 0; i--) {
        const phBoundLayout* child = GetChild(composite, i);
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
        composite->m_boxMin = phSplat(0.0f);
        composite->m_boxMax = phSplat(0.0f);
    }

    composite->m_centroidOffset = (composite->m_boxMax + composite->m_boxMin) * 0.5f;
    composite->m_hasCentroidOffset = phAnyNonZero3(composite->m_centroidOffset);

    const float minSq = phDot3(composite->m_boxMin, composite->m_boxMin);
    const float maxSq = phDot3(composite->m_boxMax, composite->m_boxMax);
    composite->m_radiusAboutOrigin = sqrtf(phSelect(maxSq - minSq, maxSq, minSq));
}

/**
 * phBoundComposite_CalcRadius @ 0x8228ECB0 (was util_ECB0) | size: 0x150
 *
 * Radius about a centre that covers every child: the distance to the child's
 * transformed centre plus the child's own radius.
 */
float phBoundComposite_CalcRadius(const phBoundCompositeLayout* composite, const phMat44* matrices, const phVec4* centre) {
    float radius = 0.0f;
    for (int i = composite->m_childCount - 1; i >= 0; i--) {
        const phBoundLayout* child = GetChild(composite, i);
        if (child) {
            const phVec4 offset = phTransformPoint(matrices[i], child->m_centroidOffset) - *centre;
            const float reach = child->m_radiusAboutCentroid + sqrtf(phDot3(offset, offset));
            radius = phSelect(radius - reach, radius, reach);
        }
    }
    return radius;
}

/**
 * phBoundComposite_MakeSymmetric @ 0x8228F3E0 (was pongCreatureInst_F3E0_v12) | size: 0x128
 *
 * Grows the box until it is symmetric about the origin, so that the centre
 * becomes zero and both radii are half the diagonal. The "centre is not zero"
 * byte is left as it was.
 */
void phBoundComposite_MakeSymmetric(phBoundCompositeLayout* composite) {
    MakeSymmetric(composite->m_boxMax.x, composite->m_boxMin.x);
    MakeSymmetric(composite->m_boxMax.y, composite->m_boxMin.y);
    MakeSymmetric(composite->m_boxMax.z, composite->m_boxMin.z);

    const phVec4 diagonal = composite->m_boxMax - composite->m_boxMin;
    const float radius = sqrtf(phDot3(diagonal, diagonal)) * 0.5f;
    composite->m_radiusAboutCentroid = radius;
    composite->m_radiusAboutOrigin = radius;
    composite->m_centroidOffset = phSplat(0.0f);
}

/**
 * phBoundComposite_UpdateExtents @ 0x8228E828 (was pongCreatureInst_E828_v12) | size: 0x60
 *
 * Refreshes all extents; a non-zero low byte of centred also makes the box
 * symmetric about the origin.
 */
extern "C" void phBoundComposite_UpdateExtents(void* bound, unsigned int centred) {
    phBoundCompositeLayout* composite = static_cast<phBoundCompositeLayout*>(bound);
    phBoundComposite_CalculateExtents(composite);
    composite->m_radiusAboutCentroid =
        phBoundComposite_CalcRadius(composite, phGuestPtr<const phMat44>(composite->m_pChildMatrices), &composite->m_centroidOffset);
    if (centred & 0xFF) {
        phBoundComposite_MakeSymmetric(composite);
    }
}

/**
 * phBoundComposite_SetBound @ 0x8228E7B8 (was pongCreatureInst_E7B8_h) | size: 0x64
 *
 * Replaces a child bound, taking a reference to the new one before the old
 * one is dropped.
 */
void phBoundComposite_SetBound(phBoundCompositeLayout* composite, int index, phBoundLayout* child) {
    if (child && g_phBoundRefCounting) {
        child->m_refCount++;
    }
    uint32_t* children = phGuestPtr<uint32_t>(composite->m_pChildren);
    if (children[index]) {
        phBound_Release(phGuestPtr(children[index]), 1);
    }
    children[index] = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(child));
}
