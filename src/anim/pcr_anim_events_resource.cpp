/**
 * pcr_anim_events_resource.cpp - restores the events of animation clips after loading
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The events of a creature come from its resource file. These constructors run
 * over the loaded objects; see rage/data/resource_map.hpp. The links between
 * the XML nodes are not in the file, so the tree is built again.
 */

#include "anim/pcr_anim_events.hpp"

#include "rage/data/resource_map.hpp"
#include "rage/memory/alternate_allocator.hpp"

#include <cstdint>
#include <cstdlib>
#include <cstring>

extern "C" void nop_8240E6D0(const char* format, ...);                           // debug output, empty in this build
extern "C" void rage_free(void* ptr);                                            // @ 0x820C00C0
extern uint16_t GetMessageIdFromName(const char* messageName);                   // @ 0x8225EA68  0 for an unknown name
extern void* atHashMap_FindByStringObject(void* table, const char* const* key);  // @ 0x820CF950

using rage::Relocate;

// ── Events ──────────────────────────────────────────────────────────────────

/** pcrAnimEvent::pcrAnimEvent @ 0x820DE8A8 | size: 0xBC */
pcrAnimEvent::pcrAnimEvent(const rage::ResourceMap& map)
    : m_kind(m_kind),
      m_frames(m_frames),
      m_frameCount(m_frameCount),
      m_frameCapacity(m_frameCapacity),
      m_phases(m_phases),
      m_phaseCount(m_phaseCount),
      m_phaseCapacity(m_phaseCapacity),
      m_clip(m_clip) {
    Relocate(m_frames, map);
    Relocate(m_phases, map);
    Relocate(m_clip, map);
}

/** pcrAnimEventMsg::pcrAnimEventMsg @ 0x820EC0D8 | size: 0x80 */
pcrAnimEventMsg::pcrAnimEventMsg(const rage::ResourceMap& map) : pcrAnimEvent(map), m_messageName(m_messageName) {
    Relocate(m_messageName, map);
    m_messageId = GetMessageIdFromName(m_messageName);
}

pcrAnimEventMsg_s::pcrAnimEventMsg_s(const rage::ResourceMap& map) : pcrAnimEventMsg(map), m_payload(m_payload) {
    Relocate(m_payload, map);
}

/** pcrAnimEvent::Restore @ 0x820DEB38 | size: 0x14C */
void pcrAnimEvent::Restore(const rage::ResourceMap& map, pcrAnimEvent* event) {
    switch (event->m_kind) {
        case kEventFootContact:
            new (event) pcrAnimEventFootContact(map);
            break;
        case kEventFootScuff:
            new (event) pcrAnimEventFootScuff(map);
            break;
        case kEventFootStep:
            new (event) pcrAnimEventFootStep(map);
            break;
        case kEventFootStomp:
            new (event) pcrAnimEventFootStomp(map);
            break;
        case kEventMsg:
            new (event) pcrAnimEventMsg(map);
            break;
        case kEventMsgStr:
            new (event) pcrAnimEventMsg_s(map);
            break;
        default:
            nop_8240E6D0("Unknown AnimEvent type (%d)", event->m_kind);
            break;
    }
}

// ── The events of one clip ──────────────────────────────────────────────────

/** pcrAnimObserved::pcrAnimObserved @ 0x820CF598 | size: 0x190. The events keep their order in the array. */
pcrAnimObserved::pcrAnimObserved(const rage::ResourceMap& map)
    : m_isExclusive(m_isExclusive),
      m_animName(m_animName),
      m_events(m_events),
      m_eventCount(m_eventCount),
      m_eventCapacity(m_eventCapacity) {
    Relocate(m_animName, map);
    Relocate(m_events, map);
    for (int i = 0; i < m_eventCount; ++i) {
        Relocate(m_events[i], map);
        pcrAnimEvent::Restore(map, m_events[i]);
        AppendChild(m_events[i]);
    }
}

// ── One event file ──────────────────────────────────────────────────────────

/** pcrAnimObserverHash::pcrAnimObserverHash @ 0x820CF778 | size: 0xD0 */
pcrAnimObserverHash::pcrAnimObserverHash(const rage::ResourceMap& map)
    : m_name(m_name), m_observedByClip(m_observedByClip), m_root(m_root) {
    Relocate(m_name, map);
    rage::RelocateHashMap(m_observedByClip.m_buckets, m_observedByClip.m_bucketCount, map, [&map](Node* node) {
        Relocate(node->m_clipName, map);
        rage::RelocateObject(node->m_observed, map);
    });
    m_tree.m_pVtable = reinterpret_cast<void*>(static_cast<uintptr_t>(0x8203A928));
    xmlRoot::Restore(map, m_root);
    RebuildTree();
}

/** Order of two map nodes by clip name, for qsort. @ 0x820CF0B8 */
static int CompareClipNames(const void* left, const void* right) {
    const auto* a = *static_cast<pcrAnimObserverHash::Node* const*>(left);
    const auto* b = *static_cast<pcrAnimObserverHash::Node* const*>(right);
    return std::strcmp(a->m_clipName, b->m_clipName);
}

/** pcrAnimObserverHash::RebuildTree @ 0x820CF0F0 | size: 0x2B8 */
void pcrAnimObserverHash::RebuildTree() {
    if (m_root == nullptr) {
        return;
    }
    m_tree.m_pRoot = m_root;

    Node** nodes;  // the original makes room for one node per bucket, not per entry
    {
        AlternateAllocatorScope useAlternate;
        nodes = new Node*[m_observedByClip.m_bucketCount];
    }
    int count = 0;
    for (int i = 0; i < m_observedByClip.m_bucketCount; ++i) {
        for (Node* node = m_observedByClip.m_buckets[i]; node != nullptr; node = node->m_next) {
            nodes[count++] = node;
        }
    }
    qsort(nodes, count, sizeof(Node*), CompareClipNames);
    for (int i = 0; i < count; ++i) {
        // The original looks each value up again, although it is in the node.
        const char* const* clipName = &nodes[i]->m_clipName;
        m_root->AppendChild(*static_cast<pcrAnimObserved**>(atHashMap_FindByStringObject(&m_observedByClip, clipName)));
    }
    {
        AlternateAllocatorScope useAlternate;
        delete[] nodes;
    }
}

// ── The observer ────────────────────────────────────────────────────────────

/** pcrAnimObserver::pcrAnimObserver @ 0x820CF848 | size: 0x108 */
pcrAnimObserver::pcrAnimObserver(const rage::ResourceMap& map)
    : m_playerIndex(m_playerIndex),
      m_creature(m_creature),
      m_files(m_files),
      m_fileCount(m_fileCount),
      m_fileCapacity(m_fileCapacity) {
    Relocate(m_files, map);
    Relocate(m_creature, map);
    for (int i = 0; i < m_fileCount; ++i) {
        rage::RelocateObject(m_files[i], map);
    }
}
