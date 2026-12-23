/**
 * resource_fixup.hpp - finishes animation data after a resource is loaded
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A loaded resource still holds the 32-bit addresses it was built with. These
 * functions work on the words of the loaded image, so the structures here
 * have the exact original layout. See RelocateAddress for the table format.
 */
#pragma once

#include <cstdint>

struct SwingDataImage {
    uint32_t m_vtable;       // +0x00
    uint32_t m_unk04[3];     // +0x04
    uint32_t m_unk10;        // +0x10  address
};
static_assert(sizeof(SwingDataImage) == 0x14, "SwingDataImage");

/** Constructs a pcrJunkSwingData over its loaded image. @ 0x820EB888 */
void pcrSwingData_ctor_B888(void* swingData, void* relocation);

/**
 * Moves an address inside a loaded resource to where its block ended up.
 *
 * The table holds the original start address in word 1, one displacement per
 * block from word 2, and the block size in word 19 (+0x4C).
 */
inline uint32_t RelocateAddress(uint32_t address, const uint32_t* relocation) {
    const uint32_t block = (address - relocation[1]) / relocation[19];
    return address + relocation[block + 2];
}

/** Relocates words 0 and 3 of a block. @ 0x823851A8 */
void LocomotionStateAnim_51A8_p46(uint32_t* words, const uint32_t* relocation);

/** Relocates words 1, 2 and 3 of a block. @ 0x82385340 */
void LocomotionStateAnim_5340_p46(void* words, void* relocation);

/** A pcrAnimEvent, or one of its subclasses, in a loaded image. */
struct AnimEventImage {
    uint32_t m_vtable;           // +0x00
    uint32_t m_parent;           // +0x04
    uint32_t m_nextSibling;      // +0x08
    uint32_t m_firstChild;       // +0x0C
    uint32_t m_kind;             // +0x10  AnimEventKind
    uint32_t m_frames;           // +0x14
    uint32_t m_frameCounts;      // +0x18
    uint32_t m_phases;           // +0x1C
    uint32_t m_phaseCounts;      // +0x20
    uint32_t m_clip;             // +0x24
    // The rest belongs to the two message events.
    uint32_t m_messageName;      // +0x28
    uint16_t m_messageId;        // +0x2C
    uint16_t m_unk2E;            // +0x2E
    uint32_t m_payload;          // +0x30  pcrAnimEventMsg_s only
};

/** A pcrAnimObserved, the events of one clip, in a loaded image. */
struct AnimObservedImage {
    uint32_t m_vtable;           // +0x00
    uint32_t m_parent;           // +0x04
    uint32_t m_nextSibling;      // +0x08
    uint32_t m_firstChild;       // +0x0C
    uint32_t m_unk10;            // +0x10
    uint32_t m_animName;         // +0x14
    uint32_t m_events;           // +0x18  array of event addresses
    uint16_t m_eventCount;       // +0x1C
    uint16_t m_eventCapacity;    // +0x1E
};

/** Constructs an event of the kind the image names over that image. @ 0x820DEB38 */
void pcrAnimEvent_EB38(const uint32_t* relocation, AnimEventImage* event);

/** Constructs a pcrAnimObserved over its image, with all its events as children. @ 0x820CF598 */
AnimObservedImage* pongPlayer_F598_p46(AnimObservedImage* observed, const uint32_t* relocation);
