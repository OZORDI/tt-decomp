/**
 * cm_logic_factories.cpp — factories for the comparison and logic operators
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each allocates one default-constructed operator and returns it, or null if
 * there is no memory. The classes are in src/rage/misc/rage_cm_math.hpp and
 * rage_cm_state.hpp.
 */

#include "cm_factory_support.hpp"

#include "rage/misc/rage_cm.hpp"

void* cmOperatorCtor_cmEquals() { return cmCreateOperator<rage::cmEquals>(); }                 // @ 0x82266698 | size: 0x94
void* cmOperatorCtor_cmGreaterThan() { return cmCreateOperator<rage::cmGreaterThan>(); }       // @ 0x82266730 | size: 0x94
void* cmOperatorCtor_cmLessThan() { return cmCreateOperator<rage::cmLessThan>(); }             // @ 0x822667C8 | size: 0x94
void* cmOperatorCtor_cmOr() { return cmCreateOperator<rage::cmOr>(); }                         // @ 0x82266860 | size: 0x94
void* cmOperatorCtor_cmXor() { return cmCreateOperator<rage::cmXor>(); }                       // @ 0x822668F8 | size: 0x94
void* cmOperatorCtor_cmAnd() { return cmCreateOperator<rage::cmAnd>(); }                       // @ 0x82266990 | size: 0x94
void* cmOperatorCtor_cmNot() { return cmCreateOperator<rage::cmNot>(); }                       // @ 0x82266A28 | size: 0x8C
