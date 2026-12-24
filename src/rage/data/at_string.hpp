/**
 * at_string.hpp — a string that owns its memory
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** A growing string, 8 bytes. Lengths do not count the terminator. */
class atString {
public:
    char* m_pText = nullptr;    // +0x00
    uint16_t m_length = 0;      // +0x04
    uint16_t m_capacity = 0;    // +0x06

    atString() = default;
    atString(const char* text);                 // @ 0x82162C68  null makes an empty one
    atString(const atString& other) { Append(other.m_pText, other.m_length); }
    atString& operator=(const atString&) = delete;
    ~atString() { delete[] m_pText; }

    void Set(const char* text);                 // @ 0x8224D370  null makes it empty
    void Append(const char* text, int length);  // @ 0x8223A8D0
    const char* c_str() const;                  // @ 0x82162CD8
    void Clear() { m_length = 0; }              // keeps the memory and the old text
};
