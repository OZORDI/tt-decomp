/**
 * aud_bank.cpp — Existing rage audio implementations grouped by owner.
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Source-organization pass: bodies and ABI declarations retain their existing
 * behavior. Address annotations are retained; relocation does not verify an
 * unresolved lift or convert a guest-memory contract into a native layout.
 */

#include "rage_audio.hpp"
#include "game/pong_strings.hpp"
#include <cstddef>
#include <cstdint>
#include <cstring>

// Dependencies used by this implementation group.

namespace rage {

extern void* g_audBankMgr_vtable_intermediate[];

extern void* g_audBankMgr_vtable[];

extern void audHashTable_Destroy(void* hashTable);

extern uint32_t* g_pAudBankEntryData;

void audBankMgr_Destroy(void* self);

// ─────────────────────────────────────────────────────────────────────────────
// audBankMgr_Destroy @ 0x82162D48 | size: 0xA8
//
// Destructor for audBankMgr. Installs the audBankMgr vtable, iterates all
// hash buckets, calling the destructor (vfn_0) on each bank's resource
// pointer, then frees the hash table storage twice (two internal arrays),
// and installs the final base vtable.
// ─────────────────────────────────────────────────────────────────────────────
void audBankMgr_Destroy(void* self) // @ 0x82162D48
{
    uint32_t* mgr = static_cast<uint32_t*>(self);

    // Install intermediate vtable
    mgr[0] = reinterpret_cast<uintptr_t>(g_audBankMgr_vtable_intermediate);

    // Iterate hash buckets and destroy bank resources
    uint16_t numBuckets = *reinterpret_cast<uint16_t*>(reinterpret_cast<uint8_t*>(mgr) + 24);

    if (numBuckets > 0) {
        uint32_t* bucketArray = reinterpret_cast<uint32_t*>(mgr[5]); // offset +20

        for (int32_t i = 0; i < numBuckets; i++) {
            uint32_t* node = reinterpret_cast<uint32_t*>(bucketArray[i]);

            while (node != nullptr) {
                void* resource = reinterpret_cast<void*>(node[2]); // offset +8
                if (resource != nullptr) {
                    // Call virtual destructor (slot 0) with flags=1
                    uint32_t** vtbl = reinterpret_cast<uint32_t**>(resource);
                    typedef void (*DtorFn)(void*, int);
                    DtorFn dtor = reinterpret_cast<DtorFn>((*vtbl)[0]);
                    dtor(resource, 1);
                }
                node = reinterpret_cast<uint32_t*>(node[3]); // next node at +12
            }
        }
    }

    // Free hash table storage (called twice for two internal arrays)
    void* hashTablePtr = reinterpret_cast<void*>(reinterpret_cast<uintptr_t>(mgr) + 20);
    audHashTable_Destroy(hashTablePtr);
    audHashTable_Destroy(hashTablePtr);

    // Install final base vtable
    mgr[0] = reinterpret_cast<uintptr_t>(g_audBankMgr_vtable);
}

// ═════════════════════════════════════════════════════════════════════════════
// Bank Entry Type Checks
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// audBankEntry_IsStreaming @ 0x82164D48 | size: 0x44
//
// Checks if a bank entry is of streaming type. Reads the entry offset from
// the voice at +16, looks up the type byte at +16 of the entry data, and
// returns true if the type is 25 (streaming) or 28 (alternate streaming).
// ─────────────────────────────────────────────────────────────────────────────
bool audBankEntry_IsStreaming(void* voice) // @ 0x82164D48
{
    uint32_t* v = static_cast<uint32_t*>(voice);
    int32_t entryOffset = static_cast<int32_t>(v[4]); // +16

    if (entryOffset < 0) {
        return false;
    }

    uint8_t* entryBase = reinterpret_cast<uint8_t*>(g_pAudBankEntryData);
    uint8_t entryType = entryBase[entryOffset + 16];
    int8_t typeSigned = static_cast<int8_t>(entryType);

    return (typeSigned == 25 || typeSigned == 28);
}

// ─────────────────────────────────────────────────────────────────────────────
// audBankEntry_IsXMA @ 0x82164D90 | size: 0x38
//
// Checks if a bank entry is of XMA (compressed audio) type. Reads the entry
// offset from the voice at +16, looks up the type byte, and returns true
// if the type is 27 (XMA).
// ─────────────────────────────────────────────────────────────────────────────
bool audBankEntry_IsXMA(void* voice) // @ 0x82164D90
{
    uint32_t* v = static_cast<uint32_t*>(voice);
    int32_t entryOffset = static_cast<int32_t>(v[4]); // +16

    if (entryOffset < 0) {
        return false;
    }

    uint8_t* entryBase = reinterpret_cast<uint8_t*>(g_pAudBankEntryData);
    uint8_t entryType = entryBase[entryOffset + 16];

    return (entryType == 27);
}

// ═════════════════════════════════════════════════════════════════════════════
// rage::audBankMgr — Destructor
// ═════════════════════════════════════════════════════════════════════════════

// ─────────────────────────────────────────────────────────────────────────────
// audBankMgr::~audBankMgr  [vtable slot 0 @ 0x82162CF8]
// Scalar-deleting destructor. Calls the destroy body, then conditionally frees.
// ─────────────────────────────────────────────────────────────────────────────

/**
 * audBankMgr::~audBankMgr @ 0x82162CF8 | size: 0x50
 *
 * Virtual destructor. Tears down internal bank state, frees hash table and
 * managed resources via audBankMgr_Destroy, then optionally frees self.
 */
audBankMgr::~audBankMgr() {
    audBankMgr_Destroy(this);
}

} // namespace rage
