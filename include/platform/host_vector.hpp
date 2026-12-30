/**
 * host_vector.hpp - a vector of one type that is read as another type
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The game has several types for the same four numbers and reads one as the other. Some of
 * them must begin at a multiple of 16 bytes. On the console each one does. On a host, with its longer pointers, some do not,
 * and there the processor may refuse to read them.
 */
#pragma once

#include "platform/platform.h"

#include <string.h>

#if TT_PLATFORM_XBOX360
/** The same memory. */
template <typename To, typename From>
inline const To& hostVector_As(const From& vector) {
    return reinterpret_cast<const To&>(vector);
}
#else
/** A copy in the right place. Keep it in a `const To&`, and return it as `decltype(auto)`; then both kinds work. */
template <typename To, typename From>
inline To hostVector_As(const From& vector) {
    static_assert(sizeof(To) == sizeof(From), "not the same numbers");
    To copy;
    memcpy(&copy, &vector, sizeof(copy));
    return copy;
}
#endif
