#pragma once

/**
 * crt_internal.h - declarations shared by the files in src/crt.
 *
 * Several names below were given before the functions were understood. They are
 * kept because other files refer to them; the comments say what each one does.
 */

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* ── Main thread heap ─────────────────────────────────────────────────────── */

/** Gives the calling thread the main heap if it has none. @ 0x820C0038 */
void  sysMemAllocator_InitMainThread(void);
/** Allocates memory; `alignment` 0 means the default. @ 0x82566AC8 */
void  XPhysicalFree(void* memory);
void* XPhysicalAlloc(uint32_t size, int32_t physicalAddress,
                           uint32_t alignment, uint32_t protect);

/* ── C runtime ───────────────────────────────────────────────────────────── */

void  _crt_spinlock_acquire(int index);          /* _lock,    @ 0x82433F58 */
void  _crt_spinlock_release(int index);          /* _unlock,  @ 0x82433DF8 */
void* _calloc_crt(size_t count, size_t size);    /* @ 0x82433FB8 */
void* _realloc_crt(void* block, size_t newSize); /* realloc,  @ 0x82433650 */
void* GetCurrentThreadId(void);                  /* thread id, @ 0x82566B78 (was _crt_tls_fiber_setup) */
void  _crt_tls_callback(int isStarting);         /* @ 0x82434090 */
void  _crt_fiber_destroy(void* threadData);      /* @ 0x8242FCA8 */
void  _tls_dtor_cleanup(void);                   /* @ 0x82433D88 */
int   __cinit_impl(void);                        /* @ 0x82433D00 */
int   _heap_init_impl(void);                     /* @ 0x8242C1E8 */
int   _check_pal50_display(void);                /* @ 0x8242BB70 (was _check_xdk_version) */
void  _doexit(int exitCode, int quick, int returnToCaller); /* @ 0x8242F9D0 */
int   __crt_main_entry(int argc, char** argv);   /* @ 0x820C0128 */

/** SetLastError for the calling thread. @ 0x8242C318, thunk at 0x8242C388 */
void Crt_SetLastError(int32_t error);

#ifdef __cplusplus
}
#endif
