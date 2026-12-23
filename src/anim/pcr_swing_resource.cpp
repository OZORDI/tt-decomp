/**
 * pcr_swing_resource.cpp - the swings as they come out of a creature's resource file
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The constructors that take a rage::ResourceMap run over the loaded image and
 * keep its values. The links between the XML nodes are not in the file, so
 * every owner makes its entries its children again.
 */

#include "pcr_swing.hpp"
#include "pcr_swing_blender.hpp"

#include <new>

using rage::Relocate;

extern "C" void rage_free(void* memory);                 // @ 0x820C00C0
extern "C" void nop_8240E6D0(const char* format, ...);  // @ 0x8240E6D0, empty in the retail build

namespace {

constexpr uint32_t kSolverVtable = 0x82028964;

/** Finds the entries again and constructs them. */
template <class T> void RestoreEntries(AnimArray<T*>& entries, const rage::ResourceMap& map) {
    for (int i = 0; i < entries.m_count; ++i) {
        rage::RelocateObject(entries.m_data[i], map);
    }
}

template <class T> void AppendEntries(const AnimArray<T*>& entries, xmlNode* parent) {
    for (int i = 0; i < entries.m_count; ++i) {
        entries.m_data[i]->AppendTo(parent);
    }
}

}  // namespace

/** pcrSwingBlend::pcrSwingBlend @ 0x820DC428 | size: 0xBC (was pcrSwingBlend_ctor_C428) */
pcrSwingBlend::pcrSwingBlend(const rage::ResourceMap& map) {
    for (AnimClip*& clip : m_clips) {
        Relocate(clip, map);
    }
}

/** pcrSwingSpace::pcrSwingSpace @ 0x820E9F98 | size: 0x21C (was pcrSwingBlend_9F98_fw) */
pcrSwingSpace::pcrSwingSpace(const rage::ResourceMap& map) : m_clips(map), m_blends(map) {
    Relocate(m_unk10, map);
    for (int i = 0; i < m_clips.m_count; ++i) {
        Relocate(m_clips.m_data[i], map);
    }
    for (int i = 0; i < m_blends.m_count; ++i) {
        rage::RelocateObject(m_blends.m_data[i], map);
        m_blends.m_data[i]->AppendTo(this);
    }
}

/** pcrSwingSet::pcrSwingSet @ 0x820EB210 | size: 0x224 (was ph_ctor_B210) */
pcrSwingSet::pcrSwingSet(const rage::ResourceMap& map) : m_swings(map) {
    Relocate(m_name, map);
    RestoreEntries(m_swings, map);
    Relocate(m_space, map);    // the pcrSwingSpaceMgr constructs it
    AppendEntries(m_swings, this);
}

/** pcrSwingMissData::pcrSwingMissData @ 0x820E8490 | size: 0x218 (was crAnimDofFloat_8490_w) */
pcrSwingMissData::pcrSwingMissData(const rage::ResourceMap& map) : m_ranges(map) {
    Relocate(m_clip, map);
    rage::RelocateObject(m_path, map);
    for (int i = 0; i < m_ranges.m_count; ++i) {
        pcrSwingMissRange*& range = m_ranges.m_data[i];
        Relocate(range, map);
        switch (range->m_type) {
        case pcrSwingMissRange::kSphere:
            new (range) pcrSwingMissRangeSphere;
            break;
        case pcrSwingMissRange::kHeading:
            new (range) pcrSwingMissRangeHeading;
            break;
        default:
            nop_8240E6D0("Unknown SwingMissRange type (%d)", range->m_type);
            break;
        }
        range->AppendTo(this);
    }
}

/** pcrSwingMissSet::pcrSwingMissSet @ 0x820E7B10 | size: 0x184 (was crAnimDofFloat_7B10_w) */
pcrSwingMissSet::pcrSwingMissSet(const rage::ResourceMap& map) : m_misses(map) {
    RestoreEntries(m_misses, map);
    AppendEntries(m_misses, this);
}

/** pcrSwingAbortSet::pcrSwingAbortSet @ 0x820E9648 | size: 0x1BC (was ph_ctor_9648) */
pcrSwingAbortSet::pcrSwingAbortSet(const rage::ResourceMap& map) : m_aborts(map) {
    RestoreEntries(m_aborts, map);
    AppendEntries(m_aborts, this);
}

/** pcrSwingSolver::pcrSwingSolver @ 0x820D9E70 | size: 0x2FC (was ph_9E70) */
pcrSwingSolver::pcrSwingSolver(const rage::ResourceMap& map) :
    vtable(reinterpret_cast<void**>(static_cast<uintptr_t>(kSolverVtable))), m_sets(map), m_missSets(map),
    m_abortSets(map) {
    Relocate(m_unk004, map);
    Relocate(m_unk008, map);
    m_plan.Construct();
    for (SwingPlan& plan : m_unk1C0) {
        plan.Construct();
    }
    xmlRoot::Restore(map, m_root);
    RestoreEntries(m_sets, map);
    RestoreEntries(m_missSets, map);
    RestoreEntries(m_abortSets, map);
    for (SwingPlan& plan : m_unk1C0) {
        plan.Construct();
    }
    LinkSets();
}

/**
 * pcrSwingSolver::~pcrSwingSolver @ 0x820D7E68 | size: 0xD8
 *
 * The original also destroys the three plans; they are XML nodes without links,
 * so nothing happens.
 */
pcrSwingSolver* pcrSwingSolver::DeletingDestructor(int flags) {
    for (void* const array : {static_cast<void*>(m_abortSets.m_capacity != 0 ? m_abortSets.m_data : nullptr),
                              static_cast<void*>(m_missSets.m_capacity != 0 ? m_missSets.m_data : nullptr),
                              static_cast<void*>(m_sets.m_capacity != 0 ? m_sets.m_data : nullptr)}) {
        rage_free(array);
    }
    m_tree.~XmlTree();
    rage_free(m_unk008);
    rage_free(m_unk004);
    if (flags & 1) {
        rage_free(this);
    }
    return this;
}

/** pcrSwingSolver::LinkSets @ 0x820D9C70 | size: 0x1FC (was LocomotionStateAnim_9C70_p46) */
void pcrSwingSolver::LinkSets() {
    m_tree.m_pRoot = m_root;
    AppendEntries(m_sets, m_root);
    AppendEntries(m_missSets, m_root);
    AppendEntries(m_abortSets, m_root);
}

/** pcrSwingBlender::pcrSwingBlender @ 0x820DB458 | size: 0xA4 (was crAnimDofFloat_B458_2h) */
pcrSwingBlender::pcrSwingBlender(const rage::ResourceMap& map) : m_frame(map), m_blendFrame(map) {
    Relocate(m_creature, map);
}
