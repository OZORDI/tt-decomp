/**
 * rage_cm_math.hpp — operators whose result depends only on their inputs.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * In the class comments a, b and c are the first three ports. "@" comments give the original vtable or function. The
 * class names come from the binary (RTTI); names of methods and of the shared base classes are descriptive.
 */
#pragma once

#include "rage_cm_base.hpp"

namespace rage {

class cmBlock;

class cmValueSet;

// ── Port signature families ───────────────────────────────────────────────────────────────────────────────────────────

// Operators that accept the same port types share one RegisterPorts function in the original, so each of these small
// bases stands for one such function.

// float -> float
class cmFloatUnary : public cmUnaryOperator {
public:
    void RegisterPorts() override;  // @ 0x822623F8
};

// float, float -> float
class cmFloatBinary : public cmBinaryOperator {
public:
    void RegisterPorts() override;  // @ 0x82262438
};

// float, float, float -> float
class cmFloatTernary : public cmNaryOperator<3> {
public:
    void RegisterPorts() override;  // @ 0x82262620
};

// float -> float, int -> int
class cmNumberUnary : public cmUnaryOperator {
public:
    void RegisterPorts() override;  // @ 0x82262478
};

// int, int -> int; float, float -> float
class cmNumberBinary : public cmBinaryOperator {
public:
    void RegisterPorts() override;  // @ 0x822624F8
};

// two floats, ints or vectors -> the same type
class cmArithmeticBinary : public cmBinaryOperator {
public:
    void RegisterPorts() override;  // @ 0x822622A8
};

// two floats or ints -> bool
class cmCompareBinary : public cmBinaryOperator {
public:
    void RegisterPorts() override;  // @ 0x822627B8
};

// two bools or ints -> the same type
class cmLogicBinary : public cmBinaryOperator {
public:
    void RegisterPorts() override;  // @ 0x82262820
};

// vector -> vector
class cmVectorUnary : public cmUnaryOperator {
public:
    void RegisterPorts() override;  // @ 0x82262F58
};

// vector, vector -> vector
class cmVectorBinary : public cmBinaryOperator {
public:
    void RegisterPorts() override;  // @ 0x82262F98
};

// vector -> float
class cmVectorToFloat : public cmUnaryOperator {
public:
    void RegisterPorts() override;  // @ 0x82262FD8
};

// vector, vector -> float
class cmVectorPairToFloat : public cmBinaryOperator {
public:
    void RegisterPorts() override;  // @ 0x82263018
};

// vector, float -> vector
class cmVectorFloatToVector : public cmBinaryOperator {
public:
    void RegisterPorts() override;  // @ 0x82263058
};

// any type -> the same type
class cmPassThroughUnary : public cmUnaryOperator {
public:
    void RegisterPorts() override;  // @ 0x82262C10
};

// no ports -> bool
class cmBoolSource : public cmNaryOperator<0> {
public:
    void RegisterPorts() override;  // @ 0x82262278
};

// no ports -> vector
class cmVectorSource : public cmNaryOperator<0> {
public:
    void RegisterPorts() override;  // @ 0x82262288
};

// no ports -> float
class cmFloatSource : public cmNaryOperator<0> {
public:
    void RegisterPorts() override;  // @ 0x82262298
};

// ── Arithmetic (rage_cm_arithmetic.cpp) ───────────────────────────────────────────────────────────────────────────────

// a + b
// vtable @ 0x82053A6C
class cmAdd : public cmArithmeticBinary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227B158
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B100
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B0C8
};

// a - b
// vtable @ 0x82053AC4
class cmSubtract : public cmArithmeticBinary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227B250
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B1F8
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B1C0
};

// a * b
// vtable @ 0x82053B1C
class cmMultiply : public cmNumberBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B2F0
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B2B8
};

// a / b
// vtable @ 0x82053B74
class cmDivide : public cmNumberBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B398
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B348
};

// a modulo b, with the sign of a
// vtable @ 0x82053BCC
class cmModulo : public cmNumberBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B448
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B3F0
};

// -a
// vtable @ 0x82053C24
class cmNegate : public cmUnaryOperator {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227B518
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B4E0
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B4A8
    void RegisterPorts() override;                          // @ 0x82262350
};

// sin(a)
// vtable @ 0x82053C7C
class cmSine : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B578
};

// cos(a)
// vtable @ 0x82053CD4
class cmCosine : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B5B8
};

// acos(a)
// vtable @ 0x82053D2C
class cmArcCosine : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B5F8
};

// tan(a)
// vtable @ 0x82053D84
class cmTangent : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B638
};

// atan2(a, b)
// vtable @ 0x82053DDC
class cmArcTangent : public cmFloatBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B678
};

// 1 / a
// vtable @ 0x82053E34
class cmInverse : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B6D8
};

// |a|
// vtable @ 0x82053E8C
class cmAbs : public cmNumberUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B758
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B718
};

// 1 when a >= 0, else -1
// vtable @ 0x82053EE4
class cmSign : public cmNumberUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B7D8
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B790
};

// larger of a and b
// vtable @ 0x82053F3C
class cmMax : public cmNumberBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B838
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B898
};

// smaller of a and b
// vtable @ 0x82053F94
class cmMin : public cmNumberBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B8E0
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B940
};

// b + (c - b) * a
// vtable @ 0x82053FEC
class cmLerp : public cmNaryOperator<3> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227BB48
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BA78
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B988
    void RegisterPorts() override;                          // @ 0x82262578
};

// cmLerp along the shorter arc between two angles
// vtable @ 0x82054044
class cmAngleLerp : public cmFloatTernary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BC50
};

// position of a between b and c, not clamped
// vtable @ 0x8205409C
class cmRange : public cmFloatTernary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BD30
};

// a limited to [b, c]
// vtable @ 0x820540F4
class cmClamp : public cmNaryOperator<3> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227BEA0
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BE20
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227BDB8
    void RegisterPorts() override;                          // @ 0x82262658
};

// unsigned angle between a and b
// vtable @ 0x8205414C
class cmAbsAngleDiff : public cmFloatBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BF68
};

// signed angle a - b, wrapped
// vtable @ 0x820541A4
class cmAngleDiff : public cmFloatBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BFF8
};

// position of a between b and c, clamped to [0, 1]
// vtable @ 0x820541FC
class cmClampRange : public cmFloatTernary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C0A8
};

// ease that starts slowly
// vtable @ 0x82054254
class cmSlowIn : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C150
};

// ease that ends slowly
// vtable @ 0x820542AC
class cmSlowOut : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C1A8
};

// ease that starts and ends slowly
// vtable @ 0x82054304
class cmSlowInOut : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C248
};

// angle subtended by size b at distance a
// vtable @ 0x8205435C
class cmFOV : public cmFloatBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C2A0
};

// sqrt(a)
// vtable @ 0x820543B4
class cmSqrt : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C318
};

// a to the power b
// vtable @ 0x8205440C
class cmPow : public cmFloatBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C358
};

// ── Noise (rage_cm_arithmetic.cpp) ────────────────────────────────────────────────────────────────────────────────────

// uniform in [-1, 1)
// vtable @ 0x82054464
class cmNoise : public cmFloatSource {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C3B8
};

// each component uniform in [-1, 1)
// vtable @ 0x820544BC
class cmVectorNoise : public cmVectorSource {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227C418
};

// uniform inside the unit sphere
// vtable @ 0x82054514
class cmSphericalNoise : public cmVectorSource {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227C4F8
};

// normally distributed, deviation 1
// vtable @ 0x8205456C
class cmGNoise : public cmFloatSource {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C5F0
};

// each component normally distributed, deviation 1
// vtable @ 0x820545C4
class cmVectorGNoise : public cmVectorSource {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227C638
};

// ── Logic and references (rage_cm_logic.cpp) ──────────────────────────────────────────────────────────────────────────

// a == b; vectors compare x, y and z
// vtable @ 0x8205461C
class cmEquals : public cmBinaryOperator {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227C6D0
    void RegisterPorts() override;                          // @ 0x822626F8
};

// a > b
// vtable @ 0x82054674
class cmGreaterThan : public cmCompareBinary {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227C830
};

// a < b
// vtable @ 0x820546CC
class cmLessThan : public cmCompareBinary {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227C8D0
};

// a || b; bitwise for ints
// vtable @ 0x82054724
class cmOr : public cmLogicBinary {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227C970
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227C9D8
};

// a != b for bools
// vtable @ 0x8205477C
class cmXor : public cmBinaryOperator {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227CA10
    void RegisterPorts() override;                          // @ 0x822628A0
};

// a && b; bitwise for ints
// vtable @ 0x820547D4
class cmAnd : public cmLogicBinary {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227CA88
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227CAF0
};

// !a; bitwise for ints, although RegisterPorts only accepts a bool
// vtable @ 0x8205482C
class cmNot : public cmUnaryOperator {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227CB28
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227CB68
    void RegisterPorts() override;                          // @ 0x82277948
};

// a ? b : c
// vtable @ 0x82054CFC
class cmIf : public cmNaryOperator<3> {
public:
    void EvaluatePointer(void** ppOut) override;            // @ 0x8227AE80
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227ACF8
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227AE28
    void EvaluateFloat(float* pOut) override;               // @ 0x8227AD78
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227ADD0
    void RegisterPorts() override;                          // @ 0x82262DD8
};

// a != null
// vtable @ 0x82054E04
class cmIsValid : public cmUnaryOperator {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227B068
    void RegisterPorts() override;                          // @ 0x82262F18
};

// element b of the pointer array that a points to
// vtable @ 0x82054DAC
// Known difference: the original's creator (0x8226A608) allocates 0x18 bytes, room for one port only, so that its second
// port lies on the port count and behind the end of the object (its class derives from cmUnaryOperator). Ours has 0x20
// bytes, with room for both.
class cmSelectPointerFromArray : public cmBinaryOperator {
public:
    void EvaluatePointer(void** ppOut) override;            // @ 0x8227B028
    void RegisterPorts() override;                          // @ 0x82262ED8
};

// The value of a, unchanged
class cmPassThroughOperator : public cmPassThroughUnary {
public:
    void EvaluatePointer(void** ppOut) override;            // @ 0x8227ACB0
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227AC38
    void EvaluateFloat(float* pOut) override;               // @ 0x8227AC00
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227ABC8
};

// a, unchanged
// vtable @ 0x82052F04
class cmPassThrough : public cmPassThroughOperator {};

// cmPassThrough whose printing was compiled out
// vtable @ 0x82052F5C
class cmPrint : public cmPassThroughOperator {};

// cmPassThrough whose printing was compiled out
// vtable @ 0x82052FB4
class cmSPrint : public cmPassThroughOperator {};

// cmPassThrough of a (int, float or bool); the int b is never read
// vtable @ 0x8205300C
class cmGraph : public cmBinaryOperator {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227AC38
    void EvaluateFloat(float* pOut) override;               // @ 0x8227AC00
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227ABC8
    void RegisterPorts() override;                          // @ 0x82262D10
};

// always true
// vtable @ 0x82054BF4
class cmInfo : public cmBoolSource {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227ABB8
};

// always false in this build
// vtable @ 0x82054CA4
class cmDevArg : public cmBoolSource {
public:
    const char* m_pName;                                    // +0x0C  only set for the operators of a compiled bank
    uint32_t    m_reservedAfterName;                        // +0x10  neither set nor read, purpose unknown

    void EvaluateBool(bool* pOut) override;                 // @ 0x8227ACE8
};

// value of g_cm_localRestart
// vtable @ 0x82054D54
class cmLocalRestart : public cmBoolSource {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227AED8
};

// Reads one entry of a tuning set. The set owns the value, so the type is whatever the entry holds.
// vtable @ 0x82056B34
class cmTunable : public cmNaryOperator<0> {
public:
    int32_t           m_index = 0;            // +0x0C
    const cmValueSet* m_pTuningSet = nullptr;  // +0x10

    void EvaluatePointer(void** ppOut) override;  // @ 0x8227AFD8
    void EvaluateVector(cmVec4* pOut) override;  // @ 0x8227AEE8
    void EvaluateBool(bool* pOut) override;    // @ 0x8227AF38
    void EvaluateFloat(float* pOut) override;  // @ 0x8227AF88
    void EvaluateInteger(int32_t* pOut) override;  // @ 0x8227AFD8
    void RegisterPorts() override {}           // pure in the original vtable
};

// Reads one of the values that a block got from its state.
// vtable @ 0x82056B8C
class cmControlRef : public cmNaryOperator<0> {
public:
    const cmBlock* m_pBlock = nullptr;         // +0x0C
    int32_t        m_index = 0;                // +0x10

    void EvaluatePointer(void** ppOut) override;  // @ 0x8227CD68
    void EvaluateVector(cmVec4* pOut) override;  // @ 0x8227CD08
    void EvaluateBool(bool* pOut) override;    // @ 0x8227CCA8
    void EvaluateFloat(float* pOut) override;  // @ 0x8227CC48
    void EvaluateInteger(int32_t* pOut) override;  // @ 0x8227CBE8
    void RegisterPorts() override {}           // pure in the original vtable

private:
    const cmNodePort& GetControl() const;      // expanded inline in the original
};

// ── Vectors (rage_cm_vector.cpp) ──────────────────────────────────────────────────────────────────────────────────────

// builds (a, b, c)
// vtable @ 0x82056ADC
class cmVector : public cmNaryOperator<3> {
public:
    cmVector() { m_outputType = CM_DIM_VECTOR; }

    void EvaluateVector(cmVec4* pOut) override;             // @ 0x82279E50
    void RegisterPorts() override;                          // @ 0x82279DC8
};

// heading of a in the x-z plane, atan2(x, z)
// vtable @ 0x82054E5C
class cmVectorToBearing : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279E08
};

// x component
// vtable @ 0x82054EB4
class cmX : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279EC0
};

// y component
// vtable @ 0x82054F0C
class cmY : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279F00
};

// z component
// vtable @ 0x82054F64
class cmZ : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279F40
};

// a . b
// vtable @ 0x820550C4
class cmDot : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279F80
};

// a . b in the x-z plane
// vtable @ 0x8205511C
class cmFlatDot : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279FF0
};

// a x b
// vtable @ 0x82055174
class cmCross : public cmVectorBinary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A068
};

// angle between a and b
// vtable @ 0x820551CC
class cmAngle : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A0E0
};

// a scaled to unit length; zero stays zero
// vtable @ 0x82055224
class cmNormal : public cmVectorUnary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A1A8
};

// component-wise a * b
// vtable @ 0x8205527C
class cmCompMult : public cmVectorBinary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A140
};

// |a|
// vtable @ 0x820552D4
class cmMag : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A240
};

// |a| squared
// vtable @ 0x8205532C
class cmMag2 : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A2E0
};

// |a - b|
// vtable @ 0x82055384
class cmDist : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A330
};

// |a - b| in the x-z plane
// vtable @ 0x820553DC
class cmFlatDist : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A400
};

// |a - b| squared
// vtable @ 0x82055434
class cmDist2 : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A488
};

// |a - b| squared in the x-z plane
// vtable @ 0x8205548C
class cmFlatDist2 : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A508
};

// a turned by angle b about the x axis
// vtable @ 0x820554E4
class cmRotateX : public cmVectorFloatToVector {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A588
};

// a turned by angle b about the y axis
// vtable @ 0x8205553C
class cmRotateY : public cmVectorFloatToVector {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A5E8
};

// a turned by angle b about the z axis
// vtable @ 0x82055594
class cmRotateZ : public cmVectorFloatToVector {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A648
};

// a * b
// vtable @ 0x820555EC
class cmScale : public cmVectorFloatToVector {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A6E0
};

// (a.x, 0, a.z)
// vtable @ 0x82055644
class cmFlatten : public cmVectorUnary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A758
};

// Ports shared by cmWorldToScreen and cmScreenToWorld: a point, the four rows of the camera matrix, and the width of
// the view at unit depth.
class cmCameraProjection : public cmNaryOperator<6> {
public:
    void RegisterPorts() override;  // @ 0x82262288  always a vector; the inputs are not checked

protected:
    cmMatrix34 GetCameraMatrix() const;
    float      GetHalfWidthAtUnitDepth() const { return m_aPorts[5].GetFloat() * 0.5f; }
};

// world position to screen x and y; z is always -1
// vtable @ 0x8205569C
class cmWorldToScreen : public cmCameraProjection {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A7A8
};

// screen x and y at view-space depth z to a world position
// vtable @ 0x820556F4
class cmScreenToWorld : public cmCameraProjection {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A8E0
};

// (pitch, heading, 0) that looks from a to b
// vtable @ 0x8205574C
class cmLookAtAngles : public cmVectorBinary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AA40
};

// passes a on; its debug drawing was compiled out
// vtable @ 0x82054C4C
class cmDrawVec : public cmNaryOperator<3> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70
    void RegisterPorts() override;                          // @ 0x82262DA0
};

// passes a on; its debug drawing was compiled out
// vtable @ 0x82054FBC
class cmVizVectorRed : public cmVectorUnary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70
};

// passes a on; its debug drawing was compiled out
// vtable @ 0x82055014
class cmVizVectorWhite : public cmVectorUnary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70
};

// passes a on; its debug drawing was compiled out
// vtable @ 0x8205506C
class cmVizVectorBlue : public cmVectorUnary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70
};

// passes the first port on; its debug drawing was compiled out
// vtable @ 0x820557A4
class cmVizVectorSpline : public cmNaryOperator<9> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70
    void RegisterPorts() override;                          // @ 0x82262288
};

}  // namespace rage
