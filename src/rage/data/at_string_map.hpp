/**
 * at_string_map.hpp — hash map from names to objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/**
 * atStringMap — chained hash map with string keys, 0x14 bytes
 *
 * The map copies the keys and does not own the values. It either allocates
 * each node, and then grows when it holds more nodes than buckets, or takes
 * the nodes from a fixed pool with one node per bucket.
 *
 * The names are ours; the original is a template whose name is not known.
 */
class atStringMap {
public:
    struct Node {
        char* m_pKey = nullptr;     // +0x00  in the pool, the byte before it tells if the node is used
        void* m_pValue;             // +0x04
        Node* m_pNext;              // +0x08

        ~Node() { m_pKey = nullptr; }
    };

    int16_t m_maxKeyLength;             // +0x00  of the pool
    bool m_usesPool;                    // +0x02
    bool m_usesCurrentHeap;             // +0x03  otherwise the alternate one
    Node* m_pPool;                      // +0x04
    int32_t m_bucketCount;              // +0x08
    int32_t m_count;                    // +0x0C
    Node** m_ppBuckets;                 // +0x10  allocated when first needed

    atStringMap() : m_maxKeyLength(0), m_usesPool(false), m_usesCurrentHeap(false), m_pPool(nullptr), m_bucketCount(0),
                    m_count(0), m_ppBuckets(nullptr) {}
    /** Does not set what only a map with a pool uses. Inlined in the original. */
    atStringMap(int bucketCount, bool usesCurrentHeap)
        : m_usesPool(false), m_usesCurrentHeap(usesCurrentHeap), m_ppBuckets(nullptr) {
        Init(bucketCount);
    }
    atStringMap(const atStringMap&) = delete;
    atStringMap& operator=(const atStringMap&) = delete;

    void Init(int bucketCount);                         // @ 0x82176788
    void InitPool(int nodeCount, int maxKeyLength);     // @ 0x821765D8
    void Clear();                                       // @ 0x82176878
    bool Insert(const char* key, void* value);          // @ 0x82176B60  false if the key is there already
    bool Remove(const char* key);                       // @ 0x82176D50
    void* Find(const char* key);                        // @ 0x82176FC8  null if there is none

private:
    Node* TakePoolNode(const char* key, void* value, Node* next);   // @ 0x82176A78
    uint32_t GetBucket(const char* key);                            // @ 0x82177070
    int NextPrime(int value) const;                 // @ 0x821771D0
    void Rehash(int bucketCount);                                   // @ 0x82177240
    void DestroyNode(Node* node);
};

/**
 * A map that can be in a list, which is how the program finds the maps that
 * exist from the start when it ends. A map from Create is in no list.
 */
class atListedStringMap : public atStringMap {
public:
    atListedStringMap() = default;
    atListedStringMap(int bucketCount, bool usesCurrentHeap) : atStringMap(bucketCount, usesCurrentHeap) {}

    /**
     * A new map on the heap. `poolSize` and `maxKeyLength` are not used: the
     * map allocates its nodes. The map itself comes from the heap that its
     * nodes will come from. @ 0x821764E0
     */
    static atListedStringMap* Create(int bucketCount, int poolSize, int maxKeyLength, bool usesCurrentHeap);
    /** Takes a map out of the list, if it is there, and deletes it. @ 0x820C88D8 */
    static void Destroy(atListedStringMap* map);

    atListedStringMap* m_pNext = nullptr;   // +0x14
};

extern atListedStringMap* g_threadpool_head;  // @ 0x825EBCBC  an atListedStringMap, the first in the list
