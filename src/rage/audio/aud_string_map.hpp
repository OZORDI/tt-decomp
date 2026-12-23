/**
 * aud_string_map.hpp — hash map with string keys, as used by the audio banks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace rage {

/**
 * Chained hash map. The number of buckets grows to the next number of a fixed table when the map is full. The order of
 * ForEach is that of the original, because a search over several banks returns the first match.
 */
template <typename T>
class audStringMap {
public:
    audStringMap() = default;
    ~audStringMap() { Clear(); }
    audStringMap(const audStringMap&) = delete;
    audStringMap& operator=(const audStringMap&) = delete;

    /** Returns the value of a key, or null when there is none @ 0x82165268 | size: 0xCC. */
    T Find(const char* pKey) const {
        for (const Node* pNode = GetBucket(pKey); pNode; pNode = pNode->m_pNext) {
            if (pNode->m_key == pKey) {
                return pNode->m_value;
            }
        }
        return nullptr;
    }

    /** Adds a value without looking for an existing one @ 0x823065B8 | size: 0x1A0. */
    void Insert(const char* pKey, T value) {
        if (m_buckets.empty()) {
            m_buckets.resize(GetNumBuckets(0));
        }
        if (++m_numNodes == m_buckets.size()) {
            Rehash(GetNumBuckets(m_numNodes));
        }
        Node*& pBucket = m_buckets[Hash(pKey) % m_buckets.size()];
        pBucket = new Node{pKey, value, pBucket};
    }

    /** Removes a key, but does not delete its value @ 0x82163080 | size: 0x110. */
    bool Remove(const char* pKey) {
        if (m_buckets.empty()) {
            return false;
        }
        for (Node** ppLink = &m_buckets[Hash(pKey) % m_buckets.size()]; *ppLink; ppLink = &(*ppLink)->m_pNext) {
            Node* const pNode = *ppLink;
            if (pNode->m_key == pKey) {
                *ppLink = pNode->m_pNext;
                delete pNode;
                --m_numNodes;
                return true;
            }
        }
        return false;
    }

    /** Removes every key, but does not delete the values @ 0x82165140 | size: 0x124. */
    void Clear() {
        for (Node* pNode : m_buckets) {
            while (pNode) {
                Node* const pNext = pNode->m_pNext;
                delete pNode;
                pNode = pNext;
            }
        }
        m_buckets.clear();
        m_numNodes = 0;
    }

    /** Calls the function for each value until it returns true. */
    template <typename Function>
    void ForEach(Function function) const {
        for (const Node* pNode : m_buckets) {
            for (; pNode; pNode = pNode->m_pNext) {
                if (function(pNode->m_value)) {
                    return;
                }
            }
        }
    }

    /** For this number of keys or more @ 0x82306758 | size: 0x13C. */
    void Reserve(uint32_t numBuckets) { Rehash(numBuckets); }

private:
    struct Node {
        std::string m_key;    // +0x00
        T           m_value;  // +0x08
        Node*       m_pNext;  // +0x0C
    };

    // ELF hash over signed characters @ 0x8223A818 | size: 0x50.
    static uint32_t Hash(const char* pText) {
        uint32_t hash = 0;
        for (; *pText; ++pText) {
            hash = (hash << 4) + static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(*pText)));
            const uint32_t highBits = hash & 0xF0000000;
            hash ^= highBits ^ (highBits >> 24);
        }
        return hash;
    }

    // Next larger number of buckets @ 0x8223A710 | size: 0x108. The original returns 0 above the last one.
    static uint32_t GetNumBuckets(uint32_t numNodes) {
        static constexpr uint32_t kSizes[] = {11,   29,   59,   107,  191,   331,   563,   953,
                                              1609, 2729, 4621, 7841, 13297, 22571, 38351, 65167};
        for (const uint32_t size : kSizes) {
            if (numNodes < size) {
                return size;
            }
        }
        return 0;
    }

    const Node* GetBucket(const char* pKey) const {
        return m_buckets.empty() ? nullptr : m_buckets[Hash(pKey) % m_buckets.size()];
    }

    // @ 0x82306758 | size: 0x13C
    void Rehash(uint32_t numBuckets) {
        std::vector<Node*> buckets(numBuckets);
        for (Node* pNode : m_buckets) {
            while (pNode) {
                Node* const pNext = pNode->m_pNext;
                Node*& pBucket = buckets[Hash(pNode->m_key.c_str()) % numBuckets];
                pNode->m_pNext = pBucket;
                pBucket = pNode;
                pNode = pNext;
            }
        }
        m_buckets.swap(buckets);
    }

    std::vector<Node*> m_buckets;     // +0x00 and +0x04
    uint32_t           m_numNodes = 0;  // +0x06
};

}  // namespace rage
