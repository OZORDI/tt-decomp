/**
 * safe_map.hpp — sorted map of elements that can be changed while it is walked through
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The counterpart of atSafeDLListSimple, with the same base class atSafeContainer. In the original the arguments
 * are the key, the element, the offset of the links, the order and 1.
 */
#pragma once

#include "rage/intrusive_map.hpp"
#include "rage/safe_container.hpp"

namespace rage {

/** Map of Elements, which are linked through their member `Link`. It does not own them. */
template <class Element, class Key, MapLink<Element, Key> Element::*Link>
class atSafeInBinTree : public atSafeContainer<Element, atInBinTree<Element, Key, Link>> {
public:
    /** vtables 0x820785EC and 0x82078604 (the base class), @ 0x82415DF0 and 0x82415E50, body @ 0x82415B38 */
    ~atSafeInBinTree() override = default;

    Element* Find(const Key& key) const { return this->m_elements.Find(key); }
    void Insert(const Key& key, Element* element) { this->m_elements.Insert(key, element); }
};

} // namespace rage
