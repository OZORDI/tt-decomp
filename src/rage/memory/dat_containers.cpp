/**
 * dat_containers.cpp — teardown and growth of arrays, maps and dictionaries
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Arrays created with new[] keep their element count in front of the first
 * element: one word before it, or 16 bytes before it for aligned elements.
 */

#include "memory_internal.hpp"

#include "graphics/grc_texture.hpp"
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

/**
 * datPtrArray_DestroyAll @ 0x821350B8 | size: 0x80
 *
 * Frees an array object, its entries and the blocks each entry owns at +0x08
 * and +0x10. Returns the freed object.
 */
void* datPtrArray_DestroyAll(uint8_t* array) {
    for (uint32_t i = 0; i < Field<uint32_t>(array, 4); ++i) {
        void* entry = GuestPointer(static_cast<uint32_t*>(GuestPointer(Field<uint32_t>(array, 0)))[i]);
        if (entry != nullptr) {
            rage_free(GuestPointer(Field<uint32_t>(entry, 0x08)));
            rage_free(GuestPointer(Field<uint32_t>(entry, 0x10)));
            rage_free(entry);
        }
    }
    rage_free(GuestPointer(Field<uint32_t>(array, 0)));
    rage_free(array);
    return array;
}

/**
 * atSingleton_9850 @ 0x82459850 | size: 0x50
 *
 * Unlinks the first node whose word at +0x0C is `key` from the circular list
 * with its sentinel at +0x30, and links the node to itself.
 */
void atSingleton_9850(void* self, uint32_t key) {
    struct ListNode {
        uint32_t m_unk00;  // +0x00
        uint32_t m_next;   // +0x04
        uint32_t m_prev;   // +0x08
        uint32_t m_key;    // +0x0C
    };
    const auto node = [](uint32_t address) { return static_cast<ListNode*>(GuestPointer(address)); };

    const uint32_t sentinel = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(self)) + 0x30;
    for (uint32_t address = node(sentinel)->m_next; address != sentinel; address = node(address)->m_next) {
        ListNode* current = node(address);
        if (current->m_key == key) {
            node(current->m_next)->m_prev = current->m_prev;
            node(current->m_prev)->m_next = current->m_next;
            current->m_next = address;
            current->m_prev = address;
            return;
        }
    }
}

/**
 * atSingleton_9F08_w @ 0x82409F08 | size: 0x300
 *
 * Releases what an object with two parallel pairs of arrays refers to: the
 * reference-counted objects in the arrays at +0x00 and +0x10, and the
 * objects with a count at +0x20 (images) in those at
 * +0x08 and +0x18. Then frees the arrays and the buffers at +0x20, +0x170 and
 * +0x64.
 */
void atSingleton_9F08_w(void* self) {
    const auto element = [self](size_t arrayOffset, int32_t index) {
        return GuestPointer(static_cast<uint32_t*>(GuestPointer(Field<uint32_t>(self, arrayOffset)))[index]);
    };

    for (int32_t i = 0; i < Field<uint16_t>(self, 0x04); ++i) {
        for (const size_t arrayOffset : {size_t{0x00}, size_t{0x10}}) {
            if (void* object = element(arrayOffset, i)) {
                datRef_Release(object);
            }
        }
    }
    for (int32_t i = 0; i < Field<uint16_t>(self, 0x0C); ++i) {
        for (const size_t arrayOffset : {size_t{0x08}, size_t{0x18}}) {
            void* object = element(arrayOffset, i);
            if (object != nullptr && --Field<int32_t>(object, 0x20) == 0) {
                delete static_cast<grcImage*>(object);
            }
        }
    }

    for (const size_t arrayOffset : {size_t{0x00}, size_t{0x10}, size_t{0x08}, size_t{0x18}, size_t{0x20}}) {
        auto& array = Field<SmallArray>(self, arrayOffset);
        rage_free(GuestPointer(array.m_data));
        array = {};
    }
    rage_free(GuestPointer(Field<uint32_t>(self, 0x170)));
    Field<uint32_t>(self, 0x170) = 0;
    rage_free(GuestPointer(Field<uint32_t>(self, 0x64)));
    Field<uint32_t>(self, 0x64) = 0;
    Field<uint32_t>(self, 0x68) = 0;
}
