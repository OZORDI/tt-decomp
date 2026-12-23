/**
 * creature_resource.cpp - finishes a creature that was loaded as a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A player's creature with its model, clips and controllers is one resource
 * file. pongCreature::Restore is the start: it runs over all loaded objects,
 * see rage/data/resource_map.hpp.
 */

#include "anim/pcr_anim_events.hpp"
#include "creature_internal.hpp"
#include "graphics/grc_texture.hpp"
#include "look_at_driver.hpp"
#include "pong_creature.hpp"
#include "pong_creature_inst.hpp"
#include "pong_hair_data.hpp"
#include "pong_mover.hpp"
#include "rage/animation/anim_frame.hpp"
#include "rage/animation/ik_body.hpp"
#include "rage/data/resource_map.hpp"

using rage::Relocate;
using rage::RelocateObject;

/** TODO: not decompiled. The resource constructor of the drawable. @ 0x82224AD8 */
extern void pongDrawable_Restore(void* drawable, const rage::ResourceMap& map);
/** TODO: not decompiled. Creates vertex buffers for a skeleton with more than one bone. @ 0x8225C9E8 */
extern void rmcDrawable_CreateSkinBuffers(void* drawable);
/** TODO: not decompiled. The resource constructor of rage::fragType. @ 0x8211BD60 */
extern void fragType_Restore(void* type, const rage::ResourceMap& map);
/** TODO: the resource constructor of pongBlender. @ 0x820CE658 */
extern void pongBlender_Restore(void* blender, const rage::ResourceMap& map);

namespace {

constexpr uint32_t kDatBaseVtable = 0x820276C4;
constexpr uint32_t kUpdateObjectVtable = 0x82027AC0;
constexpr uint32_t kCreatureVtable = 0x82027AFC;
constexpr uint32_t kCreatureUpdateVtable = 0x82027B08;
constexpr uint32_t kLookAtDriverVtable = 0x82028014;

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
      m_buckets(m_buckets),
      m_bucketCount(m_bucketCount),
      m_entryCount(m_entryCount),
      m_drawable(m_drawable),
      m_unk18(m_unk18),
      m_unk1C(m_unk1C),
      m_textures(m_textures) {
    rage::RelocateHashMap(m_buckets, m_bucketCount, map, [&map](CreatureClipNode* node) {  // @ 0x820C3700
        Relocate(node->m_name, map);
        Relocate(node->m_entry, map);
    });
    Relocate(m_clips, map);
    for (int i = 0; i < m_clipCount; ++i) {
        new (&m_clips[i]) pongAnimationInfo(map);
    }
    RelocateObject(m_textures, map);
    RelocateWith(m_drawable, map, [&map](void* drawable) { pongDrawable_Restore(drawable, map); });
    rmcDrawable_CreateSkinBuffers(m_drawable);
    RelocateWith(m_unk18, map, [&map](void* type) { fragType_Restore(type, map); });
    Relocate(m_unk1C, map);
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

/** pongCreature::Restore @ 0x820C8138 | size: 0x4E0 (the resource constructor) */
void pongCreature::Restore(const rage::ResourceMap& map) {
    SetVtable(this, kDatBaseVtable);
    phDemoObject_Restore(&m_update, map);
    SetVtable(&m_update, kUpdateObjectVtable);
    SetVtable(this, kCreatureVtable);
    SetVtable(&m_update, kCreatureUpdateVtable);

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

    Relocate(m_unk160, map);
    RelocateWith(m_lookAtDriver, map, [](pongLookAtDriver* driver) { SetVtable(driver, kLookAtDriverVtable); });
    pongLookAtDriver::VirtualConstructFromPtr(map, m_lookAtDriver);
    RestoreLookAtController(map, m_lookAtController);
    Relocate(m_unkFC, map);
    RelocateObject(m_type, map);
    RelocateWith(m_instance, map, [&map](pongCreatureInst* instance) { instance->Restore(map); });
    RelocateWith(m_mover, map, [&map](pongMover* mover) { mover->InitFromResource(map); });
    RelocateObject(m_skeleton, map);
    RelocateObject(m_ikBody, map);
    RestoreIkSolvers(map, m_ikSolvers);
    RelocateWith(m_animBlock, map, [&map](void* blender) { pongBlender_Restore(blender, map); });
    RelocateObject(m_animObserver, map);
    Relocate(m_unk100, map);
    RelocateObject(m_hairData, map);
    for (float (*&matrices)[16] : m_skinMatrices) {
        Relocate(matrices, map);
    }
    Relocate(m_headBone, map);
}
