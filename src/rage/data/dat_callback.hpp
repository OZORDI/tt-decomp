/**
 * dat_callback.hpp — A function that is called later, with or without an object and arguments
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** 16 bytes in the original. */
struct datCallback {
    enum Kind : int32_t {
        kNone = 0,
        kPlain = 1,                  // function()
        kWithArgument = 2,           // function(argument)
        kWithArgumentAndEvent = 3,   // function(argument, event)
        kWithEvent = 4,              // function(event)
    };

    void*   m_object = nullptr;      // +0x00  passed first if it is not null
    void*   m_function = nullptr;    // +0x04
    void*   m_argument = nullptr;    // +0x08
    int32_t m_kind = kNone;          // +0x0C

    void Invoke(void* event) const;    // @ 0x8225FFF8
};
