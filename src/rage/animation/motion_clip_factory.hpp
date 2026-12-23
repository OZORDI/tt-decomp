/**
 * motion_clip_factory.hpp - rage::mfMotionClipFactory, the clips of the motion framework
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original 32-bit layout; pointers are
 * native.
 */
#pragma once

#include "rage/animation/anim_frame.hpp"

#include <cstdint>
#include <vector>

namespace rage {

class mfMotionClip;

/** Bones that the motion framework works on. Vtable @ 0x8205A0AC. */
struct mfHierarchy {
    virtual ~mfHierarchy() = default;                // [0] @ 0x822E07B0
    virtual int GetBoneCount() const = 0;            // [1]
    virtual void FreeWork(void* unused, void** work) = 0;  // [2]
    virtual void vfn_3() = 0;                        // [3]
    virtual void vfn_4() = 0;                        // [4]
    virtual void vfn_5() = 0;                        // [5]
    virtual void vfn_6() = 0;                        // [6]
};

/** The bones of a skeleton, which it owns. Vtable @ 0x8205A0D4. */
struct mfHierarchyRAGE : mfHierarchy {
    mfHierarchyRAGE() = default;
    /** For an object that was loaded as a resource. Only in 0x820E3B70. */
    explicit mfHierarchyRAGE(const ResourceMap& map) { RelocateObject(m_skeleton, map); }
    ~mfHierarchyRAGE() override;                         // [0] @ 0x822E07F8
    int GetBoneCount() const override;                   // [1] @ 0x822E0870
    void FreeWork(void* unused, void** work) override;   // [2] @ 0x822E0880
    void vfn_3() override {}                             // [3] to [6] are empty
    void vfn_4() override {}
    void vfn_5() override {}
    void vfn_6() override {}

    AnimSkeleton* m_skeleton;  // +0x04
};

/** Memory that something of the factory works in. The names of these two are made up. */
struct mfWorkBuffer {
    ~mfWorkBuffer();  // @ 0x82125D60

    void*    m_data;     // +0x00
    int32_t  m_unk04;    // +0x04
    int32_t  m_unk08;    // +0x08
    int32_t  m_unk0C;    // +0x0C
    int32_t  m_unk10;    // +0x10
    uint8_t  m_flags;    // +0x14  0x80: m_data is owned
};
struct mfWorkBuffers {
    ~mfWorkBuffers();  // @ 0x82237A60

    mfWorkBuffer* m_buffers[3];
};
struct mfWork {
    mfWorkBuffers* m_buffers;  // +0x00
    mfWorkBuffer*  m_buffer;   // +0x04
};

/** Vtable @ 0x8204EDCC. */
struct mfMotionClipFactory {
    mfMotionClipFactory() = default;
    virtual ~mfMotionClipFactory();  // [0] @ 0x82232D68 (body 0x82232DB8)

    void Clear();                    // @ 0x82232E18

    std::vector<mfMotionClip*> m_clips;      // +0x04
    bool                       m_unk10 = true;   // +0x10
    int32_t                    m_nextClipId = 0;  // +0x14
    mfHierarchy*               m_hierarchy = nullptr;  // +0x18  of the controller that was started or updated last
    int32_t                    m_frameRate = 30;      // +0x1C  of new clips
    bool                       m_unk20 = false;       // +0x20
    mfWork*                    m_work = nullptr;      // +0x24
};

/** The only factory; created at the first call. @ 0x82232CB0 */
mfMotionClipFactory* mfMotionClipFactory_Get();

}  // namespace rage
