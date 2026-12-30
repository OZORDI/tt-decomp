/**
 * host_stack.h - threads that run the game's code
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The game keeps the addresses of local variables in fields of 32 bits, so the stacks have to
 * be in the range that host_address.h describes. On Apple's systems all stacks are; elsewhere they come from the game's heap.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Starts a thread that nobody waits for. `stackSize` 0: the usual size. False if there is no memory. */
bool hostStack_StartThread(size_t stackSize, void* (*run)(void*), void* argument);

/** Calls the function with a stack in the range, and returns what it returns. Only for main(). */
int hostStack_RunMain(int (*run)(int argc, char** argv), int argc, char** argv);

#ifdef __cplusplus
}
#endif
