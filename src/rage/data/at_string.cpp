/**
 * at_string.cpp — a string that owns its memory
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "at_string.hpp"

#include <cstring>

/** atString::atString @ 0x82162C68 | size: 0x70 */
atString::atString(const char* text) {
    if (text != nullptr) {
        Append(text, static_cast<int>(strlen(text)));
    }
}

/** atString::Set @ 0x8224D370 | size: 0x68 */
void atString::Set(const char* text) {
    m_length = 0;
    if (text != nullptr) {
        Append(text, static_cast<int>(strlen(text)));
    }
}

/** atString::Append @ 0x8223A8D0 | size: 0xA8 — the capacity is a multiple of 16. */
void atString::Append(const char* text, int length) {
    const int needed = m_length + length + 1;
    if (needed > m_capacity) {
        const int newCapacity = (needed + 15) & ~15;
        char* const newText = new char[newCapacity];
        if (m_pText != nullptr) {
            memcpy(newText, m_pText, m_capacity);
        }
        m_capacity = static_cast<uint16_t>(newCapacity);
        delete[] m_pText;
        m_pText = newText;
    }

    memcpy(m_pText + m_length, text, length);
    m_pText[m_length + length] = '\0';
    m_length = static_cast<uint16_t>(m_length + length);
}

/** atString::c_str @ 0x82162CD8 | size: 0x20 */
const char* atString::c_str() const {
    return m_length != 0 ? m_pText : "";
}
