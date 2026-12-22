/**
 * at_types.cpp — RAGE string-keyed hash maps, array teardown and references
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Objects here live in 32-bit guest layout, so fields are read through the
 * overlay structs below. Functions with C linkage are the ones C files (or
 * extern "C" declarations) refer to.
 *
 * TODO: atFactory_GetFactory @ 0x822E2E60 is still a stub, because its
 * callers' declarations do not match the original.
 */

#include <cstdint>

extern "C" {
extern "C" void rage_free(void* ptr);          // @ 0x820C00C0 — operator delete, null-safe
extern "C" void* rage_Alloc(uint32_t byteCount);  // @ 0x820DEC88 (was xe_EC88) — operator new
extern "C" char* rage_strDuplicate(const char* text);  // @ 0x820C29E0
}
void atSingleton_0148_p39(void* obj);                                     // @ 0x82460148
void atSingleton_6108(void* source, uint32_t zero, uint32_t* pStart,
                      uint32_t unk6, uint32_t* pSize, int32_t* pMode);    // @ 0x824E6108
int32_t atSingleton_59E8_w(void* owner, uint32_t start, uint32_t size,
                           uint32_t* pStart, uint32_t* pSize, int32_t mode);  // @ 0x824E59E8
void atSingleton_22F0_2h(void* reader, uint32_t start, uint32_t* pSize,
                         int32_t mode);                                   // @ 0x824D22F0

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
constexpr uint32_t VTABLE_ARRAY_OWNER = 0x82037450;
constexpr uint32_t VTABLE_GAME_OBJECT = 0x8203A928;

inline void* GuestPointer(uint32_t address) {
    return reinterpret_cast<void*>(static_cast<uintptr_t>(address));
}

/** Calls virtual slot 0 (the destructor) with the "also free" flag. */
inline void DeleteThroughVtable(void* object) {
    using DestructorFn = void (*)(void*, int);
    (*reinterpret_cast<DestructorFn**>(object))[0](object, 1);
}

struct HashNode {
    char*     m_pKey;   // +0x00  owned by the node
    void*     m_value;  // +0x04
    HashNode* m_pNext;  // +0x08
};

struct HashMap {
    HashNode** m_pBuckets;     // +0x00
    uint16_t   m_bucketCount;  // +0x04
    uint16_t   m_entryCount;   // +0x06
};

HashMap g_hashMap_82617E78;  // @ 0x82617E78 — emptied by atSingleton_Remove

bool StringsEqual(const char* left, const char* right) {
    while (*left != '\0' && *left == *right) {
        ++left;
        ++right;
    }
    return *left == *right;
}

void ClearHashMap(HashMap* map) {
    for (uint32_t bucket = 0; bucket < map->m_bucketCount; ++bucket) {
        HashNode* node = map->m_pBuckets[bucket];
        while (node != nullptr) {
            HashNode* next = node->m_pNext;
            rage_free(node->m_pKey);
            rage_free(node);
            node = next;
        }
    }
    rage_free(map->m_pBuckets);
    map->m_pBuckets = nullptr;
    map->m_entryCount = 0;
    map->m_bucketCount = 0;
}

}  // namespace

// ── Hash maps ───────────────────────────────────────────────────────────────

/** atHashMap_Clear @ 0x8234C0E0 | size: 0x128 — frees every node, key and the buckets. */
extern "C" void atHashMap_Clear(void* container) {
    ClearHashMap(static_cast<HashMap*>(container));
}

/** atHashMap_Init @ 0x8221CAB8 | size: 0x98 — the previous buckets are not freed. */
extern "C" void atHashMap_Init(void* container, uint16_t bucketCount) {
    HashMap* const map = static_cast<HashMap*>(container);
    map->m_bucketCount = bucketCount;
    map->m_pBuckets = new HashNode*[bucketCount];
    for (uint32_t i = 0; i < map->m_bucketCount; ++i) {
        map->m_pBuckets[i] = nullptr;
    }
}

/** Moves all nodes to a new array of buckets. @ 0x8241D940 | size: 0x120 */
static void RehashHashMap(HashMap* map, uint16_t bucketCount) {
    HashNode** const buckets = new HashNode*[bucketCount];
    for (uint32_t i = 0; i < bucketCount; ++i) {
        buckets[i] = nullptr;
    }
    for (uint32_t i = 0; i < map->m_bucketCount; ++i) {
        HashNode* node = map->m_pBuckets[i];
        while (node != nullptr) {
            HashNode* const next = node->m_pNext;
            HashNode*& bucket = buckets[rage::ComputeHash(node->m_pKey) % bucketCount];
            node->m_pNext = bucket;
            bucket = node;
            node = next;
        }
    }
    HashNode** const oldBuckets = map->m_pBuckets;
    map->m_bucketCount = bucketCount;
    delete[] oldBuckets;
    map->m_pBuckets = buckets;
}

/**
 * atHashMap_Insert @ 0x8221C980 | size: 0x138
 *
 * Adds an entry in front of its bucket, without looking for the key first.
 * The original copies the key twice and frees one copy (a string object
 * passed by value).
 */
extern "C" void atHashMap_Insert(void* container, const char* key, void* const* value) {
    HashMap* const map = static_cast<HashMap*>(container);
    if (map->m_bucketCount == 0) {
        atHashMap_Init(map, 11);
    }
    ++map->m_entryCount;
    if (map->m_entryCount == map->m_bucketCount) {
        RehashHashMap(map, atHashMap_ChooseBucketCount(map->m_bucketCount));
    }
    HashNode*& bucket = map->m_pBuckets[rage::ComputeHash(key) % map->m_bucketCount];
    bucket = new HashNode{rage_strDuplicate(key), *value, bucket};
}

/**
 * atHashMap_Find @ 0x8234C208 | size: 0xB0
 *
 * Returns the address of the value stored under `key`, or null.
 */
extern "C" void* atHashMap_Find(void* table, const void* key) {
    const HashMap* map = static_cast<const HashMap*>(table);
    if (map->m_bucketCount == 0) {
        return nullptr;
    }
    const char* text = static_cast<const char*>(key);
    HashNode* node = map->m_pBuckets[rage::ComputeHash(text) % map->m_bucketCount];
    for (; node != nullptr; node = node->m_pNext) {
        if (StringsEqual(text, node->m_pKey)) {
            return &node->m_value;
        }
    }
    return nullptr;
}

/**
 * atHashMap_FindByStringObject @ 0x820CF950 | size: 0xF0
 *
 * As atHashMap_Find, for a key held in a string object (whose first word is
 * the character pointer). Null strings only match each other.
 */
void* atHashMap_FindByStringObject(void* table, const char* const* key) {
    const HashMap* map = static_cast<const HashMap*>(table);
    if (map->m_bucketCount == 0) {
        return nullptr;
    }
    HashNode* node = map->m_pBuckets[rage::ComputeHash(*key) % map->m_bucketCount];
    for (; node != nullptr; node = node->m_pNext) {
        const char* text = *key;
        const char* nodeKey = node->m_pKey;
        const bool match = text == nodeKey ||
                           (text != nullptr && nodeKey != nullptr && StringsEqual(text, nodeKey));
        if (match) {
            return &node->m_value;
        }
    }
    return nullptr;
}

/**
 * atSingleton_Remove @ 0x82151C70 | size: 0x130
 *
 * atHashMap_Clear applied to the global map at 0x82617E78. The argument is
 * not used.
 */
extern "C" void atSingleton_Remove(void* unused) {
    (void)unused;
    ClearHashMap(&g_hashMap_82617E78);
}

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

/** atArray_Destructor @ 0x82177630 | size: 0x58 — frees the buffer at +0x04. */
extern "C" void atArray_Destructor(void* obj) {
    struct ArrayOwner {
        void* m_pVtable;  // +0x00
        void* m_pBuffer;  // +0x04
    };
    ArrayOwner* self = static_cast<ArrayOwner*>(obj);
    self->m_pVtable = GuestPointer(VTABLE_ARRAY_OWNER);
    if (self->m_pBuffer != nullptr) {
        rage_free(self->m_pBuffer);
        self->m_pBuffer = nullptr;
    }
    self->m_pVtable = GuestPointer(VTABLE_DAT_BASE);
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

// ── Growable array of 224-byte elements ─────────────────────────────────────

namespace {

/** What the element represents is not known; names follow offsets. */
struct Element224 {
    float    m_vec00[3];   // +0x00
    uint32_t m_unk0C;      // +0x0C  not initialised
    uint32_t m_unk10[4];   // +0x10
    float    m_unk20[4];   // +0x20
    float    m_vec30[3];   // +0x30
    uint32_t m_unk3C;      // +0x3C  not initialised
    float    m_vec40[4];   // +0x40
    uint32_t m_unk50[2];   // +0x50
    float    m_unk58[16];  // +0x58
    uint32_t m_pad98[2];   // +0x98  neither initialised nor copied
    float    m_vecA0[4];   // +0xA0
    float    m_vecB0[4];   // +0xB0
    uint32_t m_unkC0;      // +0xC0
    float    m_unkC4[4];   // +0xC4
    uint32_t m_padD4[3];   // +0xD4  neither initialised nor copied
};
static_assert(sizeof(Element224) == 224, "element stride used by 0x82132038");

/** atSingleton_B5B0_2h @ 0x8212B5B0 | size: 0xE0 */
void ConstructElement224(Element224* e) {
    for (int i = 0; i < 3; ++i) {
        e->m_vec00[i] = 0.0f;
        e->m_vec30[i] = 0.0f;
    }
    for (int i = 0; i < 4; ++i) {
        e->m_vec40[i] = 1.0f;
        e->m_vecA0[i] = 0.0f;
        e->m_vecB0[i] = 0.0f;
        e->m_unkC4[i] = 0.0f;
        e->m_unk10[i] = 0;
        e->m_unk20[i] = i == 0 ? 1.0f : 0.0f;
    }
    e->m_unk50[0] = 0;
    e->m_unk50[1] = 0;
    for (float& value : e->m_unk58) {
        value = 0.0f;
    }
    e->m_unkC0 = 0;
}

/** atSingleton_B750_2hr @ 0x8212B750 | size: 0xE0 — copies all but the padding. */
void CopyElement224(Element224* to, const Element224* from) {
    const uint32_t* source = reinterpret_cast<const uint32_t*>(from);
    uint32_t* target = reinterpret_cast<uint32_t*>(to);
    for (uint32_t word = 0; word < 0xD4 / 4; ++word) {
        if (word != 0x98 / 4 && word != 0x9C / 4) {
            target[word] = source[word];
        }
    }
}

}  // namespace

/**
 * atSingleton_2038 @ 0x82132038 | size: 0x118
 *
 * Resizes a growable array of Element224 {elements, count, capacity}: builds
 * a new buffer, copies min(count, newCapacity) elements, frees the old one.
 * The element count is not stored with the allocation.
 */
void atSingleton_2038(void* arrayDesc, uint32_t requestedCapacity) {
    struct GrowArray {
        Element224* m_pElements;  // +0x00
        int32_t     m_count;      // +0x04
        int32_t     m_capacity;   // +0x08
    };
    GrowArray* array = static_cast<GrowArray*>(arrayDesc);
    const int32_t newCapacity = static_cast<int32_t>(requestedCapacity);

    Element224* elements = nullptr;
    if (newCapacity > 0) {
        const bool tooLarge = requestedCapacity > 0xFFFFFFFFu / sizeof(Element224);
        const uint32_t bytes = requestedCapacity * static_cast<uint32_t>(sizeof(Element224));
        elements = static_cast<Element224*>(rage_Alloc(tooLarge ? 0xFFFFFFFFu : bytes));
        if (elements != nullptr) {
            for (int32_t i = 0; i < newCapacity; ++i) {
                ConstructElement224(&elements[i]);
            }
        }
    }

    const int32_t copyCount = newCapacity < array->m_count ? newCapacity : array->m_count;
    for (int32_t i = 0; i < copyCount; ++i) {
        CopyElement224(&elements[i], &array->m_pElements[i]);
    }

    Element224* oldElements = array->m_pElements;
    array->m_capacity = newCapacity;
    array->m_count = copyCount;
    rage_free(oldElements);
    array->m_pElements = elements;
}

// ── Miscellaneous ───────────────────────────────────────────────────────────

/**
 * atSingleton_0128_wrh @ 0x82450128 | size: 0xA8
 *
 * Clears the first slot of the pointer table at +0xF4 that holds `item`. The
 * table length is the byte at +0x11 of whatever virtual slot 16 returns.
 */
void atSingleton_0128_wrh(void* self, void* item) {
    uint8_t* object = static_cast<uint8_t*>(self);
    void**& table = *reinterpret_cast<void***>(object + 0xF4);
    if (table == nullptr) {
        return;
    }
    using GetInfoFn = const uint8_t* (*)(void*);
    const auto slotCount = [self]() -> uint32_t {
        return (*static_cast<GetInfoFn**>(self))[16](self)[0x11];
    };
    for (uint16_t i = 0; i < slotCount(); ++i) {
        if (table[i] == item) {
            table[i] = nullptr;
            return;
        }
    }
}

/**
 * atSingleton_23C0 @ 0x824D23C0 | size: 0xD8
 *
 * Fetches the next block for the bit reader of atSingleton_2688. The reader's
 * owner (+0x28) can route the block through 0x824E59E8 when its state word at
 * +0x3C40 is 7 and the reader's +0x20 flag is set.
 */
void atSingleton_23C0(void* pBitStream) {
    uint8_t* reader = static_cast<uint8_t*>(pBitStream);
    int32_t* mode = reinterpret_cast<int32_t*>(reader + 0x18);
    uint32_t start;
    uint32_t size;
    atSingleton_6108(*reinterpret_cast<void**>(reader + 0x2C), 0, &start, 4, &size, mode);

    uint8_t* owner = *reinterpret_cast<uint8_t**>(reader + 0x28);
    if (*reinterpret_cast<int32_t*>(owner + 0x3C40) == 7 &&
        *reinterpret_cast<int32_t*>(reader + 0x20) != 0) {
        uint32_t outStart = start;
        if (atSingleton_59E8_w(owner, start, size, &outStart, &size, *mode) != 0) {
            *reinterpret_cast<int32_t*>(reader + 0x14) = 1;
        }
        if (*reinterpret_cast<int32_t*>(reader + 0x1C) != 0) {
            atSingleton_22F0_2h(reader, outStart, &size, *mode);
        }
        return;
    }
    *reinterpret_cast<uint32_t*>(reader + 0x0C) = start;
    *reinterpret_cast<uint32_t*>(reader + 0x10) = start + size - 1;
}

/**
 * atSingleton_8A48_p42 @ 0x82468A48 | size: 0x58
 *
 * Sets the three vtable pointers of an object with bases at +0, +0x04 and
 * +0x10, then runs 0x82460148 on the base at +0x04.
 */
void atSingleton_8A48_p42(void* self) {
    uint8_t* object = static_cast<uint8_t*>(self);
    *reinterpret_cast<void**>(object) = GuestPointer(0x82005C10);
    *reinterpret_cast<void**>(object + 0x04) = GuestPointer(0x82005BE8);
    *reinterpret_cast<void**>(object + 0x10) = GuestPointer(0x82005B98);
    atSingleton_0148_p39(object + 0x04);
}

// ── Not reconstructed ───────────────────────────────────────────────────────

/**
 * TODO: GetFactory @ 0x822E2E60 takes (search-path stack, path). It makes a
 * relative path absolute, normalises it and pushes it on the stack at
 * 0x825D0080. The callers declare it with one argument, so no path arrives
 * here and nothing is pushed.
 */
extern "C" void atFactory_GetFactory(void* pathStack) {
    (void)pathStack;
}
