/**
 * pong_blender_resource.cpp - the animations of a player as they come out of a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The rest of pongBlender is in game/player/pong_blender.cpp, where the object
 * is called pongBlender. This file only needs the objects that it owns.
 */

#include "pong_blender_resource.hpp"

#include "game/creature/creature_internal.hpp"
#include "game/creature/locomotion_controller.hpp"
#include "pcr_anim_blenders.hpp"
#include "pcr_face_anim_blender.hpp"
#include "pcr_serve_blender.hpp"
#include "pcr_swing.hpp"
#include "pcr_swing_blender.hpp"

using rage::Relocate;
using rage::RelocateObject;


namespace {

constexpr uint32_t kBlenderVtable = 0x82028254;
constexpr uint32_t kBlenderVtable2 = 0x82028260;  // of the second base, the message sink

/** AnimBoneSlotWeightFilter for the parts of the body. */
struct BodyPartFilter {
    void*   m_pSkeletonData;  // +0x00
    void*   m_pSlotOfBone;    // +0x04
    uint8_t m_skippedBeforeSlotWeights[4];  // +0x08  not described here
    void*   m_pSlotWeights;   // +0x0C
};

struct BlenderLayout {
    uint32_t                   m_vtable;             // +0x00
    uint32_t                   m_vtable2;            // +0x04
    uint8_t                    m_skippedAfterVtables[0x10];  // +0x08  not described here
    void*                      m_reservedBeforeSkeleton;  // +0x18  restored after loading, purpose unknown
    void*                      m_pSkeleton;          // +0x1C
    AnimFrame                  m_frames[4];          // +0x20
    pcrSwingSpaceMgr*          m_swingSpaces;        // +0x60
    pcrSwingSolver*            m_solvers[5];         // +0x64
    uint8_t                    m_skippedAfterSolvers[4];  // +0x78  not described here
    pcrSwingBlender*           m_swingBlender;       // +0x7C
    pcrServeBlender*           m_serveBlender;       // +0x80
    pcrFaceAnimBlender*        m_faceBlender;        // +0x84
    pcrJunkSwingBlender*       m_junkSwingBlender;   // +0x88
    pcrEmoteBlender*           m_emoteBlender;       // +0x8C
    pcrPostPointBlender*       m_postPointBlender;   // +0x90
    pongLocomotionController*  m_locomotion;         // +0x94
    BodyPartFilter*            m_bodyPartFilter;     // +0x98
    AnimFrame*                 m_extraFrame;         // +0x9C
};

/** @ 0x820CEB78 | size: 0xDC */
void RestoreBodyPartFilter(const rage::ResourceMap& map, BodyPartFilter*& object) {
    Relocate(object, map);
    if (object != nullptr) {
        Relocate(object->m_pSlotOfBone, map);
        Relocate(object->m_pSlotWeights, map);
        Relocate(object->m_pSkeletonData, map);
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

/** pongBlender_Restore @ 0x820CE658 | size: 0x518 (the resource constructor) */
void pongBlender_Restore(void* blender, const rage::ResourceMap& map) {
    BlenderLayout* const self = static_cast<BlenderLayout*>(blender);
    self->m_vtable = kBlenderVtable;
    self->m_vtable2 = kBlenderVtable2;
    for (AnimFrame& frame : self->m_frames) {
        new (&frame) AnimFrame(map);
    }
    RelocateObject(self->m_swingSpaces, map);
    for (pcrSwingSolver*& solver : self->m_solvers) {
        RelocateObject(solver, map);
    }
    RelocateObject(self->m_swingBlender, map);
    RelocateObject(self->m_serveBlender, map);
    RelocateObject(self->m_faceBlender, map);
    RelocateObject(self->m_junkSwingBlender, map);
    RelocateObject(self->m_emoteBlender, map);
    RelocateObject(self->m_postPointBlender, map);
    Relocate(self->m_reservedBeforeSkeleton, map);
    Relocate(self->m_pSkeleton, map);
    RelocateObject(self->m_locomotion, map);
    RestoreBodyPartFilter(map, self->m_bodyPartFilter);
    RelocateObject(self->m_extraFrame, map);
}
