/**
 * resource_fixup.cpp - finishes animation data after a resource is loaded
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "resource_fixup.hpp"

#include "game/creature/creature_internal.hpp"

extern "C" void nop_8240E6D0(const char* format, ...);     // debug output, empty in this build
extern uint16_t GetMessageIdFromName(const char* messageName);  // @ 0x8225EA68 (was util_EA68)  0 for an unknown name

namespace {

constexpr uint32_t kJunkSwingDataVtable = 0x8202EAF4;
constexpr uint32_t kAnimObservedVtable = 0x82028354;
constexpr uint32_t kAnimEventVtable = 0x82028CE4;

/** The value of AnimEventImage::m_kind for each class. */
enum AnimEventKind : uint32_t {
    kEventFootContact = 0,
    kEventFootScuff = 1,
    kEventFootStep = 2,
    kEventFootStomp = 3,
    kEventMsg = 4,
    kEventMsg_s = 5,
    kEventKindCount = 6,
};

constexpr uint32_t kEventVtables[kEventKindCount] = {
    0x8202EC4C, 0x8202ECBC, 0x8202ED2C, 0x8202ED9C, 0x8202EE3C, 0x8202EEAC,
};

template <typename T>
T* FromAddress(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

uint32_t ToAddress(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

void RelocateIfSet(uint32_t& address, const uint32_t* relocation) {
    if (address) {
        address = RelocateAddress(address, relocation);
    }
}

}  // namespace

/**
 * pcrSwingData_ctor_B888 @ 0x820EB888 | size: 0x60
 *
 * The base class pcrSwingData (vtable @ 0x8202E9AC) is constructed first; only
 * the final vtable is stored here.
 */
void pcrSwingData_ctor_B888(void* swingData, void* relocation) {
    SwingDataImage* image = static_cast<SwingDataImage*>(swingData);
    for (uint32_t& word : image->m_unk04) {
        word = 0;
    }
    RelocateIfSet(image->m_unk10, static_cast<const uint32_t*>(relocation));
    image->m_vtable = kJunkSwingDataVtable;
}

/** LocomotionStateAnim_51A8_p46 @ 0x823851A8 | size: 0x6C */
void LocomotionStateAnim_51A8_p46(uint32_t* words, const uint32_t* relocation) {
    RelocateIfSet(words[0], relocation);
    RelocateIfSet(words[3], relocation);
}

/** LocomotionStateAnim_5340_p46 @ 0x82385340 | size: 0xA0 */
void LocomotionStateAnim_5340_p46(void* words, void* relocation) {
    uint32_t* block = static_cast<uint32_t*>(words);
    for (int i = 1; i <= 3; i++) {
        RelocateIfSet(block[i], static_cast<const uint32_t*>(relocation));
    }
}

/** pcrAnimEvent_ctor_E8A8 @ 0x820DE8A8 | size: 0xBC. The part all events share. */
static void ConstructEvent(AnimEventImage* event, const uint32_t* relocation) {
    event->m_vtable = kAnimEventVtable;
    event->m_parent = 0;
    event->m_nextSibling = 0;
    event->m_firstChild = 0;
    RelocateIfSet(event->m_frames, relocation);
    RelocateIfSet(event->m_phases, relocation);
    RelocateIfSet(event->m_clip, relocation);
}

/** pcrAnimEvent_C0D8_w @ 0x820EC0D8 | size: 0x80 */
static void ConstructMessageEvent(AnimEventImage* event, const uint32_t* relocation) {
    ConstructEvent(event, relocation);
    event->m_vtable = kEventVtables[kEventMsg];
    RelocateIfSet(event->m_messageName, relocation);
    event->m_messageId = GetMessageIdFromName(FromAddress<const char>(event->m_messageName));
}

/** pcrAnimEvent_EB38 @ 0x820DEB38 | size: 0x14C */
void pcrAnimEvent_EB38(const uint32_t* relocation, AnimEventImage* event) {
    const uint32_t kind = event->m_kind;
    if (kind >= kEventKindCount) {
        nop_8240E6D0("Unknown AnimEvent type (%d)", kind);
        return;
    }
    if (kind == kEventMsg || kind == kEventMsg_s) {
        ConstructMessageEvent(event, relocation);
    } else {
        ConstructEvent(event, relocation);
    }
    event->m_vtable = kEventVtables[kind];
    if (kind == kEventMsg_s) {
        RelocateIfSet(event->m_payload, relocation);
    }
}

/** Takes a node out of its parent's list of children. */
static void UnlinkFromParent(AnimEventImage* node) {
    const uint32_t nodeAddress = ToAddress(node);
    uint32_t* link = &FromAddress<AnimEventImage>(node->m_parent)->m_firstChild;
    while (*link != nodeAddress) {
        link = &FromAddress<AnimEventImage>(*link)->m_nextSibling;
    }
    *link = node->m_nextSibling;
}

/**
 * pongPlayer_F598_p46 @ 0x820CF598 | size: 0x190
 *
 * The project's name for it is wrong. The events become the children of the
 * node in their order in the array.
 */
AnimObservedImage* pongPlayer_F598_p46(AnimObservedImage* observed, const uint32_t* relocation) {
    observed->m_vtable = kAnimObservedVtable;
    observed->m_parent = 0;
    observed->m_nextSibling = 0;
    observed->m_firstChild = 0;
    RelocateIfSet(observed->m_animName, relocation);
    RelocateIfSet(observed->m_events, relocation);

    uint32_t* const events = FromAddress<uint32_t>(observed->m_events);
    for (int i = 0; i < observed->m_eventCount; ++i) {
        RelocateIfSet(events[i], relocation);
        AnimEventImage* const event = FromAddress<AnimEventImage>(events[i]);
        pcrAnimEvent_EB38(relocation, event);
        if (events[i] == ToAddress(observed)) {
            continue;
        }

        if (event->m_parent != 0) {
            UnlinkFromParent(event);
        }
        event->m_nextSibling = 0;
        event->m_parent = ToAddress(observed);
        uint32_t* link = &observed->m_firstChild;
        while (*link != 0) {
            link = &FromAddress<AnimEventImage>(*link)->m_nextSibling;
        }
        *link = events[i];
    }
    return observed;
}
