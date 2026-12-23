/**
 * const_string.hpp — a string that owns its text
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstring>

/** The original is 4 bytes. */
class ConstString {
public:
    ConstString() = default;
    ConstString(const ConstString&) = delete;
    ~ConstString() { delete[] m_pText; }

    /** Copies the text; null is kept. */
    ConstString& operator=(const char* pText) {
        char* pCopy = nullptr;
        if (pText != nullptr) {
            const size_t size = strlen(pText) + 1;
            pCopy = static_cast<char*>(memcpy(new char[size], pText, size));
        }
        delete[] m_pText;
        m_pText = pCopy;
        return *this;
    }
    ConstString& operator=(const ConstString&) = delete;

    char* m_pText = nullptr;
};
