/**
 * kernel_shims.c - kernel imports under the names the C runtime calls them by
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The kernel functions themselves are in kernel.c, kernel_sync.c and
 * kernel_memory.c.
 */

#include "xam/kernel.h"

#include <stdio.h>
#include <stdlib.h>

/** Ends the title: the host process exits. @ 0x82585E4C */
void HalReturnToFirmware(uint32_t routine)
{
    fprintf(stderr, "[KERNEL] HalReturnToFirmware(%u)\n", routine);
    exit(0);
}

/** @ 0x8258627C */
void KeBugCheck(uint32_t code)
{
    fprintf(stderr, "[KERNEL] KeBugCheck(0x%08X)\n", code);
    abort();
}

/**
 * _KeTlsAlloc_thunk @ 0x8242FB70 | size: 0x4
 *
 * The original jumps to KeTlsAlloc, which takes no arguments; the runtime
 * passes a destructor that is not used.
 */
int _KeTlsAlloc_thunk(void (*destructor)(void*))
{
    (void)destructor;
    return (int)KeTlsAlloc();
}

/** @ 0x8258621C */
void* ke_KeTlsGetValue_621C(uint32_t tlsIndex)
{
    return KeTlsGetValue(tlsIndex);
}

/** @ 0x8258622C */
int KeTlsSetValue_stub(uint32_t tlsIndex, void* value)
{
    return (int)KeTlsSetValue(tlsIndex, value);
}

/** @ 0x8258624C */
int KeTlsFree_stub(uint32_t tlsIndex)
{
    return (int)KeTlsFree(tlsIndex);
}
