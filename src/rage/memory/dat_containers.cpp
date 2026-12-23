/**
 * dat_containers.cpp — teardown and growth of arrays, maps and dictionaries
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Arrays created with new[] keep their element count in front of the first
 * element: one word before it, or 16 bytes before it for aligned elements.
 */

#include "memory_internal.hpp"

#include "rage/animation/anim_frame.hpp"

extern void mfResource_Free(void* data, int mode);                  // @ 0x82115B40
extern "C" void datRef_Release(void* ref);                          // @ 0x820C2E18

namespace {

/** {data, u16 count, u16 capacity} */
struct SmallArray {
    uint32_t m_data;      // +0x00
    uint16_t m_count;     // +0x04
    uint16_t m_capacity;  // +0x06
};

/** Animation frame buffer embedded four times in the object below. */
struct EmbeddedFrame {
    uint32_t m_vtable;    // +0x00
    uint32_t m_unk04;     // +0x04
    SmallArray m_data;    // +0x08
};
static_assert(sizeof(EmbeddedFrame) == 0x10, "EmbeddedFrame size mismatch");

void FreeArrayData(const SmallArray& array) {
    if (array.m_capacity != 0) {
        rage_free(GuestPointer(array.m_data));
    }
}

}  // namespace

/**
 * datBase_DestroyWithAnimFrames @ 0x820CB960 | size: 0xE0
 *
 * Destructor of an object with two vtables and four embedded frame buffers,
 * destroyed in reverse order.
 */
void datBase_DestroyWithAnimFrames(atSingleton* obj) {
    Field<uint32_t>(obj, 0) = 0x82028254;
    Field<uint32_t>(obj, 4) = 0x82028260;

    auto* frames = &Field<EmbeddedFrame>(obj, 0x20);
    for (int i = 3; i >= 0; --i) {
        frames[i].m_vtable = 0x8204FCBC;
        AnimFrame_Clear(reinterpret_cast<AnimFrame*>(&frames[i]));
        FreeArrayData(frames[i].m_data);
    }

    Field<uint32_t>(obj, 4) = 0x82027B34;
    Field<uint32_t>(obj, 0) = 0x820276C4;
}

/**
 * datBase_DestroyPointerArray @ 0x820F3468 | size: 0xA0
 *
 * Frees a new[] array of pointers and what they point to.
 */
void datBase_DestroyPointerArray(atSingleton* obj) {
    const auto& array = Field<SmallArray>(obj, 0);
    if (array.m_capacity == 0 || array.m_data == 0) {
        return;
    }
    auto* pointers = static_cast<uint32_t*>(GuestPointer(array.m_data));
    for (int32_t i = static_cast<int32_t>(pointers[-1]) - 1; i >= 0; --i) {
        rage_free(GuestPointer(pointers[i]));
    }
    rage_free(pointers - 1);
}

/**
 * datBase_DestroyArray192 @ 0x8214BE18 | size: 0xD0
 *
 * Frees a new[] array of 192-byte entries, whose first word owns a block, and
 * the two buffers next to it. The array pointer itself is not cleared.
 */
void datBase_DestroyArray192(uint8_t* container) {
    auto* entries = static_cast<uint8_t*>(GuestPointer(Field<uint32_t>(container, 0)));
    if (entries != nullptr) {
        uint8_t* allocation = entries - 16;
        for (int32_t i = Field<int32_t>(allocation, 0) - 1; i >= 0; --i) {
            rage_free(GuestPointer(Field<uint32_t>(entries + static_cast<ptrdiff_t>(i) * 192, 0)));
        }
        rage_free(allocation);
    }

    for (size_t offset = 4; offset <= 8; offset += 4) {
        if (Field<uint32_t>(container, offset) != 0) {
            rage_free(GuestPointer(Field<uint32_t>(container, offset)));
            Field<uint32_t>(container, offset) = 0;
        }
    }
}
