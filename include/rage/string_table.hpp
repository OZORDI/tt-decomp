/**
 * string_table.hpp — texts of the current language
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/fiStreamBuf.h"

namespace rage {

struct txtFontTex;

/** A text and how to draw it, 0x18 bytes. */
struct txtStringData {
    uint32_t m_hash = 0;            // +0x00  of the string id
    uintptr_t m_font = 0;           // +0x04  a txtFontTex, or with the lowest bit set the memory of something else
    uint16_t* m_text = nullptr;     // +0x08  UTF-16, owned
    float m_scaleX = 1.0f;          // +0x0C
    float m_scaleY = 1.0f;          // +0x10
    int8_t m_reservedAfterScale = 0;    // +0x14  from the file, purpose unknown
    int8_t m_reservedBeforeFlags = 0;   // +0x15  the same
    uint16_t m_flags = 1;           // +0x16  0: the text is not used

    /** Frees the text and gives the font back. Expanded inline in the original. */
    ~txtStringData();
    /** Reads an entry of a file. False if the entry is not used; it has no text then. @ 0x824089F0 */
    bool Load(fiStreamBuf* stream);
};

/** The entries of the table by hash, 0xC bytes. */
class txtHashTable {
public:
    struct Entry {
        uint32_t m_hash;            // +0x00
        txtStringData* m_data;      // +0x04
        Entry* m_next;              // +0x08
    };

    /** The number of slots is the next odd prime above `slotCount`. @ 0x8240A2C8 */
    explicit txtHashTable(int slotCount);
    /** Deletes the entries, not their texts. @ 0x8240A3D0 */
    ~txtHashTable();

    /** Adds a text unless there is one with this hash. @ 0x8240A498 */
    bool Insert(uint32_t hash, txtStringData* data);
    /** Null if there is none. Expanded inline in the original. */
    txtStringData* Find(uint32_t hash) const;
    /** Deletes the entries and their texts. @ 0x82408858 */
    void DeleteAll();

private:
    int32_t m_slotCount;            // +0x00
    Entry** m_slots;                // +0x04
    int32_t m_entryCount = 0;       // +0x08
};

class txtStringTable {
public:
    /** Loads one language of name.strtbl. False if it has no texts. @ 0x82408C28 */
    bool Load(const char* name, int language);
    /** Deletes everything. @ 0x82408B28 */
    void Kill();
    /** The entry of a string id. When there is none it returns a new one with the id as text. @ 0x82408F08 */
    txtStringData* Get(const char* stringId);

    /** @ 0x824090D0 */
    static uint32_t Hash(const char* stringId);

    bool IsLoaded() const { return m_table != nullptr; }

private:
    txtHashTable* m_table;          // +0x00
    void** m_ppObjects;             // +0x04  owned like the objects in it; the game never makes it
    int32_t m_objectCount;          // +0x08
};

/** Copies a UTF-16 text to new memory. @ 0x82427E50 */
uint16_t* DuplicateWideText(const uint16_t* text);

constexpr int kLanguageCount = 10;
extern const char* const g_languageCodes[kLanguageCount];   // @ 0x825C2D04

}  // namespace rage

extern rage::txtStringTable g_stringTable;      // @ 0x82715FA0
