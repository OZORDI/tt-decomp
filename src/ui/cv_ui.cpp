/**
 * cv_ui.cpp — NURBS curves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cv_ui.hpp"

extern "C" void rage_free(void* ptr);                   // @ 0x820C00C0

// Computes the data the other methods use from the points. @ 0x82230D38 | size: 0x10C4
extern void cvCurve_RebuildKnotVector(void* curve);

extern float lbl_825C8078;      // @ 0x825C8078  0.01

namespace {

template <typename T>
void Relocate(T*& pointer, const cvResourceMap& map) {
    if (pointer != nullptr) {
        const uint32_t address = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
        const uint32_t segment = (address - map.m_fileBase) / map.m_segmentSize;
        pointer = reinterpret_cast<T*>(static_cast<uintptr_t>(address + map.m_offsets[segment]));
    }
}

}  // namespace

cvCurve::cvCurve(const cvResourceMap& map) {
    Relocate(m_pPoints, map);
}

/** cvCurve::~cvCurve @ 0x82230460 | size: 0x6C */
cvCurve::~cvCurve() {
    if (m_pointCapacity != 0) {
        rage_free(m_pPoints);
    }
}

/** cvCurveNurbs::cvCurveNurbs @ 0x82230AE0 | size: 0x258 — used on an object that was loaded from a file. */
cvCurveNurbs::cvCurveNurbs(const cvResourceMap& map)
    : cvCurve(map) {
    Relocate(m_pUnk14, map);
    Relocate(m_pKnots, map);
    for (void*& pointer : m_pUnk3C) {
        Relocate(pointer, map);
    }
}

/** cvCurveNurbs::~cvCurveNurbs @ 0x8222EDA0 | size: 0xA4 */
cvCurveNurbs::~cvCurveNurbs() {
    rage_free(m_pUnk14);
    rage_free(m_pKnots);
    for (void* pointer : m_pUnk3C) {
        rage_free(pointer);
    }
}

/** cvCurveNurbs::GetPoint @ 0x8222EBE0 | size: 0x64 */
cvCurvePoint cvCurveNurbs::GetPoint(float t) const {
    cvCurvePoint point = {};
    cvCurveNurbs::Evaluate(&point, 0, t, 0.0f, nullptr);
    return point;
}

/** cvCurveNurbs::Advance @ 0x82236B88 | size: 0x68 */
void cvCurveNurbs::Advance(float distance, float length, float* t) const {
    *t += length > 1e-6f ? distance / length : lbl_825C8078;
    if (*t > 1.0f) {
        *t = m_bLoops ? 0.0f : 1.0f;
    }
}

/** cvCurveNurbs::Rebuild @ 0x8222F8A0 | size: 0x4 */
void cvCurveNurbs::Rebuild() {
    cvCurve_RebuildKnotVector(this);
}
