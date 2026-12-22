/**
 * at_string.hpp — a string that owns its text
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstring>

/** The original is 4 bytes. */
class atString {
public:
    atString() = default;
    atString(const atString&) = delete;
    ~atString() { delete[] m_pText; }

    /** Copies the text; null is kept. */
    atString& operator=(const char* pText) {
        char* pCopy = nullptr;
        if (pText != nullptr) {
            const size_t size = strlen(pText) + 1;
            pCopy = static_cast<char*>(memcpy(new char[size], pText, size));
        }
        delete[] m_pText;
        m_pText = pCopy;
        return *this;
    }
    atString& operator=(const atString&) = delete;

    char* m_pText = nullptr;
};
