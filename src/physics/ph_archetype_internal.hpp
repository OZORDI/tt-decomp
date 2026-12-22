/**
 * ph_archetype_internal.hpp — declarations shared by ph_archetype.cpp and
 * ph_archetype_mgr.cpp. Private to src/physics.
 */
#pragma once

#include "ph_archetype.hpp"

#include <stdint.h>

extern int   phBound_Release(void* bound, int destroyAtZero);  // drops one bound reference @ 0x8228CEE0 (was ph_CEE0)
extern "C" void* rage_Alloc(uint32_t byteCount);           // operator new @ 0x820DEC88 (was xe_EC88)
extern "C" void  nop_8240E6D0(const char* format, ...);  // debug output, empty in this build

extern uint8_t  g_phBoundRefCounting;  // @ 0x826064E1
extern "C" uint32_t g_phCollisionFlags;    // @ 0x825C48E8

struct fiAssetManager;
extern fiAssetManager g_assetManager;  // @ 0x825D0080
extern "C" void* fiStreamBuf_OpenAll(void* assetManager, const char* name, const char* extension, int unknown,
                                     int unknown2);  // @ 0x822E3040
extern void fiStreamBuf_Close(void* stream);         // closes the stream @ 0x822E3B38 (was rage_obj_finalize_3B38)

/** Allocates and constructs an archetype; null for an unknown type or without memory. */
rage::phArchetype* phArchetype_CreateByType(int type);

const float* phBound_CalcInertia(const void* bound, float mass, float* out);

// In ph_math.cpp
void phVec3_LimitAspectRatio(float* vector);                                         // @ 0x824119A0
void phVec3_InvertSafe(float* out, const float* vector);                             // @ 0x82296CA8
void phMatrix33_ScaleInFrame(const float* matrix, const float* scale, float* out);   // @ 0x82411A68
void phMatrix33_Multiply(float* out, const float* a, const float* b);                // @ 0x820D4F88
