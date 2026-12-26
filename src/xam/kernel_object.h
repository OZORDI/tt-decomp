/**
 * kernel_object.h - handles for objects that other files of src/xam own
 * Rockstar Presents Table Tennis
 */

#pragma once

#include "xam/kernel.h"

#ifdef __cplusplus
extern "C" {
#endif

/** What a handle stands for. The kernel's own objects have smaller numbers, see kernel_sync.c. */
typedef enum KernelObjectKind {
    KERNEL_OBJECT_FILE       = 7,       /* kernel_file.c */
    KERNEL_OBJECT_ENUMERATOR = 8,       /* content.c */
    KERNEL_OBJECT_LISTENER   = 9,       /* user.c */
    KERNEL_OBJECT_SESSION    = 10,      /* live/sessions.cpp */
    KERNEL_OBJECT_LIVE_LIST  = 11       /* live/lists.cpp */
} KernelObjectKind;

/**
 * Makes a handle for `data`. `destroy` is called when nothing refers to it any more, or at once if no handle can be
 * made. It must not use handles itself.
 */
NTSTATUS KernelObject_Open(KernelObjectKind kind, void* data, void (*destroy)(void* data), HANDLE* handle);

/**
 * Finds the data of a handle, or returns NULL if it is not of this kind. The
 * caller gives *object to ObDereferenceObject when it has finished.
 */
void* KernelObject_GetData(HANDLE handle, KernelObjectKind kind, void** object);

/** The data of an object that KernelObject_GetData or ObReferenceObjectByHandle has given. */
void* KernelObject_GetDataOf(void* object);

#ifdef __cplusplus
}
#endif
