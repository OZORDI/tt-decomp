/**
 * motion_clip_factory.hpp - rage::mfMotionClipFactory, the clips of the motion framework
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout; pointers are
 * native.
 */
#pragma once

#include <cstdint>

namespace rage {

/** Bones that the motion framework works on. Vtable @ 0x8205A0AC. */
struct mfHierarchy {
    virtual ~mfHierarchy() = default;  // [0] @ 0x822E07B0
};

/** Vtable @ 0x8204EDCC. Its loading and unloading (0x82232D68 to 0x82232FFF) are not decompiled. */
struct mfMotionClipFactory {
    void**       m_vtable;       // +0x00
    void**       m_clipsBegin;   // +0x04  array of mfMotionClip pointers
    void**       m_clipsEnd;     // +0x08
    void**       m_clipsLimit;   // +0x0C
    bool         m_unk10;        // +0x10
    int32_t      m_unk14;        // +0x14
    mfHierarchy* m_hierarchy;    // +0x18  of the controller that was started or updated last
    int32_t      m_unk1C;        // +0x1C  30 at first
    bool         m_unk20;        // +0x20
    void*        m_unk24;        // +0x24
};

/** The only factory; created at the first call. @ 0x82232CB0 */
mfMotionClipFactory* mfMotionClipFactory_Get();

}  // namespace rage
