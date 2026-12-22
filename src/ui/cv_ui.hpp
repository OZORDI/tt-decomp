/**
 * cv_ui.hpp — NURBS curves
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Kept in src/ui for historical reasons; nothing here is about the interface.
 */
#pragma once

#include <cstdint>

/** Value of a curve: 30 numbers whose meaning has not been worked out. */
struct cvCurvePoint {
    float m_values[30];
};
static_assert(sizeof(cvCurvePoint) == 120, "cvCurvePoint is 120 bytes in the original");

/** Moves pointers when a resource is loaded. The part of datResource used here. */
struct cvResourceMap {
    uint32_t m_unk00;
    uint32_t m_fileBase;            // +0x04  address the file was saved for
    uint32_t m_offsets[17];         // +0x08  per segment: what to add to a pointer
    uint32_t m_segmentSize;         // +0x4C
};
static_assert(sizeof(cvResourceMap) == 0x50, "cvResourceMap layout");

/** Base class of the curves  [vtable @ 0x8204ED54] */
class cvCurve {
public:
    // Leaves the fields as they were read from the file. First part of 0x82230AE0.
    explicit cvCurve(const cvResourceMap& map);

    virtual ~cvCurve();                             // [0] @ 0x82230460
    virtual void Serialize(void* stream);           // [1] @ 0x8222ECE8, not lifted

    uint8_t m_unk04;                // +0x04
    uint8_t m_bLoops;               // +0x05  Advance starts again at 0 after the end
    cvCurvePoint* m_pPoints;        // +0x08  the element type is taken from Evaluate's result
    uint16_t m_pointCount;          // +0x0C
    uint16_t m_pointCapacity;       // +0x0E  0: m_pPoints is not owned
};

/** [vtable @ 0x8204ED2C] */
class cvCurveNurbs : public cvCurve {
public:
    explicit cvCurveNurbs(const cvResourceMap& map);    // @ 0x82230AE0

    ~cvCurveNurbs() override;                       // [0] @ 0x8222EC48 (body 0x8222EDA0)
    void Serialize(void* stream) override;          // [1] @ 0x8222EE48, not lifted

    // Not lifted. unk1 is not read; unk2 and pUnk3 are 0 in GetPoint.
    virtual void Evaluate(cvCurvePoint* out, int unk1, float t, float unk2, void* pUnk3) const; // [2] @ 0x8222F058
    // Slots 3 (0x8222F390) and 4 (0x8222F640) also evaluate the curve at a
    // position. What they return is not known, so they are not declared.

    // t of a point that moves `distance` along a curve of this length.
    virtual void Advance(float distance, float length, float* t) const;     // [5] @ 0x82236B88
    virtual void vfn_6() {}                         // [6]
    virtual void Rebuild();                         // [7] @ 0x8222F8A0

    cvCurvePoint GetPoint(float t) const;           //     @ 0x8222EBE0

    int32_t m_knotCount;            // +0x10  7 more than the curve has segments
    void* m_pUnk14;                 // +0x14
    float* m_pKnots;                // +0x18
    float m_unk1C[8];               // +0x1C
    void* m_pUnk3C[8];              // +0x3C
};

/** [vtable @ 0x8204ECDC] — the same methods as cvCurveNurbs. */
class cvCurveNurbsWM : public cvCurveNurbs {
public:
    using cvCurveNurbs::cvCurveNurbs;
};
