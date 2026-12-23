/**
 * localized_text.cpp — texts of the current language for the Flash screens
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "localized_text.hpp"

#include <cstring>

#include "rage/string_table.hpp"

/** CopyLocalizedText @ 0x82228990 | size: 0x160 */
void CopyLocalizedText(const char* stringId, char* destination, uint32_t capacity) {
    constexpr char kOpeningQuote = 0x1C;
    constexpr char kClosingQuote = 0x1D;

    const uint16_t* text = g_stringTable.Get(stringId)->m_text;
    uint32_t length = 0;
    while (length < capacity && *text != 0) {
        const uint16_t character = *text++;
        uint8_t bytes[3];
        uint32_t count;
        if (character < 0x80) {
            bytes[0] = static_cast<uint8_t>(character);
            count = 1;
        } else if (character < 0x800) {
            bytes[0] = static_cast<uint8_t>(0xC0 | character >> 6);
            bytes[1] = static_cast<uint8_t>(0x80 | (character & 0x3F));
            count = 2;
        } else {
            bytes[0] = static_cast<uint8_t>(0xE0 | character >> 12);
            bytes[1] = static_cast<uint8_t>(0x80 | (character >> 6 & 0x3F));
            bytes[2] = static_cast<uint8_t>(0x80 | (character & 0x3F));
            count = 3;
        }
        if (length + count >= capacity) {
            break;
        }
        memcpy(destination + length, bytes, count);
        length += count;
    }
    destination[length] = '\0';

    for (uint32_t i = 0; i < capacity && destination[i] != '\0'; ++i) {
        if (destination[i] == kOpeningQuote || destination[i] == kClosingQuote) {
            destination[i] = '"';
        } else if (destination[i] == '\n') {
            destination[i] = '\r';
        }
    }
}
