/**
 * motion_clip_factory.hpp - rage::mfMotionClipFactory, the clips of the motion framework
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout; pointers are
 * native.
 */
#pragma once

#include "rage/animation/anim_frame.hpp"
#include "rage/at_pool.hpp"

#include <cstdint>
#include <vector>

namespace rage {

class mfMotionClip;

/** Bones that the motion framework works on. Vtable @ 0x8205A0AC. */
struct mfHierarchy {
    virtual ~mfHierarchy() = default;                // [0] @ 0x822E07B0
    virtual int GetBoneCount() const = 0;            // [1]
    virtual void FreeWork(void* unused, void** work) = 0;  // [2]
    virtual void OnReservedAfterFreeWork() = 0;      // [3] no caller found, purpose unknown
    virtual void OnSecondReservedAfterFreeWork() = 0;  // [4] no caller found, purpose unknown
    virtual void OnThirdReservedAfterFreeWork() = 0; // [5] no caller found, purpose unknown
    virtual void OnFourthReservedAfterFreeWork() = 0;  // [6] no caller found, purpose unknown
    virtual void OnLastReserved() = 0;               // [7] no caller found, purpose unknown
};

/** The bones of a skeleton, which it owns. Vtable @ 0x8205A0D4. */
struct mfHierarchyRAGE : mfHierarchy {
    mfHierarchyRAGE() = default;
    /** For an object that was loaded as a resource. Only in 0x820E3B70. */
    explicit mfHierarchyRAGE(const ResourceMap& map) { RelocateObject(m_skeleton, map); }
    ~mfHierarchyRAGE() override;                         // [0] @ 0x822E07F8
    int GetBoneCount() const override;                   // [1] @ 0x822E0870
    void FreeWork(void* unused, void** work) override;   // [2] @ 0x822E0880
    void OnReservedAfterFreeWork() override {}           // [3] to [7] are empty
    void OnSecondReservedAfterFreeWork() override {}
    void OnThirdReservedAfterFreeWork() override {}
    void OnFourthReservedAfterFreeWork() override {}
    void OnLastReserved() override {}

    AnimSkeleton* m_skeleton;  // +0x04
};

/** Memory that something of the factory works in. The name is made up. */
struct mfWorkBuffers {
    ~mfWorkBuffers();  // @ 0x82237A60

    atLargePool* m_buffers[3];
};
struct mfWork {
    mfWorkBuffers* m_buffers;  // +0x00
    atLargePool*   m_buffer;   // +0x04
};

/** Vtable @ 0x8204EDCC. */
struct mfMotionClipFactory {
    mfMotionClipFactory() = default;
    virtual ~mfMotionClipFactory();  // [0] @ 0x82232D68 (body 0x82232DB8)

    void Clear();                    // @ 0x82232E18

    std::vector<mfMotionClip*> m_clips;                               // +0x04
    bool                       m_reservedFlagAfterClips = true;       // +0x10  purpose unknown
    int32_t                    m_nextClipId = 0;                      // +0x14
    mfHierarchy*               m_hierarchy = nullptr;                 // +0x18  of the controller used last
    int32_t                    m_frameRate = 30;                      // +0x1C  of new clips
    bool                       m_reservedFlagAfterFrameRate = false;  // +0x20  purpose unknown
    mfWork*                    m_work = nullptr;                      // +0x24
};

/** The only factory; created at the first call. @ 0x82232CB0 */
mfMotionClipFactory* mfMotionClipFactory_Get();

}  // namespace rage
