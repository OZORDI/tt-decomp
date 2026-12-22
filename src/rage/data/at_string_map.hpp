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

    int16_t m_maxKeyLength = 0;         // +0x00  of the pool
    bool m_usesPool = false;            // +0x02
    bool m_usesCurrentHeap = false;     // +0x03  otherwise the alternate one
    Node* m_pPool = nullptr;            // +0x04
    int32_t m_bucketCount = 0;          // +0x08
    int32_t m_count = 0;                // +0x0C
    Node** m_ppBuckets = nullptr;       // +0x10  allocated when first needed

    atStringMap() = default;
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
