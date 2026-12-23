/**
 * const_string.hpp — a string that owns its text
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

extern "C" char* rage_strDuplicate(const char* text);       // @ 0x820C29E0  null for null
extern "C" void rage_free(void* block);                     // @ 0x820C00C0

/** The original is 4 bytes. */
class ConstString {
public:
    ConstString() : m_pText(nullptr) {}
    /** For a string in a loaded resource: only moves the pointer. */
    template <class ResourceMap> explicit ConstString(const ResourceMap& map) {
        map.Fixup(m_pText);
    }
    ConstString(const ConstString&) = delete;
    ~ConstString() { rage_free(m_pText); }

    /** Copies the text; null is kept. */
    ConstString& operator=(const char* pText) {
        char* const pCopy = rage_strDuplicate(pText);
        rage_free(m_pText);
        m_pText = pCopy;
        return *this;
    }
    ConstString& operator=(const ConstString& other) { return *this = other.m_pText; }

    char* m_pText;
};
