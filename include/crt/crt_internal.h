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

/* ── Main thread heap ─────────────────────────────────────────────────────
 * "XeTlsBlock" is a rage::sysMemSimpleAllocator (vtable 0x82038C4C), the heap
 * that the main thread allocates from. It is not a stack or a thread frame.
 * Pointers are 32-bit guest addresses. */
typedef struct XeTlsBlock {
    uint32_t m_vtable;           /* +0x00 */
    uint32_t m_heapStart;        /* +0x04  m_allocation rounded up to 16      */
    uint32_t m_allocation;       /* +0x08  address to give back when freeing  */
    uint32_t m_freeLists[16];    /* +0x0C  one list per 16-byte size class    */
    uint32_t m_heapSize;         /* +0x4C  bytes from m_heapStart to the end  */
    uint32_t m_requestedSize;    /* +0x50 */
    uint32_t m_unk54;            /* +0x54  16 when the heap is new            */
    uint32_t m_unk58[16];        /* +0x58 */
    uint32_t m_largestFreeBlock; /* +0x98 */
    uint32_t m_allocCount;       /* +0x9C */
    uint32_t m_breakAllocIndex;  /* +0xA0  allocation number that traps       */
    uint32_t m_unkA4[4];         /* +0xA4 */
    uint32_t m_snapshotIndex;    /* +0xB4 */
    uint8_t  m_unkB8;            /* +0xB8  third constructor argument         */
    uint8_t  m_isLocked;         /* +0xB9 */
    uint8_t  m_unkBA[2];         /* +0xBA */
    uint32_t m_logStream;        /* +0xBC */
    uint8_t  m_flags;            /* +0xC0  0x80: the heap owns m_allocation   */
    uint8_t  m_unkC1[3];         /* +0xC1 */
} XeTlsBlock;

/** Constructs a heap and allocates its memory. @ 0x82186CA8 */
void  sysMemSimpleAllocator_Constructor(XeTlsBlock* heap, uint32_t heapSize, uint32_t unkB8);
/** Makes a heap out of one block of memory. @ 0x82187AE8 */
void  XeTlsBlock_InitStack(XeTlsBlock* heap, void* memory, uint32_t size);
/** Heap destructor. @ 0x82186D40 */
void  XeTlsBlock_BindMainThread(XeTlsBlock* heap);
/** Gives the calling thread the main heap if it has none. @ 0x820C0038 */
void  sysMemAllocator_InitMainThread(void);
/** Allocates memory; `alignment` 0 means the default. @ 0x82566AC8 */
void* XePhysicalAlloc_stub(uint32_t size, int32_t physicalAddress,
                           uint32_t alignment, uint32_t protect);

/* ── C runtime ───────────────────────────────────────────────────────────── */

void  _crt_spinlock_acquire(int index);          /* _lock,    @ 0x82433F58 */
void  _crt_spinlock_release(int index);          /* _unlock,  @ 0x82433DF8 */
void* _calloc_crt(size_t count, size_t size);    /* @ 0x82433FB8 */
void* _realloc_crt(void* block, size_t newSize); /* realloc,  @ 0x82433650 */
void* _crt_tls_fiber_setup(void);                /* thread id, @ 0x82566B78 */
void  _crt_tls_callback(int isStarting);         /* @ 0x82434090 */
void  _crt_fiber_destroy(void* threadData);      /* @ 0x8242FCA8 */
void  _tls_dtor_cleanup(void);                   /* @ 0x82433D88 */
int   __cinit_impl(void);                        /* @ 0x82433D00 */
int   _heap_init_impl(void);                     /* @ 0x8242C1E8 */
int   _check_xdk_version(void);                  /* @ 0x8242BB70 */
void  _doexit(int exitCode, int quick, int returnToCaller); /* @ 0x8242F9D0 */
int   __crt_main_entry(int argc, char** argv);   /* @ 0x820C0128 */

/** SetLastError for the calling thread. @ 0x8242C318, thunk at 0x8242C388 */
void Crt_SetLastError(int32_t error);

#ifdef __cplusplus
}
#endif
