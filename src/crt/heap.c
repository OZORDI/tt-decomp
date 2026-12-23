/**
 * heap.c - memory allocation, implemented with the host's malloc
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The original allocates from the calling thread's heap (see entry.c). Every
 * block handed out here comes from malloc or posix_memalign, so any of the free
 * functions can release any of them.
 */

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum {
    kAttributePhysical  = 0x80000000u,
    kAttributeZeroFill  = 0xC0000000u,   /* either bit */
    kPhysicalAlignment  = 0x1000
};

/** Alignment that a set of XMemAlloc attributes asks for. */
static size_t AttributeAlignment(uint32_t attributes)
{
    const uint32_t code = (attributes >> 24) & 0xFu;
    if ((attributes & kAttributePhysical) != 0) {
        return code != 0 ? (size_t)1 << code : (size_t)kPhysicalAlignment;
    }
    switch (code) {
        case 0:
        case 4:  return 16;
        case 1:  return 4;
        default: return 8;
    }
}

/**
 * XMemAlloc @ 0x820C01B8 (was rage_01B8) | size: 0x118
 *
 * The game's XMemAlloc. Bits 16..23 of the attributes name the owner; the
 * original uses its own heaps for owners 0x82 and 0x84 and leaves the rest to
 * the system.
 */
void* XMemAlloc(uint32_t size, uint32_t attributes)
{
    size_t alignment = AttributeAlignment(attributes);
    if (alignment < sizeof(void*)) {
        alignment = sizeof(void*);
    }

    void* memory = NULL;
    if (posix_memalign(&memory, alignment, size != 0 ? size : 1u) != 0) {
        return NULL;
    }
    if ((attributes & kAttributeZeroFill) != 0) {
        memset(memory, 0, size);
    }
    return memory;
}

/**
 * XMemFree @ 0x820C02D0 (was _locale_register) | size: 0xA4
 *
 * The game's XMemFree.
 */
void XMemFree(void* memory, uint32_t attributes)
{
    (void)attributes;
    free(memory);
}

/** LocalFree @ 0x825689F8 | size: 0x48 - returns NULL, or the block if it could not be freed. */
void* LocalFree(void* memory)
{
    free(memory);
    return NULL;
}

/** XMemFreeDefault @ 0x82566C20 | size: 0x18 - frees memory of the system's own XMemAlloc. */
void XMemFreeDefault(void* memory, uint32_t attributes)
{
    (void)attributes;
    LocalFree(memory);
}

/** rage_free @ 0x820C00C0 | size: 0x60 - operator delete. */
void rage_free(void* memory)
{
    free(memory);
}

/**
 * rage_alloc - zeroed memory. Not an original function: 0x820CEC88, which used
 * to be given as its address, is the end of a string assignment.
 */
void* rage_alloc(uint32_t size)
{
    return calloc(1, size != 0 ? size : 1u);
}
