/**
 * at_types.cpp — RAGE hash of names, array teardown and references
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Objects here live in 32-bit guest layout, so fields are read through the
 * overlay structs below. Functions with C linkage are the ones C files (or
 * extern "C" declarations) refer to.
 */

#include <cstdint>

#include "platform/host_address.h"

extern "C" {
extern "C" void rage_free(void* ptr);          // @ 0x820C00C0 — operator delete, null-safe
extern "C" void* rage_Alloc(uint32_t byteCount);  // @ 0x820DEC88 (was xe_EC88) — operator new
}

namespace rage {

/**
 * ComputeHash @ 0x8223A818 | size: 0x50 — ELF hash over signed characters.
 * 0x82165338 is the same code for a pointer to the string pointer.
 */
uint32_t ComputeHash(const char* text) {
    uint32_t hash = 0;
    for (int8_t c = static_cast<int8_t>(*text); c != 0; c = static_cast<int8_t>(*++text)) {
        hash = (hash << 4) + static_cast<uint32_t>(static_cast<int32_t>(c));
        const uint32_t highBits = hash & 0xF0000000;
        hash ^= highBits ^ (highBits >> 24);
    }
    return hash;
}

}  // namespace rage

/**
 * atSingleton_A710_g @ 0x8223A710 | size: 0x108
 *
 * Smallest bucket count from a fixed list of primes that is above `entryCount`,
 * or 0 when there is none.
 */
extern "C" uint16_t atHashMap_ChooseBucketCount(uint16_t entryCount) {
    static constexpr uint16_t PRIMES[] = {0x000B, 0x001D, 0x003B, 0x006B, 0x00BF, 0x014B, 0x0233, 0x03B9,
                                          0x0649, 0x0AA9, 0x120D, 0x1EA1, 0x33F1, 0x582B, 0x95CF, 0xFE8F};
    for (const uint16_t prime : PRIMES) {
        if (entryCount < prime) {
            return prime;
        }
    }
    return 0;
}

namespace {

// Guest vtable addresses written by the destructors below.
constexpr uint32_t VTABLE_DAT_BASE = 0x820276C4;
constexpr uint32_t VTABLE_GAME_OBJECT = 0x8203A928;

inline void* GuestPointer(uint32_t address) {
    return HostPointer(address);
}

/** Calls virtual slot 0 (the destructor) with the "also free" flag. */
inline void DeleteThroughVtable(void* object) {
    using DestructorFn = void (*)(void*, int);
    (*reinterpret_cast<DestructorFn**>(object))[0](object, 1);
}

}  // namespace

// ── Object and array teardown ───────────────────────────────────────────────

/**
 * rage_8118 @ 0x821A8118 | size: 0x68
 *
 * Destroys one 12-byte array element: deletes the chain of child objects at
 * +0x08 (each links to the next at its own +0x08), then frees the buffer at +0.
 */
extern "C" void rage_8118(void* element) {
    struct Child {
        void*  m_pVtable;  // +0x00
        void*  m_unk04;    // +0x04
        Child* m_pNext;    // +0x08
    };
    struct Element {
        void*  m_pBuffer;    // +0x00
        void*  m_unk04;      // +0x04
        Child* m_pChildren;  // +0x08
    };
    Element* self = static_cast<Element*>(element);
    for (Child* child = self->m_pChildren; child != nullptr;) {
        Child* next = child->m_pNext;
        DeleteThroughVtable(child);
        child = next;
    }
    rage_free(self->m_pBuffer);
}

/**
 * rage_2980 @ 0x820C2980 | size: 0x5C
 *
 * Array delete for 12-byte elements; the element count is in the word before
 * the first one. Returns the address of the freed allocation.
 */
extern "C" void* rage_2980(void* array) {
    uint32_t* header = static_cast<uint32_t*>(array) - 1;
    const int32_t count = static_cast<int32_t>(*header);
    for (int32_t i = count - 1; i >= 0; --i) {
        rage_8118(static_cast<uint8_t*>(array) + i * 12);
    }
    rage_free(header);
    return header;
}

/**
 * atArray_Clear @ 0x821A8070 | size: 0xA8
 *
 * A destructor: deletes the object at +0x04 and the 12-byte-element array at
 * +0x08, then restores the base vtable. A second, never-taken test of the
 * already cleared count and pointer in the original is left out.
 */
void atArray_Clear(void* obj) {
    struct GameObject {
        void*    m_pVtable;    // +0x00
        void*    m_pChild;     // +0x04
        void*    m_pElements;  // +0x08
        uint16_t m_count;      // +0x0C
        uint16_t m_capacity;   // +0x0E
    };
    GameObject* self = static_cast<GameObject*>(obj);
    self->m_pVtable = GuestPointer(VTABLE_GAME_OBJECT);
    if (self->m_pChild != nullptr) {
        DeleteThroughVtable(self->m_pChild);
    }
    if (self->m_pElements != nullptr) {
        rage_2980(self->m_pElements);
    }
    self->m_pElements = nullptr;
    self->m_count = 0;
    self->m_capacity = 0;
    self->m_pVtable = GuestPointer(VTABLE_DAT_BASE);
}

/**
 * datRef_Release @ 0x820C2E18 | size: 0x68
 *
 * Drops a reference (16-bit count at +0x06). At zero the object is deleted
 * through virtual slot 0. The original returns the remaining count; the C
 * callers declare it void.
 */
extern "C" void datRef_Release(void* ref) {
    struct RefCounted {
        void*    m_pVtable;   // +0x00
        uint16_t m_unk04;     // +0x04
        uint16_t m_refCount;  // +0x06
    };
    RefCounted* self = static_cast<RefCounted*>(ref);
    if (--self->m_refCount == 0) {
        DeleteThroughVtable(self);
    }
}
