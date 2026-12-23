/**
 * aud_string_map.hpp — hash map with string keys, as used by the audio banks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>
#include <cstring>

namespace rage {

/** Copy of a text with its length, 8 bytes. An empty key has no text. */
class audStringKey {
public:
    /** @ 0x82162C68 | size: 0x70 */
    explicit audStringKey(const char* pText) {
        if (pText == nullptr) {
            return;
        }
        // The original leaves room for more text (0x8223A8D0).
        const size_t length = strlen(pText);
        m_length = static_cast<uint16_t>(length);
        m_capacity = static_cast<uint16_t>((length + 16) & ~size_t{15});
        m_pText = new char[m_capacity];
        memcpy(m_pText, pText, length + 1);
    }
    ~audStringKey() { delete[] m_pText; }
    audStringKey(const audStringKey&) = delete;
    audStringKey& operator=(const audStringKey&) = delete;

    const char* GetText() const { return m_length != 0 ? m_pText : ""; }

private:
    char*    m_pText = nullptr;  // +0x00
    uint16_t m_length = 0;       // +0x04
    uint16_t m_capacity = 0;     // +0x06
};

/**
 * Chained hash map, 8 bytes. The number of buckets grows to the next number of a fixed table when the map is full. The
 * order of ForEach is that of the original, because a search over several banks returns the first match.
 */
template <typename T>
class audStringMap {
public:
    audStringMap() = default;
    ~audStringMap() { Clear(); }
    audStringMap(const audStringMap&) = delete;
    audStringMap& operator=(const audStringMap&) = delete;

    /** Returns the place of a key's value, or null when there is none @ 0x82165268 | size: 0xCC. */
    const T* FindValue(const char* pKey) const {
        if (m_numBuckets == 0) {
            return nullptr;
        }
        for (const Node* pNode = m_pBuckets[Hash(pKey) % m_numBuckets]; pNode; pNode = pNode->m_pNext) {
            if (strcmp(pKey, pNode->m_key.GetText()) == 0) {
                return &pNode->m_value;
            }
        }
        return nullptr;
    }

    /** The same for values that are pointers: null when there is none. */
    T Find(const char* pKey) const {
        const T* const pValue = FindValue(pKey);
        return pValue ? *pValue : nullptr;
    }

    /** Adds a value without looking for an existing one @ 0x823065B8 | size: 0x1A0. */
    void Insert(const char* pKey, T value) {
        if (m_numBuckets == 0) {
            Rehash(kFirstNumBuckets);
        }
        if (++m_numNodes == m_numBuckets) {
            Rehash(GetNumBuckets(m_numNodes));
        }
        Node*& pBucket = m_pBuckets[Hash(pKey) % m_numBuckets];
        pBucket = new Node(pKey, value, pBucket);
    }

    /** Removes a key, but does not delete its value @ 0x82163080 | size: 0x110. */
    bool Remove(const char* pKey) {
        if (m_numBuckets == 0) {
            return false;
        }
        for (Node** ppLink = &m_pBuckets[Hash(pKey) % m_numBuckets]; *ppLink; ppLink = &(*ppLink)->m_pNext) {
            Node* const pNode = *ppLink;
            if (strcmp(pKey, pNode->m_key.GetText()) == 0) {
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
        for (uint32_t i = 0; i < m_numBuckets; ++i) {
            Node* pNode = m_pBuckets[i];
            while (pNode) {
                Node* const pNext = pNode->m_pNext;
                delete pNode;
                pNode = pNext;
            }
        }
        delete[] m_pBuckets;
        m_pBuckets = nullptr;
        m_numNodes = 0;
        m_numBuckets = 0;
    }

    /** Calls the function for each value until it returns true. */
    template <typename Function>
    void ForEach(Function function) const {
        for (uint32_t i = 0; i < m_numBuckets; ++i) {
            for (const Node* pNode = m_pBuckets[i]; pNode; pNode = pNode->m_pNext) {
                if (function(pNode->m_value)) {
                    return;
                }
            }
        }
    }

    /** For this number of keys or more @ 0x82306758 | size: 0x13C. */
    void Reserve(uint32_t numBuckets) { Rehash(numBuckets); }

private:
    static constexpr uint32_t kFirstNumBuckets = 11;

    struct Node {
        Node(const char* pKey, T value, Node* pNext) : m_key(pKey), m_value(value), m_pNext(pNext) {}

        audStringKey m_key;    // +0x00
        T            m_value;  // +0x08
        Node*        m_pNext;  // +0x0C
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

    // @ 0x82306758 | size: 0x13C
    void Rehash(uint32_t numBuckets) {
        Node** const pBuckets = new Node*[numBuckets]();
        for (uint32_t i = 0; i < m_numBuckets; ++i) {
            Node* pNode = m_pBuckets[i];
            while (pNode) {
                Node* const pNext = pNode->m_pNext;
                Node*& pBucket = pBuckets[Hash(pNode->m_key.GetText()) % numBuckets];
                pNode->m_pNext = pBucket;
                pBucket = pNode;
                pNode = pNext;
            }
        }
        delete[] m_pBuckets;
        m_pBuckets = pBuckets;
        m_numBuckets = static_cast<uint16_t>(numBuckets);
    }

    Node**   m_pBuckets = nullptr;  // +0x00
    uint16_t m_numBuckets = 0;      // +0x04
    uint16_t m_numNodes = 0;        // +0x06
};

}  // namespace rage
