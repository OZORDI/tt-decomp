/**
 * kernel_object.h - what kernel_file.c needs from the handle table
 * Rockstar Presents Table Tennis
 */

#pragma once

#include "xam/kernel.h"

/** Makes a handle for a file. `destroy` is called when nothing refers to it any more. */
NTSTATUS KernelObject_OpenFile(void* file, void (*destroy)(void* file), HANDLE* handle);

/**
 * Finds the file of a handle, or returns NULL if it is not one. The caller
 * gives *object to ObDereferenceObject when it has finished.
 */
void* KernelObject_GetFile(HANDLE handle, void** object);
