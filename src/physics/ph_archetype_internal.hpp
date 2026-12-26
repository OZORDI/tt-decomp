/**
 * ph_archetype_internal.hpp — declarations shared by ph_archetype.cpp and
 * ph_archetype_mgr.cpp. Private to src/physics.
 */
#pragma once

#include "rage/debug_log.h"
#include "rage/fiStreamBuf.h"
#include "ph_archetype.hpp"

#include "rage/fiAssetManager.hpp"
#include "rage/rage_allocator.h"
#include "physics/ph_math.hpp"

#include <stdint.h>


/** Allocates and constructs an archetype; null for an unknown type or without memory. */
rage::phArchetype* phArchetype_CreateByType(int type);

