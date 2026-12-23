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

extern "C" void atSingleton_DCE8_gen(void* data);                   // @ 0x8212DCE8
extern void mfResource_Free(void* data, int mode);                  // @ 0x82115B40
extern void atArray_ResizeUint32(void* array, int32_t capacity);    // @ 0x821322B0 (was atSingleton_22B0)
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
 * datPairArray_Append @ 0x82133F30 | size: 0x78
 *
 * Appends two words to an array, growing it by 256 when fewer than three
 * places are left.
 */
void datPairArray_Append(uint8_t* array, uint32_t* key, uint32_t* value) {
    auto& words = Field<LargeArray>(array, 0);
    if (words.m_count + 2 >= words.m_capacity) {
        atArray_ResizeUint32(array, words.m_capacity + 256);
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

/** Links of a node of a binary tree, at +0x34 of the node. */
struct TreeLinks {
    uint32_t m_parent;  // +0x34
    uint32_t m_left;    // +0x38
    uint32_t m_right;   // +0x3C
};

static TreeLinks& LinksOf(uint32_t node) {
    return Field<TreeLinks>(GuestPointer(node), 0x34);
}

/** atSingleton_5F48_2h @ 0x82125F48 | size: 0x78. The next node in order, or null. */
void* atSingleton_5F48_2h(void* /*tree*/, void* start) {
    uint32_t node = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(start));
    if (uint32_t next = LinksOf(node).m_right; next != 0) {
        while (LinksOf(next).m_left != 0) {
            next = LinksOf(next).m_left;
        }
        return GuestPointer(next);
    }
    uint32_t parent = LinksOf(node).m_parent;
    while (parent != 0 && LinksOf(parent).m_left != node) {
        node = parent;
        parent = LinksOf(node).m_parent;
    }
    return GuestPointer(parent);
}

/** Puts `replacement`, which may be null, where the parent of `node` refers to it. */
static void ReplaceInParent(uint32_t node, uint32_t replacement) {
    const uint32_t parent = LinksOf(node).m_parent;
    if (parent == 0) {
        return;
    }
    if (LinksOf(parent).m_left == node) {
        LinksOf(parent).m_left = replacement;
    } else if (LinksOf(parent).m_right == node) {
        LinksOf(parent).m_right = replacement;
    }
}

/**
 * atSingleton_5DC0_2hr @ 0x82125DC0 | size: 0x188
 *
 * Takes a node out of the binary tree {root, node count}. A node with two
 * children is replaced by the next one in order.
 */
void atSingleton_5DC0_2hr(void* tree, void* removed) {
    const auto node = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(removed));
    TreeLinks& links = LinksOf(node);

    uint32_t replacement = links.m_left != 0 ? links.m_left : links.m_right;
    if (links.m_left != 0 && links.m_right != 0) {
        replacement = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(atSingleton_5F48_2h(tree, removed)));
        TreeLinks& next = LinksOf(replacement);
        const uint32_t child = next.m_left != 0 ? next.m_left : next.m_right;
        if (child != 0) {
            LinksOf(child).m_parent = next.m_parent;
        }
        ReplaceInParent(replacement, child);

        next.m_left = links.m_left;
        if (next.m_left != 0) {
            LinksOf(next.m_left).m_parent = replacement;
        }
        next.m_right = links.m_right;
        if (next.m_right != 0) {
            LinksOf(next.m_right).m_parent = replacement;
        }
    }
    if (replacement != 0) {
        LinksOf(replacement).m_parent = links.m_parent;
    }
    ReplaceInParent(node, replacement);
    if (Field<uint32_t>(tree, 0) == node) {
        Field<uint32_t>(tree, 0) = replacement;
    }
    links = {};
    --Field<int32_t>(tree, 4);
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
