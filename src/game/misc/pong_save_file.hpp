/**
 * pong_save_file.hpp — the save file: the descriptions of four profiles and of the settings
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#pragma once

#include <stdint.h>

#include "rage/at_array.hpp"
#include "rage/par_structure.hpp"

static const uint16_t EVENT_SAVE_LOAD = 0x200E;
static const uint16_t EVENT_SAVE_WRITE = 0x200F;

/** mcFileSegment: a part of a save file. */
class mcFileSegment {
public:
    virtual ~mcFileSegment() = default;                     // [0]
    /** Called before the data of a slot is written. */
    virtual void OnSave(int /*slot*/) {}                    // [1] @ 0x8240E6D0
    virtual void VirtualSlot2() {}                          // [2] @ 0x8240E6D0
    virtual int VirtualSlot3() { return 0; }                // [3] @ 0x8210CAF8
};

/** mcSegmentContainer  [vtable @ 0x8204D9B0] */
class mcSegmentContainer : public mcFileSegment {
public:
    ~mcSegmentContainer() override = default;               // [0] @ 0x8221EDC8

    /**
     * Writes the structure into the buffer, in the RBF format, after telling the segments about it.
     * Returns the size, or -1 on failure.
     */
    int Save(rage::parStructure& structure, int slot, void* buffer, int bufferSize);    // @ 0x8221EE40

protected:
    atArray<mcFileSegment*> m_segments;     // +0x04
};

/** One of the parts of the file that are loaded and saved on their own, 0x3AC4 bytes. */
struct pongSaveSlot {
    uint32_t m_state = 0;                   // +0x00  cleared by save and load events, like the flags
    bool m_unk04 = false;                   // +0x04
    bool m_unk05 = false;                   // +0x05
    rage::parRTStructure m_structure;       // +0x08
};

/** The interface for game messages. RTTI calls it msgMsgSink, a name that another class has here. */
class pongSaveMessageSink {
public:
    virtual ~pongSaveMessageSink() = default;
    virtual void HandleEvent(const uint16_t* event) = 0;
};

/** pongSaveFile  [vtables @ 0x8203CB18 (+0x00) and 0x8203CB30 (+0x0C)], 0x127F4 bytes */
class pongSaveFile : public mcSegmentContainer, public pongSaveMessageSink {
public:
    static constexpr int SLOT_COUNT = 5;
    static constexpr int NAME_LENGTH = 129;

    pongSaveFile();                                         // @ 0x821C5090
    ~pongSaveFile() override = default;                     // [0] @ 0x821C5210, body @ 0x821C5260; [0] of the sink @ 0x821C7720
    void HandleEvent(const uint16_t* event) override;       // [1] of the sink @ 0x821C7680

private:
    char16_t m_gameName[NAME_LENGTH];       // +0x00010  shown by the console for the slots of profiles
    char16_t m_settingsName[NAME_LENGTH];   // +0x00112  the same for the last slot
    int m_currentSlot = 0;                  // +0x00214
    pongSaveSlot m_slots[SLOT_COUNT];       // +0x00218
    int m_operation = 0;                    // +0x127EC
    bool m_unk127F0 = false;                // +0x127F0
};
