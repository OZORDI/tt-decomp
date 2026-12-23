/**
 * ph_physics.hpp — Physics system class declarations
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * 43 classes from the RAGE physics subsystem (ph* prefix).
 * All vtable addresses verified against rtti_vtable_map.json.
 *
 * Sources: rtti_vtable_map | vtable_layout_map | offset_cluster_map
 *          | debug_string_field_map | rtti_class_hierarchy
 *
 * Naming conventions (RAGE engine):
 *   - Members prefixed with m_
 *   - Pointers:  m_p*
 *   - Counts:    m_n*
 *   - Flags:     m_b* (bool) or m_flags
 *   - Virtual method slots that have not yet been named retain vfn_N comments.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "ph_archetype.hpp"
#include "ph_articulated_collider.hpp"
#include "ph_collider.hpp"
#include "ph_constrained_collider.hpp"
#include "ph_inst.hpp"
#include "ph_joint.hpp"
#include "ph_object.hpp"
#include "ph_shapes.hpp"
#include "ph_soft_body.hpp"
#include "ph_update_object.hpp"
#include "ph_world.hpp"
