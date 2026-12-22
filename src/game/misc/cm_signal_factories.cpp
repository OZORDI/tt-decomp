/**
 * cm_signal_factories.cpp — factories for the noise, build-option and rate operators
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Each allocates one default-constructed operator and returns it, or null if
 * there is no memory. The classes are in src/rage/misc/rage_cm_math.hpp and
 * rage_cm_state.hpp.
 */

#include "cm_factory_support.hpp"

#include "rage/misc/rage_cm.hpp"

// The original allocates 0x14 bytes for a cmDevArg, eight more than the class uses.

void* cmOperatorCtor_cmNoise() { return cmCreateOperator<rage::cmNoise>(); }                   // @ 0x82267BB8 | size: 0x78
void* cmOperatorCtor_cmVectorNoise() { return cmCreateOperator<rage::cmVectorNoise>(); }       // @ 0x82267C30 | size: 0x78
void* cmOperatorCtor_cmSphericalNoise() { return cmCreateOperator<rage::cmSphericalNoise>(); } // @ 0x82267CA8 | size: 0x78
void* cmOperatorCtor_cmGNoise() { return cmCreateOperator<rage::cmGNoise>(); }                 // @ 0x82267D20 | size: 0x78
void* cmOperatorCtor_cmVectorGNoise() { return cmCreateOperator<rage::cmVectorGNoise>(); }     // @ 0x82267D98 | size: 0x78
void* cmOperatorCtor_cmLocalRestart() { return cmCreateOperator<rage::cmLocalRestart>(); }     // @ 0x82268F08 | size: 0x78
void* cmOperatorCtor_cmDevArg() { return cmCreateOperator<rage::cmDevArg>(); }                 // @ 0x822694F0 | size: 0x78
void* cmOperatorCtor_cmInfo() { return cmCreateOperator<rage::cmInfo>(); }                     // @ 0x82269608 | size: 0x78
void* cmOperatorCtor_cmDifferential() { return cmCreateOperator<rage::cmDifferential>(); }     // @ 0x82267E10 | size: 0x8C
void* cmOperatorCtor_cmIntegrate() { return cmCreateOperator<rage::cmIntegrate>(); }           // @ 0x82268438 | size: 0xA0
