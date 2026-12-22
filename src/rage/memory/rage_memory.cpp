/**
 * rage_memory.cpp — RAGE Engine Memory Management (C++ namespace wrappers)
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * This file provides C++ namespace wrappers for the C-based memory functions
 * implemented in src/crt/heap.c. The linker expects rage:: namespaced symbols
 * when C++ code calls these functions.
 */

#include <cstddef>
#include <cstdint>
#include <cstring>

// Forward declarations of C functions from heap.c
extern "C" {
    void rage_free(void* ptr);
    void* sysMemAllocator_Allocate(void* ptr, size_t size);
    uint8_t rage_FindSingleton(void* ptr);
}

extern "C" char* rage_strDuplicate(const char* str);  // @ 0x820C29E0

// Forward declarations for functions defined in stubs.cpp
void SinglesNetworkClient_4FB0_g(void* a);
void jumptable_5C20(void* a);
void hsmContext_5BC8_fw(void* a);
void hsmContext_5B40_w(void* a);
void atSingleton_2038(void* a, uint32_t b);
void atSingleton_22B0(void* arrayDesc, int32_t newCapacity);

namespace rage {

struct grcTexture;

/**
 * rage_free @ 0x820C00C0 | size: 0x60
 * 
 * C++ namespace wrapper for the canonical RAGE heap free function.
 * Delegates to the C implementation in heap.c.
 */
void rage_free(void* ptr) {
    ::rage_free(ptr);
}

/**
 * rage_alloc_aligned
 * 
 * Allocate aligned memory from the RAGE heap.
 * Delegates to sysMemAllocator_Allocate.
 * 
 * @param size      Size in bytes to allocate
 * @param alignment Alignment requirement (power of 2)
 * @return          Aligned pointer, or nullptr on failure
 */
void* rage_alloc_aligned(uint32_t size, uint32_t alignment) {
    // sysMemAllocator_Allocate uses the first parameter as alignment hint
    return sysMemAllocator_Allocate((void*)(uintptr_t)alignment, size);
}

// ============================================================================
// Singleton Management Functions
// ============================================================================

/**
 * FindSingleton
 * 
 * Check if a pointer is owned by a registered singleton.
 * Delegates to the C implementation.
 */
uint8_t FindSingleton(void* ptr) {
    return ::rage_FindSingleton(ptr);
}

/**
 * UnregisterSingleton @ 0x820C29E0 | size: 0x74
 *
 * Despite the name this duplicates a string (see string_duplicate.cpp). Some
 * callers declare it as returning void and others as returning the copy.
 */
void* UnregisterSingleton(void const* ptr) {
    return rage_strDuplicate(static_cast<const char*>(ptr));
}

/**
 * UnbindObject @ 0x8218B410 | size: 0x2E0
 *
 * Stand-in that does nothing. The original is the body of pongPlayer's
 * destructor; see pongPlayer_Destruct() in atSingleton.cpp.
 */
void UnbindObject(void* obj1, void* obj2) {
    (void)obj1;
    (void)obj2;
}

/**
 * NotifyObservers @ 0x8225E998 | size: 0xD0
 *
 * Stand-in that does nothing. The original is a message argument reader,
 * Message_ReadArguments() in src/game/match/pong_context.cpp, and callers
 * should use that instead.
 */
void NotifyObservers(void* obj, void* event, unsigned int* eventType) {
    (void)obj;
    (void)event;
    (void)eventType;
}

/**
 * Release @ 0x8246BC00 | size: 0x58
 *
 * Drops one reference from the count at +0x04 and, when it reaches zero,
 * calls virtual slot 3 (+0x0C). The original also returns the remaining count
 * (0 after the slot 3 call); the callers' declaration discards it.
 */
void Release(grcTexture* texture) {
    struct RefCounted {
        void**  vtable;      // +0x00
        int32_t m_refCount;  // +0x04
    };
    auto* object = reinterpret_cast<RefCounted*>(texture);
    if (--object->m_refCount == 0) {
        using OnZeroFn = void (*)(void*);
        reinterpret_cast<OnZeroFn>(object->vtable[3])(object);
    }
}

} // namespace rage

// ═══════════════════════════════════════════════════════════════════════════
// atSingleton Template Functions
// ═══════════════════════════════════════════════════════════════════════════

/**
 * atSingleton_6F38_p33 @ 0x821C6F38 | size: 0x14
 * 
 * Clears a specific flag field and jumps to network client initialization.
 * Sets field at offset 0x127EC (75756) to zero.
 * 
 * @param obj    Pointer to singleton object
 */
void atSingleton_6F38_p33(void* obj) {
    // Calculate offset: (1 << 16) | 75756 = 0x127EC = 75756
    const uint32_t offset = 0x127EC;
    
    // Clear the flag field
    *(uint32_t*)((char*)obj + offset) = 0;
    
    // Continue to network client initialization
    SinglesNetworkClient_4FB0_g(obj);
}

/**
 * atSingleton_4D18_w @ 0x82244D18 | size: 0x20
 * 
 * Checks if the least significant bit of a 16-bit field is set.
 * Returns boolean result as uint8_t.
 * 
 * @param obj    Pointer to object with flags at offset 0
 * @return       1 if LSB is set, 0 otherwise
 */
uint8_t atSingleton_4D18_w(void* obj) {
    // Load 16-bit value from object
    uint16_t value = *(uint16_t*)obj;
    
    // Check if least significant bit is set
    bool isSet = (value & 0x1) != 0;
    
    return isSet ? 1 : 0;
}

/**
 * atSingleton_vfn_6 @ 0x82222BF0 | size: 0x24
 * 
 * Validates that an index is within valid range.
 * Checks if index is non-negative and less than count stored at offset +4.
 * 
 * @param obj      Pointer to singleton object
 * @param index    Index to validate
 * @return         1 if index is valid, 0 otherwise
 */
uint8_t atSingleton_vfn_6(void* obj, int32_t index) {
    // Check if index is negative
    if (index < 0) {
        return 0;
    }
    
    // Load count from object
    uint32_t count = *(uint32_t*)((char*)obj + 4);
    
    // Check if index is within bounds
    if (index < (int32_t)count) {
        return 1;
    }
    
    return 0;
}

/**
 * atSingleton_E3F0_p44 @ 0x8225E3F0 | size: 0x18
 * 
 * Clears a 16-byte region starting at offset 128.
 * Initializes four consecutive 32-bit fields to zero.
 * 
 * @param obj    Pointer to object
 */
void atSingleton_E3F0_p44(void* obj) {
    // Clear 16 bytes (4 x uint32_t) starting at offset 128
    *(uint32_t*)((char*)obj + 128) = 0;
    *(uint32_t*)((char*)obj + 132) = 0;
    *(uint32_t*)((char*)obj + 136) = 0;
    *(uint32_t*)((char*)obj + 140) = 0;
}

/**
 * atSingleton_EB38_p @ 0x8225EB38 | size: 0x18
 * 
 * Indirect function call wrapper.
 * Loads function pointer from object and calls it with adjusted parameters.
 * 
 * @param wrapper    Wrapper object containing function pointer at offset 0
 * @param arg1       First argument (becomes r3 in call)
 * @param arg2       Second argument (becomes r4 in call)
 */
extern "C" void atSingleton_EB38_p(void* wrapper, void* arg1, void* arg2) {
    // Load function pointer from wrapper
    typedef void (*FuncPtr)(void*, void*);
    FuncPtr func = *(FuncPtr*)wrapper;
    
    // Call function with arguments
    func(arg1, arg2);
}

/**
 * atSingleton_6BC0_w @ 0x821C6BC0 | size: 0x38
 * 
 * Conditional state machine dispatcher based on game mode.
 * Routes to different handlers based on mode value at offset +12.
 * 
 * @param obj    Pointer to game state object
 */
void atSingleton_6BC0_w(void* obj) {
    // Load global game state pointer
    uint32_t* globalState = *(uint32_t**)0x8271A33C;
    
    // Load mode from global state
    int32_t mode = *(int32_t*)((char*)globalState + 12);
    
    if (mode == 1) {
        // Mode 1: Jump table handler
        jumptable_5C20(obj);
        return;
    }
    
    if (mode == 3) {
        // Mode 3: HSM context handler
        hsmContext_5BC8_fw(obj);
        return;
    }
    
    // Default: Clear flag at offset 0x127EC
    const uint32_t offset = 0x127EC;  // (1 << 16) | 75756
    *(uint32_t*)((char*)obj + offset) = 0;
}

/**
 * atSingleton_6108_p33 @ 0x821C6108 | size: 0x38
 * 
 * Similar to atSingleton_6BC0_w but routes to different handler for mode 3.
 * Conditional state machine dispatcher with alternate mode 3 handler.
 * 
 * @param obj    Pointer to game state object
 */
void atSingleton_6108_p33(void* obj) {
    // Load global game state pointer
    uint32_t* globalState = *(uint32_t**)0x8271A33C;
    
    // Load mode from global state
    int32_t mode = *(int32_t*)((char*)globalState + 12);
    
    if (mode == 1) {
        // Mode 1: Jump table handler
        jumptable_5C20(obj);
        return;
    }
    
    if (mode == 3) {
        // Mode 3: Alternate HSM context handler
        hsmContext_5B40_w(obj);
        return;
    }
    
    // Default: Clear flag at offset 0x127EC
    const uint32_t offset = 0x127EC;  // (1 << 16) | 75756
    *(uint32_t*)((char*)obj + offset) = 0;
}

/**
 * atSingleton_D078_fw @ 0x8212D078 | size: 0x58
 * 
 * Dynamic array allocator with automatic growth.
 * Checks if array is full and expands capacity if needed.
 * Returns pointer to next available slot.
 * 
 * @param array    Pointer to dynamic array structure
 * @return         Pointer to next available element
 */
void* atSingleton_D078_fw(void* array) {
    // Load current capacity and count
    uint32_t capacity = *(uint32_t*)((char*)array + 8);
    uint32_t count = *(uint32_t*)((char*)array + 4);
    
    // Check if array is full
    if (count == capacity) {
        // Expand capacity by 256 elements
        uint32_t newCapacity = capacity + 256;
        atSingleton_22B0(array, newCapacity);
    }
    
    // Get base pointer to array data
    void* data = *(void**)array;
    
    // Calculate offset to next element (4 bytes per element)
    uint32_t offset = count * 4;
    
    // Increment count
    *(uint32_t*)((char*)array + 4) = count + 1;
    
    // Return pointer to next element
    return (void*)((char*)data + offset);
}

/**
 * atSingleton_2150_fw @ 0x82132150 | size: 0x58
 * 
 * Dynamic array allocator for larger elements (224 bytes each).
 * Similar to atSingleton_D078_fw but with different element size.
 * 
 * @param array    Pointer to dynamic array structure
 * @return         Pointer to next available element
 */
void* atSingleton_2150_fw(void* array) {
    // Load current capacity and count
    uint32_t capacity = *(uint32_t*)((char*)array + 8);
    uint32_t count = *(uint32_t*)((char*)array + 4);
    
    // Check if array is full
    if (count == capacity) {
        // Expand capacity by 256 elements
        uint32_t newCapacity = capacity + 256;
        atSingleton_2038(array, newCapacity);
    }
    
    // Get base pointer to array data
    void* data = *(void**)array;
    
    // Calculate offset to next element (224 bytes per element)
    uint32_t offset = count * 224;
    
    // Increment count
    *(uint32_t*)((char*)array + 4) = count + 1;
    
    // Return pointer to next element
    return (void*)((char*)data + offset);
}


/* ── External dependencies for atSingleton bit stream ─────────────────────── */

/* Bit stream refill function @ 0x824D23C0 */
extern void atSingleton_23C0(void* pBitStream);

/** Bit reader state used by atSingleton_2688 / atSingleton_23C0. */
struct BitReader {
    uint64_t       m_accumulator;  // +0x00  bits, most significant first
    int32_t        m_bitCount;     // +0x08
    const uint8_t* m_pRead;        // +0x0C  next byte to consume
    const uint8_t* m_pLast;        // +0x10  last valid byte (inclusive)
    int32_t        m_error;        // +0x14  0 = none; set to 2 on underflow
    int32_t        m_mode;         // +0x18  1 = more data can be fetched
};

/**
 * atSingleton_2688 @ 0x824D2688 | size: 0xC0
 *
 * Moves every remaining byte of the current block into the accumulator. If
 * that leaves m_bitCount non-negative it returns 0. Otherwise (or when no byte
 * was left) mode 1 fetches more data and returns 1; any other mode records an
 * underflow once m_bitCount is below -16 and returns 0.
 */
int atSingleton_2688(void* pBitStream) {
    auto* reader = static_cast<BitReader*>(pBitStream);

    if (reader->m_pRead <= reader->m_pLast) {
        const uint8_t* read = reader->m_pRead;
        do {
            // sld takes the low 7 bits of the shift; 64..127 produce zero.
            uint32_t shift = static_cast<uint32_t>(40 - reader->m_bitCount) & 0x7F;
            uint64_t byte = *read++;
            reader->m_bitCount += 8;
            reader->m_accumulator += shift < 64 ? byte << shift : 0;
        } while (read <= reader->m_pLast);
        reader->m_pRead = read;
        if (reader->m_bitCount >= 0) {
            return 0;
        }
    }

    if (reader->m_mode == 1) {
        atSingleton_23C0(reader);
        return 1;
    }
    if (reader->m_bitCount < -16) {
        if (reader->m_error == 0) {
            reader->m_error = 2;
        }
        reader->m_bitCount = 127;
    }
    return 0;
}


/* ── External dependencies for atSingleton batch 2 ───────────────────────── */


/* operator new @ 0x820DEC88 */
extern "C" void* rage_Alloc(uint32_t byteCount);

/**
 * atSingleton_9C18_2hr @ 0x820D9C18 | size: 0x58
 *
 * Follows [0x8271A2F8] -> +0x14 -> +0x2608 -> first word and reports whether
 * bits 0 and 2 of that word are both set.
 */
uint8_t atSingleton_9C18_2hr() {
    uint8_t* globalObject = *(uint8_t**)0x8271A2F8;
    uint8_t* level1 = *(uint8_t**)(globalObject + 0x14);
    uint32_t* flagWord = *(uint32_t**)(level1 + 0x2608);
    uint32_t flags = *flagWord;
    return (flags & 0x1) != 0 && (flags & 0x4) != 0;
}

/** Array header shared by the destructors below: an element count is stored
 *  in the word before the first element. */
struct CountedArray {
    void*    m_pElements;   // +0x00
    uint16_t m_unk04;       // +0x04
    uint16_t m_capacity;    // +0x06  zero means nothing was allocated
};

/**
 * atSingleton_dtor_7628 @ 0x820E7628 | size: 0xB0
 *
 * Destroys an array of 28-byte elements in reverse order. Each element starts
 * with its own CountedArray whose buffer is released; then the allocation
 * itself is freed.
 */
void atSingleton_dtor_7628(void* element) {
    auto* array = static_cast<CountedArray*>(element);
    if (array->m_capacity == 0 || array->m_pElements == nullptr) {
        return;
    }
    uint32_t* header = static_cast<uint32_t*>(array->m_pElements) - 1;
    int32_t count = static_cast<int32_t>(*header);
    uint8_t* cursor = static_cast<uint8_t*>(array->m_pElements) + count * 28;
    for (int32_t i = count - 1; i >= 0; i--) {
        cursor -= 28;
        auto* inner = reinterpret_cast<CountedArray*>(cursor);
        if (inner->m_capacity != 0) {
            rage_free(inner->m_pElements);
        }
    }
    rage_free(header);
}

/**
 * atSingleton_74B8 @ 0x820E74B8 | size: 0x68
 *
 * Destroys an array of 8-byte CountedArray elements in reverse order, each
 * through atSingleton_dtor_7628, then frees the allocation.
 */
void atSingleton_74B8(void* obj) {
    auto* array = static_cast<CountedArray*>(obj);
    if (array->m_capacity == 0 || array->m_pElements == nullptr) {
        return;
    }
    uint32_t* header = static_cast<uint32_t*>(array->m_pElements) - 1;
    int32_t count = static_cast<int32_t>(*header);
    uint8_t* cursor = static_cast<uint8_t*>(array->m_pElements) + count * 8;
    for (int32_t i = count - 1; i >= 0; i--) {
        cursor -= 8;
        atSingleton_dtor_7628(cursor);
    }
    rage_free(header);
}

/**
 * atSingleton_8620 @ 0x820C8620 | size: 0x78 (120 bytes)
 *
 * Destroys an array of objects with virtual destructors. Each element is
 * 80 bytes, and destruction proceeds in reverse order. Objects are accessed
 * via a vtable pointer at offset +0, and the virtual destructor is called
 * with a "deleting" flag of 1.
 *
 * @param data  Pointer to first element (allocation header at data - 16)
 */
void atSingleton_8620(void* data) {
    uint8_t* base = (uint8_t*)data;
    uint32_t* header = (uint32_t*)(base - 16);
    uint32_t elementCount = *header;

    int32_t remaining = (int32_t)elementCount - 1;

    if (remaining >= 0) {
        // Calculate stride: count + count*4 = count*5, then *16 = count*80
        // End pointer = data + count*80 + 64
        uint32_t totalStride = (elementCount + elementCount * 4) * 16;
        uint8_t* cursor = base + totalStride + 64;

        for (int32_t i = remaining; i >= 0; i--) {
            cursor -= 80;
            void* objPtr = *(void**)cursor;
            if (objPtr != nullptr) {
                // Call virtual destructor (vtable slot 0) with deleting=1
                uint32_t* vtable = *(uint32_t**)objPtr;
                typedef void (*VDtorFn)(void*, int);
                VDtorFn vdtor = (VDtorFn)vtable[0];
                vdtor(objPtr, 1);
            }
        }
    }

    // Free allocation base
    rage_free(header);
}

/**
 * atSingleton_5F48_2h @ 0x82125F48 | size: 0x74 (116 bytes)
 *
 * Finds the last (rightmost) node in a binary tree by following the right
 * child pointer chain. If the initial right child is null, walks up the
 * parent chain to find the nearest ancestor where we came from the left.
 *
 * @param unused  Unused first parameter
 * @param node    Starting tree node with parent at +52, right child at +56, left child at +60
 * @return        Pointer to the found node, or nullptr if tree is empty
 */
void* atSingleton_5F48_2h(void* unused, void* node) {
    (void)unused;
    uint8_t* current = (uint8_t*)node;

    // Check right child first (offset +60)
    void* rightChild = *(void**)((char*)current + 60);
    if (rightChild != nullptr) {
        // Follow right child's left-child chain to find in-order successor
        uint8_t* cursor = (uint8_t*)rightChild;
        void* next = *(void**)(cursor + 56);
        while (next != nullptr) {
            cursor = (uint8_t*)next;
            next = *(void**)(cursor + 56);
        }
        return cursor;
    }

    // No right child - walk up parent chain
    while (true) {
        void* parent = *(void**)((char*)current + 52);
        if (parent == nullptr) {
            break;
        }

        // Check if current is the right child of parent
        void* parentRight = *(void**)((char*)parent + 56);
        if (parentRight == current) {
            return (void*)parent;
        }

        current = (uint8_t*)parent;
    }

    return nullptr;
}

/**
 * atSingleton_BF40_2h @ 0x8212BF40 | size: 0x74 (116 bytes)
 *
 * Reads or writes an animation property value based on a direction flag.
 * If the flag at offset +4 is non-zero (read mode), calls vtable slot 39
 * to read a uint16 property by index. If zero (write mode), calls vtable
 * slot 3 to get a uint16 value and stores it to the output.
 *
 * @param wrapper  Object with data pointer at +0 and direction flag at +4
 * @param value    Pointer to uint16 value (read source or write destination)
 */
void atSingleton_BF40_2h(void* wrapper, void* value) {
    uint8_t direction = *(uint8_t*)((char*)wrapper + 4);
    void* obj = *(void**)wrapper;

    if (direction != 0) {
        // Read mode: call vtable slot 39 with property index from value
        uint32_t* vtable = *(uint32_t**)obj;
        uint16_t index = *(uint16_t*)value;
        typedef void (*ReadFn)(void*, uint16_t);
        ReadFn readFunc = (ReadFn)vtable[39];
        readFunc(obj, index);
        return;
    }

    // Write mode: call vtable slot 3 to get uint16 value
    uint32_t* vtable = *(uint32_t**)obj;
    typedef uint16_t (*GetFn)(void*);
    GetFn getFunc = (GetFn)vtable[3];
    uint16_t result = getFunc(obj);
    *(uint16_t*)value = result;
}

/**
 * atSingleton_8D30_p42 @ 0x82118D30 | size: 0x88
 *
 * Asks the provider at wrapper+0x04 for a string (virtual slot 1, 64-byte
 * buffer), looks that string up through the function pointer at +0x398 of the
 * object at [0x826063B8] (called with that object's +0x38C sub-object), and
 * stores the resulting byte at obj+0x1BC.
 */
void atSingleton_8D30_p42(void* obj, void* wrapper) {
    char name[64];
    name[0] = 0;
    memset(name + 1, 0, 63);

    void* provider = *(void**)((char*)wrapper + 0x04);
    typedef void (*GetNameFn)(void*, char*, int);
    ((GetNameFn)(*(uint32_t**)provider)[1])(provider, name, 64);

    uint8_t* lookup = *(uint8_t**)0x826063B8 + 0x38C;
    typedef uint8_t (*LookupFn)(void*, char*);
    LookupFn find = *(LookupFn*)(lookup + 0x0C);
    *((uint8_t*)obj + 0x1BC) = find(lookup, name);
}

/**
 * atSingleton_DCE8_gen @ 0x8212DCE8 | size: 0xA8
 *
 * Destroys an array of 20-byte entries in reverse order, then frees the
 * allocation (element count in the word before the first entry). An entry owns
 * the buffer at +0x08 when the word at +0x10 is non-zero.
 */
extern "C" void atSingleton_DCE8_gen(void* data) {
    uint8_t* base = (uint8_t*)data;
    uint32_t* header = (uint32_t*)(base - 4);
    int32_t count = (int32_t)*header;
    uint8_t* entry = base + count * 20;
    for (int32_t i = count - 1; i >= 0; i--) {
        entry -= 20;
        if (*(int32_t*)(entry + 0x10) != 0) {
            rage_free(*(void**)(entry + 0x08));
        }
    }
    rage_free(header);
}

/**
 * atSingleton_DB60 @ 0x8212DB60 | size: 0xB8
 *
 * Destroys an array of 20-byte entries in reverse order, then frees the
 * allocation. An entry owns a nested array at +0x08 (destroyed by
 * atSingleton_DCE8_gen when the word at +0x10 is non-zero) and a buffer at +0.
 */
void atSingleton_DB60(void* data) {
    uint8_t* base = (uint8_t*)data;
    uint32_t* header = (uint32_t*)(base - 4);
    int32_t count = (int32_t)*header;
    uint8_t* entry = base + count * 20;
    for (int32_t i = count - 1; i >= 0; i--) {
        entry -= 20;
        if (*(int32_t*)(entry + 0x10) != 0) {
            void* nested = *(void**)(entry + 0x08);
            if (nested != nullptr) {
                atSingleton_DCE8_gen(nested);
            }
        }
        rage_free(*(void**)entry);
    }
    rage_free(header);
}

/**
 * atSingleton_DC18 @ 0x8212DC18 | size: 0xCC (204 bytes)
 *
 * Assignment operator for a dynamic array of uint32 elements.
 * Copies count and data from source to destination, reallocating the
 * backing buffer if needed. If the source has elements, allocates new
 * storage via operator new and copies element-by-element.
 *
 * @param dst  Destination array descriptor (data at +0, count at +4, capacity at +8)
 * @param src  Source array descriptor
 * @return     Pointer to destination
 */
void* atSingleton_DC18(void* dst, void* src) {
    if (dst == src) {
        return dst;
    }

    uint8_t* dstBase = (uint8_t*)dst;
    uint8_t* srcBase = (uint8_t*)src;

    // Free existing data if allocated
    int32_t dstCapacity = *(int32_t*)(dstBase + 8);
    if (dstCapacity != 0) {
        void* dstData = *(void**)dstBase;
        rage_free(dstData);
    }

    // Copy count and set capacity
    int32_t srcCount = *(int32_t*)(srcBase + 4);
    *(int32_t*)(dstBase + 4) = srcCount;
    *(int32_t*)(dstBase + 8) = srcCount;

    if (srcCount != 0) {
        // Allocate new buffer: count * 4 bytes, with overflow check
        uint32_t allocSize = (uint32_t)srcCount * 4;
        if ((uint32_t)srcCount > 0x3FFFFFFF) {
            allocSize = (uint32_t)-1;
        }
        void* newData = rage_Alloc(allocSize);
        *(void**)dstBase = newData;
    } else {
        *(void**)dstBase = nullptr;
    }

    // Copy elements
    int32_t count = *(int32_t*)(dstBase + 4);
    if (count > 0) {
        for (int32_t i = 0; i < count; i++) {
            uint32_t* srcData = *(uint32_t**)srcBase;
            uint32_t* dstData = *(uint32_t**)dstBase;
            dstData[i] = srcData[i];
            count = *(int32_t*)(dstBase + 4);
        }
    }

    return dst;
}

/** Growable array header: buffer, element count, capacity. */
struct GrowArray {
    void*   m_pData;     // +0x00
    int32_t m_count;     // +0x04
    int32_t m_capacity;  // +0x08
};

/**
 * Shared body of atSingleton_F5C0_h (two-byte elements) and atSingleton_22B0
 * (four-byte elements): allocate, copy min(count, newCapacity) elements, free
 * the old buffer. A byte count that would overflow becomes 0xFFFFFFFF.
 */
template <typename T>
static void ResizeGrowArray(GrowArray* array, int32_t newCapacity) {
    T* newData = nullptr;
    if (newCapacity > 0) {
        uint32_t limit = 0xFFFFFFFFu / sizeof(T);
        uint32_t bytes = (uint32_t)newCapacity > limit ? 0xFFFFFFFFu
                                                       : (uint32_t)newCapacity * (uint32_t)sizeof(T);
        newData = (T*)rage_Alloc(bytes);
    }
    int32_t copyCount = newCapacity < array->m_count ? newCapacity : array->m_count;
    for (int32_t i = 0; i < copyCount; i++) {
        newData[i] = ((T*)array->m_pData)[i];
    }
    void* oldData = array->m_pData;
    array->m_capacity = newCapacity;
    array->m_count = copyCount;
    rage_free(oldData);
    array->m_pData = newData;
}

/** atSingleton_F5C0_h @ 0x8212F5C0 | size: 0xD8 — resize an array of uint16_t. */
void atSingleton_F5C0_h(void* arrayDesc, int32_t newCapacity) {
    ResizeGrowArray<uint16_t>((GrowArray*)arrayDesc, newCapacity);
}

/** atSingleton_22B0 @ 0x821322B0 | size: 0xD8 — resize an array of uint32_t. */
void atSingleton_22B0(void* arrayDesc, int32_t newCapacity) {
    ResizeGrowArray<uint32_t>((GrowArray*)arrayDesc, newCapacity);
}
