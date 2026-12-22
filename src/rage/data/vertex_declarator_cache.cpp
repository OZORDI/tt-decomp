/**
 * vertex_declarator_cache.cpp — cache of vertex declarators, keyed by name
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A chained hash map at 0x82607A5C. Nodes own their key and only refer to the
 * declarator. Allocations come from operator new, which the original inlines.
 */

#include "rage/memory/alternate_allocator.hpp"

#include <cstdint>
#include <cstring>

extern "C" {
extern "C" void rage_free(void* ptr);                                 // @ 0x820C00C0 — operator delete
extern "C" void* rage_Alloc(uint32_t byteCount);                      // @ 0x820DEC88 (was xe_EC88) — operator new
extern "C" char* rage_strDuplicate(const char* str);                  // @ 0x820C29E0
uint16_t atHashMap_ChooseBucketCount(uint16_t entryCount);  // @ 0x8223A710
extern "C" void nop_8240E6D0(const char* format, ...);                // @ 0x8240E6D0 — debug print, empty in retail
extern "C" void XMemFree(void* ptr, uint32_t attributes);             // @ 0x820C02D0 (was _locale_register) — frees a physical allocation
}
namespace rage { uint32_t ComputeHash(const char* text); }  // @ 0x8223A818

namespace {

struct DeclaratorNode {
    uint32_t m_name;        // +0x00 — owned string
    uint32_t m_declarator;  // +0x04
    uint32_t m_next;        // +0x08
};
static_assert(sizeof(DeclaratorNode) == 0x0C, "DeclaratorNode size mismatch");

struct DeclaratorMap {
    uint32_t m_buckets;      // +0x00
    uint16_t m_bucketCount;  // +0x04
    uint16_t m_count;        // +0x06
};
static_assert(sizeof(DeclaratorMap) == 0x08, "DeclaratorMap size mismatch");

DeclaratorMap g_declaratorMap;  // @ 0x82607A5C

template <typename T>
T* GuestPointer(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

uint32_t GuestAddress(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

uint32_t* Buckets() {
    return GuestPointer<uint32_t>(g_declaratorMap.m_buckets);
}

/**
 * atSingleton_5138_g @ 0x820F5138 | size: 0x128
 *
 * Moves every node to a new bucket array. The original also receives the map
 * and does not read it.
 */
void Resize(uint16_t bucketCount) {
    auto* buckets = static_cast<uint32_t*>(rage_Alloc(bucketCount * 4u));
    for (uint32_t i = 0; i < bucketCount; ++i) {
        buckets[i] = 0;
    }

    for (uint32_t i = 0; i < g_declaratorMap.m_bucketCount; ++i) {
        uint32_t address = Buckets()[i];
        while (address != 0) {
            auto* node = GuestPointer<DeclaratorNode>(address);
            const uint32_t next = node->m_next;
            uint32_t& head = buckets[rage::ComputeHash(GuestPointer<const char>(node->m_name)) % bucketCount];
            node->m_next = head;
            head = address;
            address = next;
        }
    }

    g_declaratorMap.m_bucketCount = bucketCount;
    rage_free(Buckets());
    g_declaratorMap.m_buckets = GuestAddress(buckets);
}

/**
 * atSingleton_5000 @ 0x820F5000 | size: 0x138
 *
 * Removes and deletes the node called `name`. Returns whether it was found.
 * The original also receives the map and does not read it.
 */
bool Remove(const char* name) {
    if (g_declaratorMap.m_bucketCount == 0) {
        return false;
    }
    uint32_t* link = &Buckets()[rage::ComputeHash(name) % g_declaratorMap.m_bucketCount];
    for (; *link != 0; link = &GuestPointer<DeclaratorNode>(*link)->m_next) {
        auto* node = GuestPointer<DeclaratorNode>(*link);
        const char* nodeName = GuestPointer<const char>(node->m_name);
        if (name != nodeName && (name == nullptr || nodeName == nullptr || strcmp(name, nodeName) != 0)) {
            continue;
        }
        *link = node->m_next;
        rage_free(GuestPointer<char>(node->m_name));
        rage_free(node);
        --g_declaratorMap.m_count;
        return true;
    }
    return false;
}

/** First node in bucket `bucket` or a later one, which `bucket` is moved to. */
uint32_t FirstNodeFrom(int32_t& bucket) {
    for (; bucket < g_declaratorMap.m_bucketCount; ++bucket) {
        if (Buckets()[bucket] != 0) {
            return Buckets()[bucket];
        }
    }
    return 0;
}

}  // namespace

/**
 * atSingleton_4E68_g @ 0x820F4E68 | size: 0x198
 *
 * Adds a declarator. The map starts with 11 buckets and grows when it holds
 * as many nodes as buckets. Returns the new node; if it cannot be allocated,
 * the bucket is emptied and null returned.
 */
void* atSingleton_4E68_g(void* map, const char* name, void* const* declarator) {
    (void)map;
    if (g_declaratorMap.m_bucketCount == 0) {
        g_declaratorMap.m_bucketCount = 11;
        g_declaratorMap.m_buckets = GuestAddress(rage_Alloc(11 * 4));
        for (uint32_t i = 0; i < g_declaratorMap.m_bucketCount; ++i) {
            Buckets()[i] = 0;
        }
    }
    if (++g_declaratorMap.m_count == g_declaratorMap.m_bucketCount) {
        Resize(atHashMap_ChooseBucketCount(g_declaratorMap.m_bucketCount));
    }

    const uint32_t bucket = rage::ComputeHash(name) % g_declaratorMap.m_bucketCount;
    auto* node = static_cast<DeclaratorNode*>(rage_Alloc(sizeof(DeclaratorNode)));
    if (node != nullptr) {
        char* key = rage_strDuplicate(name);
        const uint32_t next = Buckets()[bucket];
        node->m_name = GuestAddress(rage_strDuplicate(key));
        node->m_next = next;
        node->m_declarator = *reinterpret_cast<const uint32_t*>(declarator);
        Buckets()[bucket] = GuestAddress(node);
        rage_free(key);
    } else {
        Buckets()[bucket] = 0;
    }
    return GuestPointer<void>(Buckets()[bucket]);
}

/**
 * rage_4B68 @ 0x820F4B68 | size: 0x188
 *
 * Drops one reference on a declarator. The last one frees it and removes its
 * node from the map.
 */
void rage_4B68(void* declarator) {
    if (declarator == nullptr) {
        return;
    }
    int32_t& references = static_cast<int32_t*>(declarator)[1];
    if (--references != 0) {
        return;
    }
    XMemFree(declarator, 0x24800000);

    int32_t bucket = 0;
    uint32_t address = FirstNodeFrom(bucket);
    while (address != 0) {
        const auto* node = GuestPointer<DeclaratorNode>(address);
        if (node->m_declarator == GuestAddress(declarator)) {
            AlternateAllocatorScope alternateAllocator;
            Remove(GuestPointer<const char>(node->m_name));
            return;
        }
        address = node->m_next;
        if (address == 0) {
            ++bucket;
            address = FirstNodeFrom(bucket);
        }
    }
    nop_8240E6D0("Attempting to delete a declarator not in the cache?");
}
