/**
 * creature_resource.cpp - finishes a creature that was loaded as a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A player's creature with its model, clips and controllers is one resource
 * file. The constructor of pongCreature is the start: it runs over all loaded objects,
 * see rage/data/resource_map.hpp.
 */

#include "game/player/pong_blender.hpp"
#include "anim/pcr_anim_events.hpp"
#include "anim/pong_blender_resource.hpp"
#include "creature_internal.hpp"
#include "graphics/grc_texture.hpp"
#include "look_at_driver.hpp"
#include "game/pong_drawable.hpp"
#include "physics/frag_type_child.hpp"
#include "pong_creature.hpp"
#include "pong_creature_inst.hpp"
#include "pong_hair_data.hpp"
#include "pong_mover.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/ik_solver.hpp"
#include "rage/data/resource_map.hpp"

using rage::Relocate;
using rage::RelocateObject;

namespace {

/** Relocates a pointer to an object without a constructor in the port and restores the object. */
template <typename T, typename Restore>
void RelocateWith(T*& pointer, const rage::ResourceMap& map, Restore restore) {
    Relocate(pointer, map);
    if (pointer != nullptr) {
        restore(pointer);
    }
}

}  // namespace

// ── The type ────────────────────────────────────────────────────────────────

/** pongAnimationInfo::pongAnimationInfo @ 0x820C8858 | size: 0x7C */
pongAnimationInfo::pongAnimationInfo(const rage::ResourceMap& map) : m_clip(m_clip) {
    RelocateObject(m_clip, map);
}

/** pongCreatureType::pongCreatureType @ 0x820C30F8 | size: 0x1C0 */
pongCreatureType::pongCreatureType(const rage::ResourceMap& map)
    : m_clipCount(m_clipCount),
      m_clips(m_clips),
      m_clipsByName(  // @ 0x820C3700
          map, [](const rage::ResourceMap& map, const char*& name) { Relocate(name, map); },
          [](const rage::ResourceMap& map, pongAnimationInfo*& clip) { Relocate(clip, map); }),
      m_drawable(m_drawable),
      m_fragType(m_fragType),
      m_pSkeletonData(m_pSkeletonData),
      m_textures(m_textures) {
    if (m_clips != nullptr) {
        Relocate(m_clips, map);
        for (int i = 0; i < m_clipCount; ++i) {
            new (&m_clips[i]) pongAnimationInfo(map);
        }
    }
    RelocateObject(m_textures, map);
    RelocateObject(m_drawable, map);
    m_drawable->CreateBoneBuffers();
    RelocateWith(m_fragType, map, [&map](void* type) {
        rage::fragType_ResourceConstruct(static_cast<rage::fragType*>(type), &map);
    });
    Relocate(m_pSkeletonData, map);
}

// ── The creature ────────────────────────────────────────────────────────────

/** @ 0x820C8778 | size: 0xDC */
static void RestoreIkSolvers(const rage::ResourceMap& map, rage::crIKSolverSet*& solvers) {
    RelocateObject(solvers, map);
}

/** @ 0x820C8698 | size: 0xDC */
static void RestoreLookAtController(const rage::ResourceMap& map, pongLookAtController*& controller) {
    RelocateObject(controller, map);
}

/** pongCreature::pongCreature @ 0x820C8138 | size: 0x4E0 */
pongCreature::pongCreature(const rage::ResourceMap& map) : phUpdateObject(map) {

    // The fourth lanes of the first three rows keep what was loaded.
    for (int row = 0; row < 3; ++row) {
        for (int column = 0; column < 3; ++column) {
            m_pendingTeleport.m_matrix[row * 4 + column] = row == column ? 1.0f : 0.0f;
        }
    }
    for (int lane = 0; lane < 4; ++lane) {
        m_pendingTeleport.m_matrix[12 + lane] = 0.0f;
    }
    m_pendingTeleport.m_resetSimulated = 0;
    m_pendingTeleport.m_skipInstance = 0;
    m_pendingTeleport.m_wait = 0;

    Relocate(m_pClothObjects, map);
    if (m_lookAtDriver != nullptr) {   // characters of low detail have none
        RelocateWith(m_lookAtDriver, map, [](pongLookAtDriver* driver) { new (driver) pongLookAtDriver; });
        pongLookAtDriver::VirtualConstructFromPtr(map, m_lookAtDriver);
    }
    RestoreLookAtController(map, m_lookAtController);
    Relocate(m_pReservedMemory, map);
    RelocateObject(m_type, map);
    RelocateObject(m_instance, map);
    RelocateObject(m_mover, map);
    RelocateObject(m_skeleton, map);
    RelocateObject(m_ikBody, map);
    RestoreIkSolvers(map, m_ikSolvers);
    RelocateObject(m_blender, map);
    RelocateObject(m_animObserver, map);
    Relocate(m_blendShapeController, map);
    RelocateObject(m_hairData, map);
    for (float (*&matrices)[16] : m_skinMatrices) {
        Relocate(matrices, map);
    }
    Relocate(m_headBone, map);
}
