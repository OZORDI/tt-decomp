/**
 * const_string.hpp — a string that owns its text
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstring>

#include "rage/data/resource_map.hpp"

extern "C" char* rage_strDuplicate(const char* text);       // @ 0x820C29E0  null for null
extern "C" void rage_free(void* block);                     // @ 0x820C00C0

/** The original is 4 bytes. */
class ConstString {
public:
    ConstString() : m_pText(nullptr) {}
    ConstString(const char* pText) : m_pText(rage_strDuplicate(pText)) {}
    ConstString(const ConstString& other) : m_pText(rage_strDuplicate(other.m_pText)) {}
    /** For a string in a loaded resource: only moves the pointer. */
    explicit ConstString(const rage::ResourceMap& map) { map.Fixup(m_pText); }
    ~ConstString() { rage_free(m_pText); }

    /** Copies the text; null is kept. */
    ConstString& operator=(const char* pText) {
        char* const pCopy = rage_strDuplicate(pText);
        rage_free(m_pText);
        m_pText = pCopy;
        return *this;
    }
    ConstString& operator=(const ConstString& other) { return *this = other.m_pText; }

    bool operator==(const ConstString& other) const {
        if (m_pText == other.m_pText) {
            return true;
        }
        return m_pText != nullptr && other.m_pText != nullptr && strcmp(m_pText, other.m_pText) == 0;
    }

    operator const char*() const { return m_pText; }

    char* m_pText;
};
