/**
 * string_table.hpp — texts of the current language
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

namespace rage {

/** A text and how to draw it. */
struct txtStringData {
    uint32_t m_hash;            // +0x00  of the string id
    void* m_pFont;              // +0x04
    uint16_t* m_text;           // +0x08  UTF-16
    float m_scaleX;             // +0x0C
    float m_scaleY;             // +0x10
    int8_t m_unk14;             // +0x14
    int8_t m_unk15;             // +0x15
    uint16_t m_unk16;           // +0x16
};

class txtStringTable {
public:
    /** The entry of a string id. When there is none it returns a new one with the id as text. @ 0x82408F08 */
    txtStringData* Get(const char* stringId);
};

}  // namespace rage

extern rage::txtStringTable g_stringTable;      // @ 0x82715FA0
