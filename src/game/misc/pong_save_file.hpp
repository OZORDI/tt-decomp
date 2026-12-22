/**
 * pong_save_file.hpp — Save file holding five profile slots
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <stdint.h>

static const uint16_t EVENT_SAVE_LOAD = 0x200E;
static const uint16_t EVENT_SAVE_WRITE = 0x200F;

/**
 * One 0x3AC4-byte slot, taken to start at the first field the code touches. Where
 * the original structure starts within that stride is not known.
 */
struct pongSaveSlot {
    uint32_t m_unk00;                // +0x00  cleared by HandleEvent
    uint8_t m_unk04;                 // +0x04  cleared by HandleEvent
    uint8_t m_unk05;                 // +0x05  cleared by HandleEvent
    uint8_t m_pad06[2];              // +0x06
    uint8_t m_node[0x3ABC];          // +0x08  object destroyed by 0x8234CE30, and the rest of the stride

    ~pongSaveSlot();
};
static_assert(sizeof(pongSaveSlot) == 0x3AC4, "pongSaveSlot stride");

/** Primary base class of pongSaveFile [vtable @ 0x8204D9B0]; its own name is not known. */
struct pongSaveFileBase {
    void* m_pEntries;                // +0x04  owned array
    uint16_t m_entryCount;           // +0x08
    uint16_t m_entryCapacity;        // +0x0A  the array is freed only if this is non-zero

    virtual ~pongSaveFileBase();                      // inlined into 0x821C5260
};

/** pongSaveFile [vtables @ 0x8203CB18 (+0x00) and 0x8203CB30 (+0x0C)] */
struct pongSaveFile : pongSaveFileBase {
    uint32_t m_secondaryVtable;      // +0x0C  message-sink base class
    uint8_t m_pad10[0x208];          // +0x10
    pongSaveSlot m_slots[5];         // +0x218

    ~pongSaveFile() override;                         // [0] @ 0x821C5210, body @ 0x821C5260
    void HandleEvent(const uint16_t* event);          // secondary [1] @ 0x821C7680
    static void DestructorThunk(void* secondaryBase); // secondary [0] @ 0x821C7720
};
