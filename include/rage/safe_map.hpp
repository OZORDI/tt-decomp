/**
 * safe_map.hpp — sorted map of elements that can be changed while it is walked through
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The counterpart of atSafeDLListSimple: the map knows its iterators, and an iterator whose element is
 * removed moves to the next one. In the original the arguments are the key, the element, the offset of the links,
 * the order and 1, and the class has the base class atSafeContainer<Element, atInBinTree<...>>.
 */
#pragma once

#include <cstdint>

#include "rage/intrusive_list.hpp"
#include "rage/intrusive_map.hpp"

namespace rage {

/** Map of Elements, which are linked through their member `Link`. It does not own them. */
template <class Element, class Key, MapLink<Element, Key> Element::*Link> class atSafeInBinTree {
public:
    using Map = atInBinTree<Element, Key, Link>;

    class Iterator {
    public:
        Iterator(atSafeInBinTree& map, Element* first) { Start(map, first); }
        ~Iterator() { Stop(); }
        Iterator(const Iterator&) = delete;
        Iterator& operator=(const Iterator&) = delete;

        void Stop() {   // @ 0x82415998
            if (m_pMap == nullptr) {
                return;
            }
            m_pMap->m_iterators.Remove(this);
            m_pCurrent = nullptr;
            m_pMap = nullptr;
            m_advances = true;
        }
        Element* Get() const { return m_pCurrent; }

    private:
        friend class atSafeInBinTree;

        void Start(atSafeInBinTree& map, Element* first) {   // @ 0x82415EA0, for lists as well
            if (first != nullptr) {
                m_pCurrent = first;
                m_pMap = &map;
                map.m_iterators.PushBack(this);
            }
        }

        Element* m_pCurrent = nullptr;   // +0x00
        atSafeInBinTree* m_pMap = nullptr;       // +0x04
        ListLinks<Iterator> m_links;     // +0x08
        uint8_t m_advances : 1 = 1;      // +0x10  bit 7; 0 if the current element was removed
    };

    atSafeInBinTree() = default;
    atSafeInBinTree(const atSafeInBinTree&) = delete;
    atSafeInBinTree& operator=(const atSafeInBinTree&) = delete;
    /** vtables 0x820785EC and 0x82078604 (the base class), @ 0x82415DF0 and 0x82415E50, body @ 0x82415B38 */
    virtual ~atSafeInBinTree() {
        while (m_iterators.First() != nullptr) {
            m_iterators.First()->Stop();
        }
    }

    Element* Find(const Key& key) const { return m_map.Find(key); }
    void Insert(const Key& key, Element* element) { m_map.Insert(key, element); }

    void Remove(Element* element) {   // @ 0x82415C10
        for (Iterator* iterator = m_iterators.First(); iterator != nullptr;
             iterator = iterator->m_links.m_pNext) {
            if (iterator->m_pCurrent == element) {
                if (element != nullptr) {
                    iterator->m_pCurrent = Map::Next(element);
                }
                iterator->m_advances = 0;
            }
        }
        m_map.Remove(element);
    }

    void Clear() {   // @ 0x82415FE0
        Iterator iterator(*this, m_map.First());
        while (iterator.Get() != nullptr) {
            Remove(iterator.Get());
        }
    }

private:
    Map m_map;                                                 // +0x04
    DLListSimple<Iterator, &Iterator::m_links> m_iterators;   // +0x10
};

} // namespace rage
