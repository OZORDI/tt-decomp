/**
 * pong_blender_resource.cpp - the animations of a player as they come out of a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The rest of pongBlender is in game/player/pong_blender.cpp.
 */

#include "pong_blender_resource.hpp"

#include "game/creature/creature_internal.hpp"
#include "game/creature/locomotion_controller.hpp"
#include "game/player/pong_blender.hpp"
#include "pcr_anim_blenders.hpp"
#include "pcr_face_anim_blender.hpp"
#include "pcr_serve_blender.hpp"
#include "pcr_swing.hpp"
#include "pcr_swing_blender.hpp"

using rage::Relocate;
using rage::RelocateObject;


namespace {

/** @ 0x820CEB78 | size: 0xDC */
void RestoreBodyPartFilter(const rage::ResourceMap& map, AnimBoneSlotWeightFilter*& object) {
    Relocate(object, map);
    if (object != nullptr) {
        Relocate(object->m_slotOfBone, map);
        Relocate(object->m_slotWeights, map);
        Relocate(object->m_skeleton, map);
    }
}

}  // namespace

/** pcrSwingSpaceMgr::pcrSwingSpaceMgr @ 0x820DE578 | size: 0xC8 */
pcrSwingSpaceMgr::pcrSwingSpaceMgr(const rage::ResourceMap& map) : m_spaces(map) {
    for (int i = 0; i < m_spaces.GetCount(); ++i) {
        RelocateObject(m_spaces[i], map);
    }
}

/** pcrSwingSpaceMgr::~pcrSwingSpaceMgr @ 0x820DE500 | size: 0x78 */
pcrSwingSpaceMgr::~pcrSwingSpaceMgr() {}

/** pongBlender::pongBlender @ 0x820CE658 | size: 0x518 */
pongBlender::pongBlender(const rage::ResourceMap& map) : m_frame(map), m_emoteFrame(map), m_keptFrame(map), m_blendFrame(map) {
    RelocateObject(m_swingSpaces, map);
    for (pcrSwingSolver*& solver : m_swingSolvers) {
        RelocateObject(solver, map);
    }
    RelocateObject(m_swingBlender, map);
    RelocateObject(m_serveBlender, map);
    RelocateObject(m_faceBlender, map);
    RelocateObject(m_junkSwingBlender, map);
    RelocateObject(m_emoteBlender, map);
    RelocateObject(m_postPointBlender, map);
    Relocate(m_pReservedBeforeSkeleton, map);
    Relocate(m_skeleton, map);
    RelocateObject(m_locomotion, map);
    RestoreBodyPartFilter(map, m_bodyPartFilter);
    RelocateObject(m_extraFrame, map);
}
