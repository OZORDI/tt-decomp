/**
 * cm_math_factories.cpp — factories for the arithmetic, trigonometric and range operators
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each allocates one default-constructed operator and returns it, or null if
 * there is no memory. The classes are in src/rage/misc/rage_cm_math.hpp and
 * rage_cm_state.hpp.
 */

#include "cm_factory_support.hpp"

#include "rage/misc/rage_cm.hpp"

void* cmOperatorCtor_cmAdd() { return cmCreateOperator<rage::cmAdd>(); }                       // @ 0x82266AB8 | size: 0x94
void* cmOperatorCtor_cmSubtract() { return cmCreateOperator<rage::cmSubtract>(); }             // @ 0x82266B50 | size: 0x94
void* cmOperatorCtor_cmMultiply() { return cmCreateOperator<rage::cmMultiply>(); }             // @ 0x82266BE8 | size: 0x94
void* cmOperatorCtor_cmDivide() { return cmCreateOperator<rage::cmDivide>(); }                 // @ 0x82266C80 | size: 0x94
void* cmOperatorCtor_cmModulo() { return cmCreateOperator<rage::cmModulo>(); }                 // @ 0x82266D18 | size: 0x94
void* cmOperatorCtor_cmMax() { return cmCreateOperator<rage::cmMax>(); }                       // @ 0x82266DB0 | size: 0x94
void* cmOperatorCtor_cmMin() { return cmCreateOperator<rage::cmMin>(); }                       // @ 0x82266E48 | size: 0x94
void* cmOperatorCtor_cmNegate() { return cmCreateOperator<rage::cmNegate>(); }                 // @ 0x82266EE0 | size: 0x8C
void* cmOperatorCtor_cmSine() { return cmCreateOperator<rage::cmSine>(); }                     // @ 0x82266F70 | size: 0x8C
void* cmOperatorCtor_cmCosine() { return cmCreateOperator<rage::cmCosine>(); }                 // @ 0x82267090 | size: 0x8C
void* cmOperatorCtor_cmArcCosine() { return cmCreateOperator<rage::cmArcCosine>(); }           // @ 0x82267000 | size: 0x8C
void* cmOperatorCtor_cmTangent() { return cmCreateOperator<rage::cmTangent>(); }               // @ 0x82267120 | size: 0x8C
void* cmOperatorCtor_cmArcTangent() { return cmCreateOperator<rage::cmArcTangent>(); }         // @ 0x822671B0 | size: 0x94
void* cmOperatorCtor_cmAbs() { return cmCreateOperator<rage::cmAbs>(); }                       // @ 0x82267248 | size: 0x8C
void* cmOperatorCtor_cmSign() { return cmCreateOperator<rage::cmSign>(); }                     // @ 0x822672D8 | size: 0x8C
void* cmOperatorCtor_cmInverse() { return cmCreateOperator<rage::cmInverse>(); }               // @ 0x82267368 | size: 0x8C
void* cmOperatorCtor_cmLerp() { return cmCreateOperator<rage::cmLerp>(); }                     // @ 0x822673F8 | size: 0x9C
void* cmOperatorCtor_cmAngleLerp() { return cmCreateOperator<rage::cmAngleLerp>(); }           // @ 0x82267498 | size: 0x9C
void* cmOperatorCtor_cmRange() { return cmCreateOperator<rage::cmRange>(); }                   // @ 0x82267538 | size: 0x9C
void* cmOperatorCtor_cmClamp() { return cmCreateOperator<rage::cmClamp>(); }                   // @ 0x822675D8 | size: 0x9C
void* cmOperatorCtor_cmAngleDiff() { return cmCreateOperator<rage::cmAngleDiff>(); }           // @ 0x82267678 | size: 0x94
void* cmOperatorCtor_cmAbsAngleDiff() { return cmCreateOperator<rage::cmAbsAngleDiff>(); }     // @ 0x82267710 | size: 0x94
void* cmOperatorCtor_cmClampRange() { return cmCreateOperator<rage::cmClampRange>(); }         // @ 0x822677A8 | size: 0x9C
void* cmOperatorCtor_cmSlowIn() { return cmCreateOperator<rage::cmSlowIn>(); }                 // @ 0x82267848 | size: 0x8C
void* cmOperatorCtor_cmSlowOut() { return cmCreateOperator<rage::cmSlowOut>(); }               // @ 0x822678D8 | size: 0x8C
void* cmOperatorCtor_cmSlowInOut() { return cmCreateOperator<rage::cmSlowInOut>(); }           // @ 0x82267968 | size: 0x8C
