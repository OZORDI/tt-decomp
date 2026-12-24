/**
 * pong_blender_resource.hpp - the animations of a player as they come out of a resource
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include "rage/animation/anim_frame.hpp"
#include "rage/at_array.hpp"
#include "rage/data/dat_base.hpp"
#include "rage/data/resource_map.hpp"

struct pcrSwingSpace;

/** Owns the swing spaces that the swing sets use (vtable @ 0x82028CCC). */
struct pcrSwingSpaceMgr : rage::datBase {
    /** For an object that was loaded as a resource. @ 0x820DE578 */
    explicit pcrSwingSpaceMgr(const rage::ResourceMap& map);
    ~pcrSwingSpaceMgr() override;  // [0] @ 0x820DE500

    atArray<pcrSwingSpace*> m_spaces;  // +0x04
};

/** Finishes a pongBlender that was loaded as a resource. @ 0x820CE658 */
void pongBlender_Restore(void* blender, const rage::ResourceMap& map);
