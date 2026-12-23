/**
 * rage_memory.cpp — small functions on arrays and objects whose classes are not known yet
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstddef>
#include <cstdint>
#include <cstring>

// Forward declarations of C functions from heap.c
extern "C" {
    void rage_free(void* ptr);
}

extern "C" char* rage_strDuplicate(const char* str);  // @ 0x820C29E0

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

/* ── External dependencies for atSingleton bit stream ─────────────────────── */

/* Bit stream refill function @ 0x824D23C0 */
extern void BitReader_FetchBlock(void* pBitStream);

/** Bit reader state used by BitReader_RefillAtEnd / BitReader_FetchBlock. */
struct BitReader {
    uint64_t       m_accumulator;  // +0x00  bits, most significant first
    int32_t        m_bitCount;     // +0x08
    const uint8_t* m_pRead;        // +0x0C  next byte to consume
    const uint8_t* m_pLast;        // +0x10  last valid byte (inclusive)
    int32_t        m_error;        // +0x14  0 = none; set to 2 on underflow
    int32_t        m_mode;         // +0x18  1 = more data can be fetched
};

/**
 * BitReader_RefillAtEnd @ 0x824D2688 (was atSingleton_2688) | size: 0xC0
 *
 * Moves every remaining byte of the current block into the accumulator. If
 * that leaves m_bitCount non-negative it returns 0. Otherwise (or when no byte
 * was left) mode 1 fetches more data and returns 1; any other mode records an
 * underflow once m_bitCount is below -16 and returns 0.
 */
int BitReader_RefillAtEnd(void* pBitStream) {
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
        BitReader_FetchBlock(reader);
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
