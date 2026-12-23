/**
 * rage_engine_dtors.cpp — RAGE Engine Destructor and Cleanup Collection
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Cross-subsystem destructor implementations that span multiple RAGE modules:
 *
 *   grmShaderGroup (Graphics):
 *     - grmShaderGroup_ArrayDtor68    — array dtor for 68-byte shader elements
 *     - grmModelGeom_Destroy          — graphics model geometry destructor
 *     - grmDataBlock_CopyAssign       — copy assignment for managed resources
 *
 *   sysThread (Threading):
 *     - sysThread_UnlinkAndDestroy    — thread pool unlink + cleanup
 */
#include <cstdint>

// ─────────────────────────────────────────────────────────────────────────────
// External functions
// ─────────────────────────────────────────────────────────────────────────────

// RAGE heap free.
// @ 0x820C00C0
extern "C" void rage_free(void* ptr);

// grmShaderGroup element destructor — destroys a single 68-byte shader element.
// @ 0x820E39C0 | size: 0x90
extern "C" void grmShaderGroup_DestroyElement68(void* element);


// Thread pool per-thread cleanup — tears down thread state (508 bytes).
// @ 0x82176878 | size: 0x1FC
extern "C" void sysThread_Cleanup(void* thread);

// Managed resource copy assignment helper — deep-copies resource data.
// @ 0x82126998 | size: 0x94
extern "C" void grmDataBlock_CopyConstruct(void* dst, void* src);

// ─────────────────────────────────────────────────────────────────────────────
// Globals
// ─────────────────────────────────────────────────────────────────────────────

// Thread pool linked-list head — intrusive list of active sysThread objects.
// Each node has a 'next' pointer at offset +20.
// @ 0x825EBCBC (.data, 36 bytes)
extern "C" uint32_t* g_threadpool_head;


// ═══════════════════════════════════════════════════════════════════════════════
//  grmShaderGroup — Graphics Array Destructors
// ═══════════════════════════════════════════════════════════════════════════════

/**
 * grmShaderGroup_ArrayDtor68  @ 0x820E7520 | size: 0x68
 *
 * Array destructor for 68-byte shader elements.  Checks flags at +6,
 * reads array pointer from +0, reads count from (array - 4),
 * iterates backwards calling grmShaderGroup_DestroyElement68.
 */
extern "C" void grmShaderGroup_ArrayDtor68(void* self)
{
    uint8_t* obj = static_cast<uint8_t*>(self);
    uint16_t flags = *reinterpret_cast<uint16_t*>(obj + 6);

    if (flags != 0) {
        void* arrayPtr = *reinterpret_cast<void**>(obj + 0);
        if (arrayPtr == nullptr)
            return;

        uint8_t* base = static_cast<uint8_t*>(arrayPtr);
        uint32_t* countPtr = reinterpret_cast<uint32_t*>(base - 4);
        uint32_t count = *countPtr;

        // Iterate backwards through 68-byte elements
        uint8_t* ptr = base + count * 68;
        for (int32_t i = static_cast<int32_t>(count) - 1; i >= 0; i--) {
            ptr -= 68;
            grmShaderGroup_DestroyElement68(ptr);
        }

        rage_free(countPtr);
    }
}

/**
 * grmDataBlock_CopyAssign  @ 0x82126A30 | size: 0x5C
 *
 * Copy-assignment operator for a managed graphics data block.
 * If dst != src: frees old data at dst+0, nulls the pointer,
 * then deep-copies from src via grmDataBlock_CopyConstruct.
 */
extern "C" void* grmDataBlock_CopyAssign(void* dst, void* src)
{
    if (dst != src) {
        uint8_t* dstObj = static_cast<uint8_t*>(dst);

        // Free old data
        void* oldData = *reinterpret_cast<void**>(dstObj + 0);
        rage_free(oldData);

        // Clear pointer
        *reinterpret_cast<void**>(dstObj + 0) = nullptr;

        // Copy from source
        grmDataBlock_CopyConstruct(dst, src);
    }

    return dst;
}


// ═══════════════════════════════════════════════════════════════════════════════
//  sysThread — Thread Pool Management
// ═══════════════════════════════════════════════════════════════════════════════

/**
 * sysThread_UnlinkAndDestroy  @ 0x820C88D8 | size: 0x80
 *
 * Unlinks a sysThread from the global thread pool linked list
 * (g_threadpool_head), then calls sysThread_Cleanup and frees the object.
 *
 * Thread pool is an intrusive singly-linked list with 'next' at offset +20.
 */
extern "C" void sysThread_UnlinkAndDestroy(void* self)
{
    // Walk the thread pool linked list to find and unlink this thread
    void** linkPtr = reinterpret_cast<void**>(&g_threadpool_head);
    void* node = *linkPtr;

    if (node != nullptr) {
        for (;;) {
            node = *linkPtr;
            if (node == self)
                break;

            // Advance to node->next (offset +20)
            linkPtr = reinterpret_cast<void**>(
                static_cast<uint8_t*>(node) + 20);
            node = *linkPtr;
            if (node == nullptr)
                break;
        }

        // If found, unlink: prev->next = node->next
        node = *linkPtr;
        if (node != nullptr) {
            void* next = *reinterpret_cast<void**>(
                static_cast<uint8_t*>(node) + 20);
            *linkPtr = next;
        }
    }

    sysThread_Cleanup(self);
    rage_free(self);
}
