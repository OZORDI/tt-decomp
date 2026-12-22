/**
 * xe_buffers.c - allocation of the engine's arrays
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * These are instances of rage::atArray members for different element sizes.
 * Two more that used to be here are defined with their classes:
 *   0x820E73E0  LocomotionStateAnim::ClipList::Resize (locomotion_state.cpp)
 *   0x82160048  audControlMgr::audControlMgr (aud_control_manager.cpp)
 */

#include "xam/xe_buffers.h"

#include <stddef.h>
#include <string.h>

void* rage_Alloc(uint32_t byteCount);  /* operator new @ 0x820DEC88 (was xe_EC88) */

/**
 * new T[count]. The original asks for 0xFFFFFFFF bytes when the size does not
 * fit in 32 bits, and that allocation fails.
 */
static void* AllocateElements(uint32_t count, uint32_t elementSize)
{
    const uint64_t size = (uint64_t)count * elementSize;
    return size <= UINT32_MAX ? rage_Alloc((uint32_t)size) : NULL;
}

/**
 * new T[count] for a type with a destructor. The compiler puts the count in the
 * word before the first element.
 */
static void* AllocateCountedElements(uint32_t count, uint32_t elementSize)
{
    const uint64_t size = (uint64_t)count * elementSize + sizeof(uint32_t);
    uint32_t* const memory = size <= UINT32_MAX ? (uint32_t*)rage_Alloc((uint32_t)size) : NULL;
    if (memory == NULL) {
        return NULL;
    }
    memory[0] = count;
    return memory + 1;
}

/** AllocateU32Buffer @ 0x820C8E30 | size: 0x68 */
void AllocateU32Buffer(XeBuffer* buffer, uint32_t capacity)
{
    buffer->data = capacity != 0 ? AllocateElements(capacity, 4) : NULL;
    buffer->capacity = (uint16_t)capacity;
}

/** AllocateU32BufferZeroed @ 0x820F3508 | size: 0xBC */
void AllocateU32BufferZeroed(XeBuffer* buffer, uint32_t capacity)
{
    void* const elements = capacity != 0 ? AllocateCountedElements(capacity, 4) : NULL;
    if (elements != NULL) {
        memset(elements, 0, (size_t)capacity * 4);
    }
    buffer->data = elements;
    buffer->capacity = (uint16_t)capacity;
}

/** AllocateFixed6Capacity24Bytes @ 0x821362D0 | size: 0x5C */
void AllocateFixed6Capacity24Bytes(XeBuffer* buffer)
{
    buffer->data = rage_Alloc(24);
    buffer->capacity = 6;
}

/** AllocateU32AlignedWithCounter @ 0x82134408 | size: 0x84 */
void AllocateU32AlignedWithCounter(XeBuffer* buffer, uint32_t elementCount)
{
    buffer->data = AllocateElements(elementCount, 4);
    buffer->count = 0;
    buffer->capacity = 0;
}

/** EnsureBufferInit8 @ 0x820F0DA0 | size: 0x60 - one 8-byte element. */
void EnsureBufferInit8(XeBuffer* buffer)
{
    if (buffer->capacity == 0) {
        buffer->capacity = 1;
        buffer->data = rage_Alloc(8);
    }
    buffer->count = 1;
}

static void SetCount(XeBuffer* buffer, uint32_t count, uint32_t elementSize)
{
    if (buffer->capacity == 0) {
        buffer->capacity = (uint16_t)count;
        buffer->data = count != 0 ? AllocateElements(count, elementSize) : NULL;
    }
    buffer->count = (uint16_t)count;
}

/** AllocateU16BufferOnce @ 0x820FFF00 | size: 0x78 */
void AllocateU16BufferOnce(XeBuffer* buffer, uint32_t newCapacity)
{
    SetCount(buffer, newCapacity, 2);
}

/** Allocate64ByteElementBuffer @ 0x8213CBD8 | size: 0x78 */
void Allocate64ByteElementBuffer(XeBuffer* buffer, uint32_t newCapacity)
{
    SetCount(buffer, newCapacity, 64);
}

/** xe_5A70 @ 0x82115A70 | size: 0xCC - 8-byte elements that start as zero. */
void xe_5A70(XeBuffer* buffer, uint32_t newCapacity)
{
    if (buffer->capacity == 0) {
        void* const elements =
            newCapacity != 0 ? AllocateCountedElements(newCapacity, 8) : NULL;
        if (elements != NULL) {
            memset(elements, 0, (size_t)newCapacity * 8);
        }
        buffer->capacity = (uint16_t)newCapacity;
        buffer->data = elements;
    }
    buffer->count = (uint16_t)newCapacity;
}

static void CopyElements(XeBuffer* dest, const XeBuffer* src, uint32_t elementSize)
{
    const uint16_t count = src->count;

    dest->count = count;
    dest->capacity = count;
    dest->data = count != 0 ? AllocateElements(count, elementSize) : NULL;
    /* The original does not check for a failed allocation. */
    if (count != 0 && dest->data != NULL) {
        memcpy(dest->data, src->data, (size_t)count * elementSize);
    }
}

/** CopyVec16Buffer @ 0x82247E78 | size: 0xB0 */
void CopyVec16Buffer(XeBuffer* dest, const XeBuffer* src)
{
    CopyElements(dest, src, 16);
}

/** CopyU32Buffer @ 0x820FD100 | size: 0x9C */
void CopyU32Buffer(XeBuffer* dest, const XeBuffer* src)
{
    CopyElements(dest, src, 4);
}

/* Element of the array that xe_0780 makes. The owning class is not known. */
typedef struct Record56 {
    uint32_t m_unk00;       /* +0x00 */
    uint32_t m_unk04;       /* +0x04 */
    uint32_t m_unk08;       /* +0x08  1 */
    uint32_t m_typeName;    /* +0x0C  guest address of "int" */
    uint32_t m_unk10[5];    /* +0x10 */
    float    m_unk24;       /* +0x24  0 */
    float    m_unk28;       /* +0x28  1 */
    float    m_unk2C;       /* +0x2C  0.001 */
    uint32_t m_unk30;       /* +0x30  1 */
    uint32_t m_unk34;       /* +0x34 */
} Record56;
_Static_assert(sizeof(Record56) == 56, "size of the record at 0x820F0780");

/** xe_0780 @ 0x820F0780 | size: 0x108 */
void xe_0780(XeBuffer* buffer, uint32_t capacity)
{
    static const Record56 kDefault = {
        .m_unk08 = 1, .m_typeName = 0x8202F5B8u,
        .m_unk24 = 0.0f, .m_unk28 = 1.0f, .m_unk2C = 0.001f, .m_unk30 = 1,
    };

    Record56* const records = capacity != 0
        ? (Record56*)AllocateCountedElements(capacity, sizeof(Record56)) : NULL;
    if (records != NULL) {
        for (uint32_t i = 0; i < capacity; ++i) {
            records[i] = kDefault;
        }
    }
    buffer->data = records;
    buffer->capacity = (uint16_t)capacity;
}
