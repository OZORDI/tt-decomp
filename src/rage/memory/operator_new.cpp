/**
 * operator_new.cpp — The engine's operator new
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>
#include <cstdlib>

/**
 * rage_Alloc @ 0x820DEC88 (was xe_EC88) | size: 0x50 — operator new
 *
 * The original makes sure the calling thread has an allocator (0x820C0038) and
 * returns that allocator's virtual slot 1, Allocate(byteCount, 16). Its
 * counterpart, operator delete, is rage_free @ 0x820C00C0.
 *
 * Host substitution: src/crt/heap.c implements rage_free with free(), so this
 * has to come from malloc() for the two to pair.
 */
extern "C" void* rage_Alloc(uint32_t byteCount) {
    return std::malloc(byteCount);
}
