/**
 * net_callback.hpp — function with an optional object and argument
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/**
 * Function to call later, with an optional object and an optional argument.
 * In the original every member is a 32-bit word.
 */
struct netCallback {
    enum Kind : int32_t {
        kNone = 0,
        kPlain = 1,              // function()
        kWithArgument = 2,       // function(argument)
        kWithArgumentAndEvent = 3,   // function(argument, event)
        kWithEvent = 4,          // function(event)
    };

    void*   m_object = nullptr;      // +0x00  passed first if it is not null
    void*   m_function = nullptr;    // +0x04
    void*   m_argument = nullptr;    // +0x08
    int32_t m_kind = kNone;          // +0x0C

    void Invoke(void* event) const;                  // @ 0x8225FFF8
};
