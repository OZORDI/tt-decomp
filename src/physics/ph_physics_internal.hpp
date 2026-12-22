/**
 * ph_physics_internal.hpp — declarations shared by the files split out of
 * ph_physics.cpp (ph_physics, ph_math, ph_collision, ph_simulator and
 * ph_vtable_thunks). Private to src/physics.
 */
#pragma once

#include "ph_physics.hpp"
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

// Preserve the C linkage inherited by the function-local declaration below.
extern "C" void* rage_alloc(uint32_t size);

// Dependencies used by this implementation group.


extern "C" uint16_t g_phDefaultStatusId;

extern void* ph_A330(void* object, uint32_t flags);

extern void ph_E1E8(void* object);

extern void aud_1498(void* obj);

extern void aud_6A20_wrap_6A20(void* obj);

extern void atSingleton_8A48_p42(void* obj);

extern void strncpy(char*, const char*, int);

extern const float g_floatOne;

extern const float g_floatZero;

extern const uint32_t g_phStateTransitionTable[];

