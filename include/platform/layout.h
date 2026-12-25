/**
 * layout.h - checks that a structure has the layout of the original
 * Rockstar Presents Table Tennis
 *
 * For structures with pointers. The original's layout has pointers of 4 bytes, so a compiler with larger ones checks
 * nothing. A structure without pointers is checked everywhere with a plain static_assert.
 */
#pragma once

#include <stddef.h>

#define TT_ASSERT_LAYOUT(...) static_assert(sizeof(void*) != 4 || (__VA_ARGS__), #__VA_ARGS__)

#define TT_ASSERT_SIZE(type, size) static_assert(sizeof(void*) != 4 || sizeof(type) == (size), "size of " #type)

/* Clang warns about offsetof in a class with virtual functions or a base class, where it works as well. */
#define TT_ASSERT_OFFSET(type, member, offset)                                                                    \
    _Pragma("GCC diagnostic push") _Pragma("GCC diagnostic ignored \"-Winvalid-offsetof\"")                       \
    static_assert(sizeof(void*) != 4 || offsetof(type, member) == (offset), #type "::" #member)                   \
    _Pragma("GCC diagnostic pop")
