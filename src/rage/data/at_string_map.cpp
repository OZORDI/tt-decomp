/**
 * at_string_map.cpp — hash map from names to objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "at_string_map.hpp"

#include <cstring>

#include "rage/memory/alternate_allocator.hpp"

extern "C" {
char* rage_strDuplicate(const char* text);              // @ 0x820C29E0
void rage_free(void* memory);                           // @ 0x820C00C0
}
extern void rage_debugLog(const void* format, ...);     // @ 0x8240E6D0, no-op in the shipped game

extern void* g_threadpool_head;    // @ 0x825EBCBC  an atListedStringMap, the first in the list

constexpr int kMinBucketCount = 100;

/** atStringMap::InitPool @ 0x821765D8 | size: 0x1B0 */
void atStringMap::InitPool(int nodeCount, int maxKeyLength) {
    Init(nodeCount);
    m_usesPool = true;
    m_maxKeyLength = static_cast<int16_t>(maxKeyLength);
    {
        AlternateAllocatorScope alternateAllocator(!m_usesCurrentHeap);
        m_pPool = new Node[static_cast<uint32_t>(m_bucketCount)];
    }

    // One block holds the keys, each with the byte that tells if it is used.
    char* const keys = new char[static_cast<uint32_t>((m_maxKeyLength + 1) * m_bucketCount)];
    for (int i = 0; i < m_bucketCount; ++i) {
        m_pPool[i].m_pKey = keys + i * (m_maxKeyLength + 1) + 1;
        m_pPool[i].m_pKey[-1] = 0;
    }
}

/** atStringMap::Init @ 0x82176788 | size: 0xEC — an empty map with at least `bucketCount` buckets. */
void atStringMap::Init(int bucketCount) {
    Clear();
    m_bucketCount = NextPrime(bucketCount < kMinBucketCount ? kMinBucketCount : bucketCount);
    m_count = 0;
    {
        AlternateAllocatorScope alternateAllocator(!m_usesCurrentHeap);
        delete[] m_ppBuckets;
    }
    m_ppBuckets = nullptr;
}

void atStringMap::DestroyNode(Node* node) {
    rage_free(node->m_pKey);
    delete node;
}

/** atStringMap::Clear @ 0x82176878 | size: 0x1FC */
void atStringMap::Clear() {
    if (m_ppBuckets == nullptr) {
        return;
    }
    {
        AlternateAllocatorScope alternateAllocator(!m_usesCurrentHeap);
        if (m_usesPool) {
            delete[] (m_pPool[0].m_pKey - 1);
            delete[] m_pPool;
            m_pPool = nullptr;
        } else {
            for (int i = 0; i < m_bucketCount; ++i) {
                for (Node* node = m_ppBuckets[i]; node != nullptr;) {
                    Node* const next = node->m_pNext;
                    DestroyNode(node);
                    node = next;
                }
            }
        }
        delete[] m_ppBuckets;
    }
    m_ppBuckets = nullptr;
    m_count = 0;
}

/**
 * atStringMap::TakePoolNode @ 0x82176A78 | size: 0xE8
 *
 * As in the original, the first node is returned when none is free, and
 * nothing checks the length of the key.
 */
atStringMap::Node* atStringMap::TakePoolNode(const char* key, void* value, Node* next) {
    for (int i = 0; i < m_bucketCount; ++i) {
        Node* const node = &m_pPool[i];
        if (node->m_pKey[-1] == 0) {
            strcpy(node->m_pKey, key);
            node->m_pValue = value;
            node->m_pNext = next;
            node->m_pKey[-1] = 1;
            return node;
        }
    }
    rage_debugLog("Couldn't find an empty hash table slot");
    return m_pPool;
}

/** atStringMap::Insert @ 0x82176B60 | size: 0x1F0 */
bool atStringMap::Insert(const char* key, void* value) {
    if (m_usesPool && m_pPool == nullptr) {
        InitPool(m_bucketCount, m_maxKeyLength);
    }
    const uint32_t bucket = GetBucket(key);
    Node* const first = m_ppBuckets[bucket];
    for (const Node* node = first; node != nullptr; node = node->m_pNext) {
        if (strcmp(node->m_pKey, key) == 0) {
            return false;
        }
    }

    if (m_usesPool) {
        m_ppBuckets[bucket] = TakePoolNode(key, value, first);
        ++m_count;
        return true;
    }
    {
        AlternateAllocatorScope alternateAllocator(!m_usesCurrentHeap);
        Node* const node = new Node;
        node->m_pKey = rage_strDuplicate(key);
        node->m_pValue = value;
        node->m_pNext = first;
        m_ppBuckets[bucket] = node;
    }
    ++m_count;
    if (m_count > m_bucketCount) {
        Rehash(m_bucketCount * 4);
    }
    return true;
}

/** atStringMap::Remove @ 0x82176D50 | size: 0x278 — frees everything with the last node. */
bool atStringMap::Remove(const char* key) {
    if (m_ppBuckets == nullptr) {
        return false;
    }
    Node** link = &m_ppBuckets[GetBucket(key)];
    while (*link != nullptr && strcmp((*link)->m_pKey, key) != 0) {
        link = &(*link)->m_pNext;
    }
    Node* const node = *link;
    if (node == nullptr) {
        return false;
    }
    *link = node->m_pNext;
    if (m_usesPool) {
        node->m_pKey[-1] = 0;
    } else {
        AlternateAllocatorScope alternateAllocator(!m_usesCurrentHeap);
        DestroyNode(node);
    }
    if (--m_count == 0) {
        Clear();
    }
    return true;
}

/** atStringMap::Find @ 0x82176FC8 | size: 0xA8 */
void* atStringMap::Find(const char* key) {
    if (m_ppBuckets != nullptr) {
        for (const Node* node = m_ppBuckets[GetBucket(key)]; node != nullptr; node = node->m_pNext) {
            if (strcmp(node->m_pKey, key) == 0) {
                return node->m_pValue;
            }
        }
    }
    return nullptr;
}

/** atStringMap::GetBucket @ 0x82177070 | size: 0x160 — also creates the buckets. */
uint32_t atStringMap::GetBucket(const char* key) {
    if (m_ppBuckets == nullptr) {
        {
            AlternateAllocatorScope alternateAllocator(!m_usesCurrentHeap);
            m_ppBuckets = new Node*[static_cast<uint32_t>(m_bucketCount)];
        }
        memset(m_ppBuckets, 0, m_bucketCount * sizeof(Node*));
    }
    uint32_t hash = 0;
    for (; *key != '\0'; ++key) {
        hash = (hash << 4) + static_cast<uint32_t>(static_cast<signed char>(*key));
        if (const uint32_t top = hash & 0xF0000000u) {
            hash ^= top ^ (top >> 24);
        }
    }
    return hash % static_cast<uint32_t>(m_bucketCount);
}

/** atStringMap::NextPrime @ 0x821771D0 | size: 0x70 — `value` or the next odd prime above it; above 3 only. */
int atStringMap::NextPrime(int value) const {
    if (value % 2 == 0) {
        ++value;
    }
    for (int divisor = 3; divisor <= value / 2; divisor += 2) {
        if (value % divisor == 0) {
            value += 2;
            divisor = 1;
        }
    }
    return value;
}

/**
 * atStringMap::Rehash @ 0x82177240 | size: 0x234
 *
 * Insert never grows a map with a pool, so that path is not used. It would
 * free the nodes of the pool one by one.
 */
void atStringMap::Rehash(int bucketCount) {
    const int oldBucketCount = m_bucketCount;
    Node** const oldBuckets = m_ppBuckets;
    m_bucketCount = NextPrime(bucketCount);

    AlternateAllocatorScope alternateAllocator(!m_usesCurrentHeap);
    m_ppBuckets = new Node*[static_cast<uint32_t>(m_bucketCount)];
    memset(m_ppBuckets, 0, m_bucketCount * sizeof(Node*));
    if (m_usesPool) {
        m_count = 0;
    }
    for (int i = 0; i < oldBucketCount; ++i) {
        for (Node* node = oldBuckets[i]; node != nullptr;) {
            Node* const next = node->m_pNext;
            if (m_usesPool) {
                Insert(node->m_pKey, node->m_pValue);
                DestroyNode(node);
            } else {
                Node*& first = m_ppBuckets[GetBucket(node->m_pKey)];
                node->m_pNext = first;
                first = node;
            }
            node = next;
        }
    }
    delete[] oldBuckets;
}

/** atStringMap::Clear under the name the start-up code uses. */
extern "C" void rage_ThreadPool_Cleanup(void* map) {
    static_cast<atStringMap*>(map)->Clear();
}

/** atListedStringMap::Create @ 0x821764E0 | size: 0xF8 (was game_64E0) */
atListedStringMap* atListedStringMap::Create(int bucketCount, int /*poolSize*/, int /*maxKeyLength*/,
                                             bool usesCurrentHeap) {
    AlternateAllocatorScope alternateAllocator(!usesCurrentHeap);
    auto* const map = new atListedStringMap;
    map->m_usesCurrentHeap = usesCurrentHeap;
    map->Init(bucketCount);
    return map;
}

/** atListedStringMap::Destroy @ 0x820C88D8 | size: 0x80 (was rage_88D8) */
void atListedStringMap::Destroy(atListedStringMap* map) {
    auto** link = reinterpret_cast<atListedStringMap**>(&g_threadpool_head);
    while (*link != nullptr && *link != map) {
        link = &(*link)->m_pNext;
    }
    if (*link != nullptr) {
        *link = (*link)->m_pNext;
    }
    map->Clear();
    rage_free(map);
}
