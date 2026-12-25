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
class cmBoolSource : public cmSourceOperator {
public:
    void RegisterPorts() override;  // @ 0x82262278
};

// no ports -> vector
class cmVectorSource : public cmSourceOperator {
public:
    void RegisterPorts() override;  // @ 0x82262288
};

// no ports -> float
class cmFloatSource : public cmSourceOperator {
public:
    void RegisterPorts() override;  // @ 0x82262298
};

// ── Arithmetic (rage_cm_arithmetic.cpp) ───────────────────────────────────────────────────────────────────────────────

// a + b
// vtable @ 0x82053A6C
class cmAdd : public cmArithmeticBinary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227B158 (was GetVector)
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B100 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B0C8 (was GetInt)
};

// a - b
// vtable @ 0x82053AC4
class cmSubtract : public cmArithmeticBinary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227B250 (was GetVector)
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B1F8 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B1C0 (was GetInt)
};

// a * b
// vtable @ 0x82053B1C
class cmMultiply : public cmNumberBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B2F0 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B2B8 (was GetInt)
};

// a / b
// vtable @ 0x82053B74
class cmDivide : public cmNumberBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B398 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B348 (was GetInt)
};

// a modulo b, with the sign of a
// vtable @ 0x82053BCC
class cmModulo : public cmNumberBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B448 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B3F0 (was GetInt)
};

// -a
// vtable @ 0x82053C24
class cmNegate : public cmUnaryOperator {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227B518 (was GetVector)
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B4E0 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B4A8 (was GetInt)
    void RegisterPorts() override;                          // @ 0x82262350
};

// sin(a)
// vtable @ 0x82053C7C
class cmSine : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B578 (was GetFloat)
};

// cos(a)
// vtable @ 0x82053CD4
class cmCosine : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B5B8 (was GetFloat)
};

// acos(a)
// vtable @ 0x82053D2C
class cmArcCosine : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B5F8 (was GetFloat)
};

// tan(a)
// vtable @ 0x82053D84
class cmTangent : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B638 (was GetFloat)
};

// atan2(a, b)
// vtable @ 0x82053DDC
class cmArcTangent : public cmFloatBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B678 (was GetFloat)
};

// 1 / a
// vtable @ 0x82053E34
class cmInverse : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B6D8 (was GetFloat)
};

// |a|
// vtable @ 0x82053E8C
class cmAbs : public cmNumberUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B758 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B718 (was GetInt)
};

// 1 when a >= 0, else -1
// vtable @ 0x82053EE4
class cmSign : public cmNumberUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B7D8 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B790 (was GetInt)
};

// larger of a and b
// vtable @ 0x82053F3C
class cmMax : public cmNumberBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B838 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B898 (was GetInt)
};

// smaller of a and b
// vtable @ 0x82053F94
class cmMin : public cmNumberBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227B8E0 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B940 (was GetInt)
};

// b + (c - b) * a
// vtable @ 0x82053FEC
class cmLerp : public cmNaryOperator<3> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227BB48 (was GetVector)
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BA78 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227B988 (was GetInt)
    void RegisterPorts() override;                          // @ 0x82262578
};

// cmLerp along the shorter arc between two angles
// vtable @ 0x82054044
class cmAngleLerp : public cmFloatTernary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BC50 (was GetFloat)
};

// position of a between b and c, not clamped
// vtable @ 0x8205409C
class cmRange : public cmFloatTernary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BD30 (was GetFloat)
};

// a limited to [b, c]
// vtable @ 0x820540F4
class cmClamp : public cmNaryOperator<3> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227BEA0 (was GetVector)
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BE20 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227BDB8 (was GetInt)
    void RegisterPorts() override;                          // @ 0x82262658
};

// unsigned angle between a and b
// vtable @ 0x8205414C
class cmAbsAngleDiff : public cmFloatBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BF68 (was GetFloat)
};

// signed angle a - b, wrapped
// vtable @ 0x820541A4
class cmAngleDiff : public cmFloatBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227BFF8 (was GetFloat)
};

// position of a between b and c, clamped to [0, 1]
// vtable @ 0x820541FC
class cmClampRange : public cmFloatTernary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C0A8 (was GetFloat)
};

// ease that starts slowly
// vtable @ 0x82054254
class cmSlowIn : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C150 (was GetFloat)
};

// ease that ends slowly
// vtable @ 0x820542AC
class cmSlowOut : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C1A8 (was GetFloat)
};

// ease that starts and ends slowly
// vtable @ 0x82054304
class cmSlowInOut : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C248 (was GetFloat)
};

// angle subtended by size b at distance a
// vtable @ 0x8205435C
class cmFOV : public cmFloatBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C2A0 (was GetFloat)
};

// sqrt(a)
// vtable @ 0x820543B4
class cmSqrt : public cmFloatUnary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C318 (was GetFloat)
};

// a to the power b
// vtable @ 0x8205440C
class cmPow : public cmFloatBinary {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C358 (was GetFloat)
};

// ── Noise (rage_cm_arithmetic.cpp) ────────────────────────────────────────────────────────────────────────────────────

// uniform in [-1, 1)
// vtable @ 0x82054464
class cmNoise : public cmFloatSource {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C3B8 (was GetFloat)
};

// each component uniform in [-1, 1)
// vtable @ 0x820544BC
class cmVectorNoise : public cmVectorSource {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227C418 (was GetVector)
};

// uniform inside the unit sphere
// vtable @ 0x82054514
class cmSphericalNoise : public cmVectorSource {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227C4F8 (was GetVector)
};

// normally distributed, deviation 1
// vtable @ 0x8205456C
class cmGNoise : public cmFloatSource {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227C5F0 (was GetFloat)
};

// each component normally distributed, deviation 1
// vtable @ 0x820545C4
class cmVectorGNoise : public cmVectorSource {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227C638 (was GetVector)
};

// ── Logic and references (rage_cm_logic.cpp) ──────────────────────────────────────────────────────────────────────────

// a == b; vectors compare x, y and z
// vtable @ 0x8205461C
class cmEquals : public cmBinaryOperator {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227C6D0 (was GetBool)
    void RegisterPorts() override;                          // @ 0x822626F8
};

// a > b
// vtable @ 0x82054674
class cmGreaterThan : public cmCompareBinary {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227C830 (was GetBool)
};

// a < b
// vtable @ 0x820546CC
class cmLessThan : public cmCompareBinary {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227C8D0 (was GetBool)
};

// a || b; bitwise for ints
// vtable @ 0x82054724
class cmOr : public cmLogicBinary {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227C970 (was GetBool)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227C9D8 (was GetInt)
};

// a != b for bools
// vtable @ 0x8205477C
class cmXor : public cmBinaryOperator {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227CA10 (was GetBool)
    void RegisterPorts() override;                          // @ 0x822628A0
};

// a && b; bitwise for ints
// vtable @ 0x820547D4
class cmAnd : public cmLogicBinary {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227CA88 (was GetBool)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227CAF0 (was GetInt)
};

// !a; bitwise for ints, although RegisterPorts only accepts a bool
// vtable @ 0x8205482C
class cmNot : public cmUnaryOperator {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227CB28 (was GetBool)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227CB68 (was GetInt)
    void RegisterPorts() override;                          // @ 0x82277948
};

// a ? b : c
// vtable @ 0x82054CFC
class cmIf : public cmNaryOperator<3> {
public:
    void EvaluatePointer(void** ppOut) override;            // @ 0x8227AE80 (was GetPointer)
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227ACF8 (was GetVector)
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227AE28 (was GetBool)
    void EvaluateFloat(float* pOut) override;               // @ 0x8227AD78 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227ADD0 (was GetInt)
    void RegisterPorts() override;                          // @ 0x82262DD8
};

// a != null
// vtable @ 0x82054E04
class cmIsValid : public cmUnaryOperator {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227B068 (was GetBool)
    void RegisterPorts() override;                          // @ 0x82262F18
};

// element b of the pointer array that a points to
// vtable @ 0x82054DAC
// Known difference: the original's creator (0x8226A608) allocates 0x18 bytes, room for one port only, so that its second
// port lies on the port count and behind the end of the object (its class derives from cmUnaryOperator). Ours has 0x20
// bytes, with room for both.
class cmSelectPointerFromArray : public cmBinaryOperator {
public:
    void EvaluatePointer(void** ppOut) override;            // @ 0x8227B028 (was GetPointer)
    void RegisterPorts() override;                          // @ 0x82262ED8
};

// The value of a, unchanged
class cmPassThroughOperator : public cmPassThroughUnary {
public:
    void EvaluatePointer(void** ppOut) override;            // @ 0x8227ACB0 (was GetPointer)
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70 (was GetVector)
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227AC38 (was GetBool)
    void EvaluateFloat(float* pOut) override;               // @ 0x8227AC00 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227ABC8 (was GetInt)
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
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227AC38 (was GetBool)
    void EvaluateFloat(float* pOut) override;               // @ 0x8227AC00 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;           // @ 0x8227ABC8 (was GetInt)
    void RegisterPorts() override;                          // @ 0x82262D10
};

// always true
// vtable @ 0x82054BF4
class cmInfo : public cmBoolSource {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227ABB8 (was GetBool)
};

// always false in this build
// vtable @ 0x82054CA4
class cmDevArg : public cmBoolSource {
public:
    const char* m_pName = nullptr;                          // +0x0C
    uint32_t    m_reservedAfterName = 0;                    // +0x10  never read, purpose unknown

    void EvaluateBool(bool* pOut) override;                 // @ 0x8227ACE8 (was GetBool)
};

// value of g_cm_localRestart
// vtable @ 0x82054D54
class cmLocalRestart : public cmBoolSource {
public:
    void EvaluateBool(bool* pOut) override;                 // @ 0x8227AED8 (was GetBool)
};

// Reads one entry of a tuning set. The set owns the value, so the type is whatever the entry holds.
// vtable @ 0x82056B34
class cmTunable : public cmSourceOperator {
public:
    int32_t           m_index = 0;            // +0x0C
    const cmValueSet* m_pTuningSet = nullptr;  // +0x10

    void EvaluatePointer(void** ppOut) override;  // @ 0x8227AFD8 (was GetPointer)
    void EvaluateVector(cmVec4* pOut) override;  // @ 0x8227AEE8 (was GetVector)
    void EvaluateBool(bool* pOut) override;    // @ 0x8227AF38 (was GetBool)
    void EvaluateFloat(float* pOut) override;  // @ 0x8227AF88 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;  // @ 0x8227AFD8 (was GetInt)
    void RegisterPorts() override {}           // pure in the original vtable
};

// Reads one of the values that a block got from its state.
// vtable @ 0x82056B8C
class cmControlRef : public cmSourceOperator {
public:
    const cmBlock* m_pBlock = nullptr;         // +0x0C
    int32_t        m_index = 0;                // +0x10

    void EvaluatePointer(void** ppOut) override;  // @ 0x8227CD68 (was GetPointer)
    void EvaluateVector(cmVec4* pOut) override;  // @ 0x8227CD08 (was GetVector)
    void EvaluateBool(bool* pOut) override;    // @ 0x8227CCA8 (was GetBool)
    void EvaluateFloat(float* pOut) override;  // @ 0x8227CC48 (was GetFloat)
    void EvaluateInteger(int32_t* pOut) override;  // @ 0x8227CBE8 (was GetInt)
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

    void EvaluateVector(cmVec4* pOut) override;             // @ 0x82279E50 (was GetVector)
    void RegisterPorts() override;                          // @ 0x82279DC8
};

// heading of a in the x-z plane, atan2(x, z)
// vtable @ 0x82054E5C
class cmVectorToBearing : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279E08 (was GetFloat)
};

// x component
// vtable @ 0x82054EB4
class cmX : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279EC0 (was GetFloat)
};

// y component
// vtable @ 0x82054F0C
class cmY : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279F00 (was GetFloat)
};

// z component
// vtable @ 0x82054F64
class cmZ : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279F40 (was GetFloat)
};

// a . b
// vtable @ 0x820550C4
class cmDot : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279F80 (was GetFloat)
};

// a . b in the x-z plane
// vtable @ 0x8205511C
class cmFlatDot : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x82279FF0 (was GetFloat)
};

// a x b
// vtable @ 0x82055174
class cmCross : public cmVectorBinary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A068 (was GetVector)
};

// angle between a and b
// vtable @ 0x820551CC
class cmAngle : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A0E0 (was GetFloat)
};

// a scaled to unit length; zero stays zero
// vtable @ 0x82055224
class cmNormal : public cmVectorUnary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A1A8 (was GetVector)
};

// component-wise a * b
// vtable @ 0x8205527C
class cmCompMult : public cmVectorBinary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A140 (was GetVector)
};

// |a|
// vtable @ 0x820552D4
class cmMag : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A240 (was GetFloat)
};

// |a| squared
// vtable @ 0x8205532C
class cmMag2 : public cmVectorToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A2E0 (was GetFloat)
};

// |a - b|
// vtable @ 0x82055384
class cmDist : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A330 (was GetFloat)
};

// |a - b| in the x-z plane
// vtable @ 0x820553DC
class cmFlatDist : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A400 (was GetFloat)
};

// |a - b| squared
// vtable @ 0x82055434
class cmDist2 : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A488 (was GetFloat)
};

// |a - b| squared in the x-z plane
// vtable @ 0x8205548C
class cmFlatDist2 : public cmVectorPairToFloat {
public:
    void EvaluateFloat(float* pOut) override;               // @ 0x8227A508 (was GetFloat)
};

// a turned by angle b about the x axis
// vtable @ 0x820554E4
class cmRotateX : public cmVectorFloatToVector {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A588 (was GetVector)
};

// a turned by angle b about the y axis
// vtable @ 0x8205553C
class cmRotateY : public cmVectorFloatToVector {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A5E8 (was GetVector)
};

// a turned by angle b about the z axis
// vtable @ 0x82055594
class cmRotateZ : public cmVectorFloatToVector {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A648 (was GetVector)
};

// a * b
// vtable @ 0x820555EC
class cmScale : public cmVectorFloatToVector {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A6E0 (was GetVector)
};

// (a.x, 0, a.z)
// vtable @ 0x82055644
class cmFlatten : public cmVectorUnary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A758 (was GetVector)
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
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A7A8 (was GetVector)
};

// screen x and y at view-space depth z to a world position
// vtable @ 0x820556F4
class cmScreenToWorld : public cmCameraProjection {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227A8E0 (was GetVector)
};

// (pitch, heading, 0) that looks from a to b
// vtable @ 0x8205574C
class cmLookAtAngles : public cmVectorBinary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AA40 (was GetVector)
};

// passes a on; its debug drawing was compiled out
// vtable @ 0x82054C4C
class cmDrawVec : public cmNaryOperator<3> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70 (was GetVector)
    void RegisterPorts() override;                          // @ 0x82262DA0
};

// passes a on; its debug drawing was compiled out
// vtable @ 0x82054FBC
class cmVizVectorRed : public cmVectorUnary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70 (was GetVector)
};

// passes a on; its debug drawing was compiled out
// vtable @ 0x82055014
class cmVizVectorWhite : public cmVectorUnary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70 (was GetVector)
};

// passes a on; its debug drawing was compiled out
// vtable @ 0x8205506C
class cmVizVectorBlue : public cmVectorUnary {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70 (was GetVector)
};

// passes the first port on; its debug drawing was compiled out
// vtable @ 0x820557A4
class cmVizVectorSpline : public cmNaryOperator<9> {
public:
    void EvaluateVector(cmVec4* pOut) override;             // @ 0x8227AC70 (was GetVector)
    void RegisterPorts() override;                          // @ 0x82262288
};

}  // namespace rage
