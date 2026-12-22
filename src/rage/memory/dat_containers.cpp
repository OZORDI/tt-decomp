/**
 * dat_containers.cpp — teardown and growth of arrays, maps and dictionaries
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Arrays created with new[] keep their element count in front of the first
 * element: one word before it, or 16 bytes before it for aligned elements.
 */

#include "memory_internal.hpp"

void atSingleton_AC28_g(void* self);                                // @ 0x8224AC28
extern "C" void atSingleton_DCE8_gen(void* data);                   // @ 0x8212DCE8
extern void rage_FreeRefCounted(void* object);                      // @ 0x820C36A8
extern void mfResource_Free(void* data, int mode);                  // @ 0x82115B40
namespace rage { void* InitializeSingleton(void* array); }          // @ 0x821A8588 — appends an element
extern void atSingleton_22B0(void* array, int32_t capacity);        // @ 0x821322B0
extern void* atSingleton_5F48_2h(void* unused, void* node);         // @ 0x82125F48 — next node in order
extern void atSingleton_5DC0_2hr(void* tree, void* node);           // @ 0x82125DC0 — detaches a node
extern void grc_12B8(void* object, int32_t deleteFlag);             // @ 0x821512B8
extern "C" void datRef_Release(void* ref);                          // @ 0x820C2E18

namespace {

/** {data, u16 count, u16 capacity} */
struct SmallArray {
    uint32_t m_data;      // +0x00
    uint16_t m_count;     // +0x04
    uint16_t m_capacity;  // +0x06
};

/** {data, s32 count, s32 capacity} */
struct LargeArray {
    uint32_t m_data;      // +0x00
    int32_t m_count;      // +0x04
    int32_t m_capacity;   // +0x08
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
 * pgDictionary_Destroy @ 0x820C33A8 | size: 0x140
 *
 * Releases the linked object at +0x04, drops one reference on every entry of
 * the array at +0x14 (destroying those that reach zero), then frees that
 * array and the one at +0x0C.
 */
void pgDictionary_Destroy(atSingleton* obj) {
    Field<uint32_t>(obj, 0) = 0x82027824;
    if (Field<uint32_t>(obj, 4) != 0) {
        rage_FreeRefCounted(GuestPointer(Field<uint32_t>(obj, 4)));
    }
    Field<uint32_t>(obj, 4) = 0;

    auto& entries = Field<SmallArray>(obj, 0x14);
    for (int32_t i = 0; i < entries.m_count; ++i) {
        void* entry = GuestPointer(static_cast<uint32_t*>(GuestPointer(entries.m_data))[i]);
        uint16_t& references = Field<uint16_t>(entry, 6);
        if (--references == 0) {
            using DestroyFn = void (*)(void* self, int32_t deleteFlag);
            GuestVirtual<DestroyFn>(entry, 0)(entry, 1);
        }
    }
    FreeArrayData(entries);
    FreeArrayData(Field<SmallArray>(obj, 0x0C));
    Field<uint32_t>(obj, 0) = 0x820276C4;
}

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
        atSingleton_AC28_g(&frames[i]);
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
 * datBase_DestroyTreeNode @ 0x82131238 | size: 0xA0
 *
 * Frees an eight-way tree node and everything below it. The node's data at
 * +0x10 is freed only when the word at +0x18 is set. The second argument is
 * not read; the node itself is always freed. Returns the freed node.
 */
void* datBase_DestroyTreeNode(void* node, int deleteFlag) {
    (void)deleteFlag;
    for (int i = 0; i < 8; ++i) {
        void* child = GuestPointer(Field<uint32_t>(node, 0x1C + i * 4));
        if (child != nullptr) {
            datBase_DestroyTreeNode(child, 1);
        }
    }
    if (Field<uint32_t>(node, 0x18) != 0) {
        rage_free(GuestPointer(Field<uint32_t>(node, 0x10)));
    }
    rage_free(node);
    return node;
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
 * datBase_DestroyHashMap @ 0x82156160 | size: 0xC8
 *
 * Frees an array of {data, count, capacity} arrays with their data, and the
 * outer array object. Returns the freed object.
 */
void* datBase_DestroyHashMap(uint8_t* hashMap) {
    auto& outer = Field<SmallArray>(hashMap, 0);
    for (int32_t i = 0; i < outer.m_count; ++i) {
        SmallArray& inner = static_cast<SmallArray*>(GuestPointer(outer.m_data))[i];
        rage_free(GuestPointer(inner.m_data));
        inner.m_data = 0;
        inner.m_count = 0;
        inner.m_capacity = 0;
    }
    if (outer.m_data != 0) {
        mfResource_Free(GuestPointer(outer.m_data), 3);
    }
    outer.m_data = 0;
    outer.m_count = 0;
    outer.m_capacity = 0;
    rage_free(hashMap);
    return hashMap;
}

/**
 * xmlTree_SetAttribute @ 0x821A8218 | size: 0x50
 *
 * Appends {copy of the name, value, 0} to the array of 12-byte entries at
 * +0x08 of a node.
 */
void xmlTree_SetAttribute(void* node, const char* keyStr, uint32_t value) {
    void* entry = rage::InitializeSingleton(static_cast<uint8_t*>(node) + 8);
    void* name = rage_strDuplicate(keyStr);
    rage_free(GuestPointer(Field<uint32_t>(entry, 0)));
    Field<uint32_t>(entry, 0) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(name));
    Field<uint32_t>(entry, 4) = value;
    Field<uint32_t>(entry, 8) = 0;
}

/**
 * datPairArray_Append @ 0x82133F30 | size: 0x78
 *
 * Appends two words to an array, growing it by 256 when fewer than three
 * places are left.
 */
void datPairArray_Append(uint8_t* array, uint32_t* key, uint32_t* value) {
    auto& words = Field<LargeArray>(array, 0);
    if (words.m_count + 2 >= words.m_capacity) {
        atSingleton_22B0(array, words.m_capacity + 256);
    }
    static_cast<uint32_t*>(GuestPointer(words.m_data))[words.m_count] = *key;
    static_cast<uint32_t*>(GuestPointer(words.m_data))[words.m_count + 1] = *value;
    words.m_count += 2;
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
 * datArray_MoveAssign @ 0x82131E18 | size: 0x88
 *
 * Moves the contents of one array to another, destroying the old elements
 * (20-byte entries, see atSingleton_DCE8_gen).
 */
void datArray_MoveAssign(uint8_t* dest, uint8_t* src) {
    if (dest != src) {
        auto& to = Field<LargeArray>(dest, 0);
        auto& from = Field<LargeArray>(src, 0);
        if (to.m_capacity != 0 && to.m_data != 0) {
            atSingleton_DCE8_gen(GuestPointer(to.m_data));
        }
        to = from;
        from.m_data = 0;
        from.m_capacity = 0;
        from.m_count = 0;
    }
}

/**
 * atSingleton_A680_g @ 0x821AA680 | size: 0xD0
 *
 * Array delete for 8-byte elements that own two buffers; the element count is
 * in the word before the first one. Returns the freed allocation.
 */
void* atSingleton_A680_g(void* elements) {
    auto* pointers = static_cast<uint32_t*>(elements);
    uint32_t* header = pointers - 1;
    for (int32_t i = static_cast<int32_t>(*header) - 1; i >= 0; --i) {
        rage_free(GuestPointer(pointers[i * 2 + 1]));
        rage_free(GuestPointer(pointers[i * 2]));
    }
    rage_free(header);
    return header;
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
 * atSingleton_5878 @ 0x82125878 | size: 0x130
 *
 * Deletes every node of the tree at +0x00, starting from its leftmost node
 * (+0x38 is the left child). Nodes go back to the free list of the pool at
 * +0x08, or to operator delete when there is no pool.
 */
void atSingleton_5878(void* tree) {
    uint32_t address = Field<uint32_t>(tree, 0);
    if (address == 0) {
        return;
    }
    while (Field<uint32_t>(GuestPointer(address), 0x38) != 0) {
        address = Field<uint32_t>(GuestPointer(address), 0x38);
    }

    for (void* node = GuestPointer(address); node != nullptr;) {
        void* next = atSingleton_5F48_2h(tree, node);
        atSingleton_5DC0_2hr(tree, node);
        rage_free(GuestPointer(Field<uint32_t>(node, 0x30)));
        void* pool = GuestPointer(Field<uint32_t>(tree, 8));
        if (pool != nullptr) {
            Field<uint32_t>(node, 0) = Field<uint32_t>(pool, 0x10);
            Field<uint32_t>(pool, 0x10) = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(node));
            ++Field<int32_t>(pool, 8);
        } else {
            rage_free(node);
        }
        node = next;
    }
}

/**
 * atSingleton_9F08_w @ 0x82409F08 | size: 0x300
 *
 * Releases what an object with two parallel pairs of arrays refers to: the
 * reference-counted objects in the arrays at +0x00 and +0x10, and the
 * objects with a count at +0x20 (destroyed by 0x821512B8) in those at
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
                grc_12B8(object, 1);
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
