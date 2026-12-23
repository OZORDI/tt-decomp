/**
 * pong_blender_resource.cpp - the animations of a player as they come out of a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The rest of pongBlender is in game/player/pong_blender.cpp, where the object
 * is called pongPlayerState. This file only needs the objects that it owns.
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

// TODO: the resource constructors of these three classes are not decompiled.
extern void pcrSwingSolver_Restore(pcrSwingSolver* solver, const rage::ResourceMap& map);     // @ 0x820D9E70
extern void pcrSwingBlender_Restore(pcrSwingBlender* blender, const rage::ResourceMap& map);  // @ 0x820DB458
extern void pcrSwingSpace_Restore(pcrSwingSpace* space, const rage::ResourceMap& map);        // @ 0x820E9F98

namespace {

constexpr uint32_t kBlenderVtable = 0x82028254;
constexpr uint32_t kBlenderVtable2 = 0x82028260;  // of the second base, the message sink

/** What the object at +0x98 is has not been found out. */
struct BlenderUnk98 {
    void*   m_unk00;    // +0x00
    void*   m_unk04;    // +0x04
    uint8_t m_pad08[4];  // +0x08
    void*   m_unk0C;    // +0x0C
};

struct BlenderLayout {
    uint32_t                   m_vtable;             // +0x00
    uint32_t                   m_vtable2;            // +0x04
    uint8_t                    m_pad08[0x10];        // +0x08
    void*                      m_unk18;              // +0x18
    void*                      m_unk1C;              // +0x1C
    AnimFrame                  m_frames[4];          // +0x20
    pcrSwingSpaceMgr*          m_swingSpaces;        // +0x60
    pcrSwingSolver*            m_solvers[5];         // +0x64
    uint8_t                    m_pad78[4];           // +0x78
    pcrSwingBlender*           m_swingBlender;       // +0x7C
    pcrServeBlender*           m_serveBlender;       // +0x80
    pcrFaceAnimBlender*        m_faceBlender;        // +0x84
    pcrJunkSwingBlender*       m_junkSwingBlender;   // +0x88
    pcrEmoteBlender*           m_emoteBlender;       // +0x8C
    pcrPostPointBlender*       m_postPointBlender;   // +0x90
    pongLocomotionController*  m_locomotion;         // +0x94
    BlenderUnk98*              m_unk98;              // +0x98
    AnimFrame*                 m_unk9C;              // +0x9C
};

/** @ 0x820CEB78 | size: 0xDC */
void RestoreUnk98(const rage::ResourceMap& map, BlenderUnk98*& object) {
    Relocate(object, map);
    if (object != nullptr) {
        Relocate(object->m_unk04, map);
        Relocate(object->m_unk0C, map);
        Relocate(object->m_unk00, map);
    }
}

}  // namespace

/** pcrSwingSpaceMgr::pcrSwingSpaceMgr @ 0x820DE578 | size: 0xC8 */
pcrSwingSpaceMgr::pcrSwingSpaceMgr(const rage::ResourceMap& map) : m_spaces(map) {
    for (int i = 0; i < m_spaces.m_count; ++i) {
        Relocate(m_spaces.m_data[i], map);
        if (m_spaces.m_data[i] != nullptr) {
            pcrSwingSpace_Restore(m_spaces.m_data[i], map);
        }
    }
}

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
        Relocate(solver, map);
        if (solver != nullptr) {
            pcrSwingSolver_Restore(solver, map);
        }
    }
    Relocate(self->m_swingBlender, map);
    if (self->m_swingBlender != nullptr) {
        pcrSwingBlender_Restore(self->m_swingBlender, map);
    }
    RelocateObject(self->m_serveBlender, map);
    RelocateObject(self->m_faceBlender, map);
    RelocateObject(self->m_junkSwingBlender, map);
    RelocateObject(self->m_emoteBlender, map);
    RelocateObject(self->m_postPointBlender, map);
    Relocate(self->m_unk18, map);
    Relocate(self->m_unk1C, map);
    RelocateObject(self->m_locomotion, map);
    RestoreUnk98(map, self->m_unk98);
    RelocateObject(self->m_unk9C, map);
}
