/**
 * shared_flag.hpp — a number with which one thread tells another that its data is ready
 * Rockstar Presents Table Tennis
 *
 * The original writes the data, then the number, and trusts the order. Processors of the host may show another thread
 * the number first, so there the order is asked for. On the console nothing is added to the game's code.
 */
#pragma once

#include "platform/platform.h"

#if TT_PLATFORM_XBOX360
#define hostFlag_Set(flag, value) static_cast<void>((flag) = (value))
#define hostFlag_Get(flag) (flag)
#else
/** Everything that this thread wrote before is there for a thread that sees the value. */
template <class T, class V>
inline void hostFlag_Set(T& flag, V value) {
    __atomic_store_n(&flag, static_cast<T>(value), __ATOMIC_RELEASE);
}

template <class T>
inline T hostFlag_Get(const T& flag) {
    return __atomic_load_n(&flag, __ATOMIC_ACQUIRE);
}
#endif
