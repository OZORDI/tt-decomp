/**
 * intrusive_map.hpp — sorted map whose links are part of its elements
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A red-black tree. An element has a MapLink member for each map that it can be in; the map
 * does not own its elements and never allocates. rage::atInBinTree<Key, Element, offset, atLess<Key>>
 * in the original; the names of the functions are ours.
 *
 * The addresses at the functions are those of one copy; the original has one per type of element
 * (order: Insert, Remove, Clear, Find, First, Next, Previous, RotateRight, RotateLeft):
 *
 *   connections by address   823DBA28, 823DBD78, 823DC250, 823DC2B0, 823DC468, 823DC4A0, 823DCE48,
 *                            823DCEB0, 823DCF38
 *   connections by id        823DC508, 823DC7E8, 823DCCE0, 823DCD40, 823DCFC0, -, 823DCFF8,
 *                            823DD060, 823DD0E8
 *   channels by address      82416118, -, -, 82416438, -, -, -, -, -  (netConnection)
 *   peers by address         823EA408, 823EB138, 823EA768, 823EA7C8, 823EA980, 823EA9B8,
 *                            823EB610, 823EB678, 823EB700
 *   members by gamer id      823EC5D8, 823EC930, 823ECE28, 823EA250, 823ECE88, 8236C838,
 *                            823ECEC0, 823ECF28, 823ECFB0
 *   local talkers by id      8236BFF8, 8236C340, 824160B8, 823EA250, -, 8236C838, 823ECEC0,
 *                            823ECF28, 823ECFB0 (the ones they share are those of the members)
 *   other talkers by XUID    8236C900, 8236CBE0, 8236C8A0, 8236D0B8, 8236D1B8, 8236D1F0,
 *                            8236D258, 8236D2C0, 8236D348
 */
#pragma once

#include <cstdint>

extern "C" void rage_DebugLog(const char* format, ...);   // debug output, empty in the shipped game

namespace rage {

/** The links and the key of an element. */
template <class Element, class Key> struct MapLink {
    static constexpr uintptr_t kBlack = 1;

    Element* m_pLeft = nullptr;        // +0x00
    Element* m_pRight = nullptr;       // +0x04
    uintptr_t m_parentAndColor = 0;    // +0x08  address of the parent, kBlack in bit 0
    Key m_key;                         // +0x0C  set by Insert

    Element* GetParent() const { return reinterpret_cast<Element*>(m_parentAndColor & ~kBlack); }
    void SetParent(Element* parent) {
        m_parentAndColor = (m_parentAndColor & kBlack) | reinterpret_cast<uintptr_t>(parent);
    }
    bool IsBlack() const { return (m_parentAndColor & kBlack) != 0; }
    void SetBlack() { m_parentAndColor |= kBlack; }
    void SetRed() { m_parentAndColor &= ~kBlack; }
    void CopyColor(const MapLink& other) {
        m_parentAndColor = (m_parentAndColor & ~kBlack) | (other.m_parentAndColor & kBlack);
    }
};

template <class Key> struct MapKeyLess {
    bool operator()(const Key& a, const Key& b) const { return a < b; }
};

/** Map of Elements, which are linked through their member `Link`. */
template <class Element, class Key, MapLink<Element, Key> Element::*Link, class Less = MapKeyLess<Key>>
class IntrusiveMap {
public:
    IntrusiveMap() : m_isBalanced(true), m_allowsDuplicates(false) {}
    ~IntrusiveMap() { Clear(); }                    // the code of Clear(), e.g. 0x823ECE28

    /** Leaves the elements linked to each other. */
    void Forget() {
        m_pRoot = nullptr;
        m_count = 0;
    }

    int GetCount() const { return m_count; }
    bool IsEmpty() const { return m_count <= 0; }   // @ 0x8236C818

    /** False if the map does not allow a second element with the same key. @ 0x823EA408 */
    bool Insert(const Key& key, Element* element);
    void Remove(Element* element);                  // @ 0x823EB138
    void Clear() {                                  // @ 0x823EA768
        while (!IsEmpty()) {
            Remove(First());
        }
    }

    /** The first element with a key, null if there is none. @ 0x823EA7C8 */
    Element* Find(const Key& key) const;
    Element* First() const {                        // @ 0x823EA980
        return m_pRoot != nullptr ? Leftmost(m_pRoot) : nullptr;
    }
    static Element* Next(const Element* element);       // @ 0x823EA9B8
    static Element* Previous(const Element* element);   // @ 0x823EB610

private:
    using Links = MapLink<Element, Key>;

    static Links& LinksOf(Element* element) { return element->*Link; }
    static const Links& LinksOf(const Element* element) { return element->*Link; }

    static Element* Leftmost(Element* element) {
        while (LinksOf(element).m_pLeft != nullptr) {
            element = LinksOf(element).m_pLeft;
        }
        return element;
    }
    static Element* Rightmost(Element* element) {
        while (LinksOf(element).m_pRight != nullptr) {
            element = LinksOf(element).m_pRight;
        }
        return element;
    }
    static bool IsBlack(const Element* element) {   // no element counts as black
        return element == nullptr || LinksOf(element).IsBlack();
    }
    static void SetBlack(Element* element) {
        if (element != nullptr) {
            LinksOf(element).SetBlack();
        }
    }

    void ReplaceChild(Element* parent, const Element* child, Element* newChild) {
        if (parent == nullptr) {
            m_pRoot = newChild;
        } else if (LinksOf(parent).m_pLeft == child) {
            LinksOf(parent).m_pLeft = newChild;
        } else {
            LinksOf(parent).m_pRight = newChild;
        }
    }
    void RotateRight(Element* element);             // @ 0x823EB678
    void RotateLeft(Element* element);              // @ 0x823EB700
    void BalanceAfterInsert(Element* element);      // inlined in the original
    void BalanceAfterRemove(Element* child);        // inlined in the original

    Element* m_pRoot = nullptr;       // +0x00
    int32_t m_count = 0;              // +0x04
    uint8_t m_pad08;                  // +0x08
    uint8_t m_isBalanced : 1;         // +0x09  bit 7
    uint8_t m_allowsDuplicates : 1;   //        bit 6
};

template <class Element, class Key, MapLink<Element, Key> Element::*Link, class Less>
bool IntrusiveMap<Element, Key, Link, Less>::Insert(const Key& key, Element* element) {
    if (m_pRoot == nullptr) {
        m_pRoot = element;
    } else {
        Element* parent = m_pRoot;
        for (;;) {
            Links& links = LinksOf(parent);
            Element** child;
            if (Less()(key, links.m_key)) {
                child = &links.m_pLeft;
            } else if (Less()(links.m_key, key) || m_allowsDuplicates) {
                child = &links.m_pRight;
            } else {
                rage_DebugLog("Item with key exists");
                return false;
            }
            if (*child == nullptr) {
                *child = element;
                break;
            }
            parent = *child;
        }
        LinksOf(element).SetParent(parent);
    }
    LinksOf(element).m_key = key;
    if (m_isBalanced) {
        BalanceAfterInsert(element);
    }
    ++m_count;
    return true;
}

template <class Element, class Key, MapLink<Element, Key> Element::*Link, class Less>
void IntrusiveMap<Element, Key, Link, Less>::BalanceAfterInsert(Element* element) {
    LinksOf(element).SetRed();
    for (;;) {
        Element* parent = LinksOf(element).GetParent();
        if (parent == nullptr) {
            break;
        }
        Element* grandparent = LinksOf(parent).GetParent();
        if (grandparent == nullptr || IsBlack(parent)) {
            break;
        }
        const bool isLeft = LinksOf(grandparent).m_pLeft == parent;
        Element* uncle = isLeft ? LinksOf(grandparent).m_pRight : LinksOf(grandparent).m_pLeft;
        if (!IsBlack(uncle)) {
            SetBlack(parent);
            SetBlack(uncle);
            LinksOf(grandparent).SetRed();
            element = grandparent;
            continue;
        }
        if (element == (isLeft ? LinksOf(parent).m_pRight : LinksOf(parent).m_pLeft)) {
            // Brings the element to the outer side. The original then takes the parent for the
            // grandparent as well, so the second rotation is one level too low.
            isLeft ? RotateLeft(parent) : RotateRight(parent);
            element = parent;
            parent = LinksOf(element).GetParent();
            grandparent = parent;
        }
        SetBlack(parent);
        LinksOf(grandparent).SetRed();
        isLeft ? RotateRight(grandparent) : RotateLeft(grandparent);
    }
    SetBlack(m_pRoot);
}

template <class Element, class Key, MapLink<Element, Key> Element::*Link, class Less>
void IntrusiveMap<Element, Key, Link, Less>::Remove(Element* element) {
    Links& links = LinksOf(element);
    // An element with two children is replaced by a neighbor, which has one child at most.
    Element* moved = element;
    if (links.m_pLeft != nullptr && links.m_pRight != nullptr) {
        moved = m_count % 2 != 0 ? Next(element) : Previous(element);
    }
    Links& movedLinks = LinksOf(moved);
    Element* child = movedLinks.m_pLeft != nullptr ? movedLinks.m_pLeft : movedLinks.m_pRight;
    if (child != nullptr) {
        LinksOf(child).SetParent(movedLinks.GetParent());
    }
    ReplaceChild(movedLinks.GetParent(), moved, child);
    const bool removedBlack = movedLinks.IsBlack();

    if (moved != element) {
        ReplaceChild(m_pRoot == element ? nullptr : links.GetParent(), element, moved);
        movedLinks.SetParent(links.GetParent());
        movedLinks.m_pLeft = links.m_pLeft;
        movedLinks.m_pRight = links.m_pRight;
        movedLinks.CopyColor(links);
        if (links.m_pLeft != nullptr) {
            LinksOf(links.m_pLeft).SetParent(moved);
        }
        if (links.m_pRight != nullptr) {
            LinksOf(links.m_pRight).SetParent(moved);
        }
    }
    if (m_isBalanced && child != nullptr && removedBlack) {
        BalanceAfterRemove(child);
    }
    links.SetParent(nullptr);
    links.m_pRight = nullptr;
    links.m_pLeft = nullptr;
    --m_count;
}

/**
 * Unlike the usual algorithm this one is not called when a black element without children is
 * removed, and it does not colour the element where it stops.
 */
template <class Element, class Key, MapLink<Element, Key> Element::*Link, class Less>
void IntrusiveMap<Element, Key, Link, Less>::BalanceAfterRemove(Element* element) {
    while (LinksOf(element).GetParent() != nullptr && IsBlack(element)) {
        Element* parent = LinksOf(element).GetParent();
        const bool isLeft = LinksOf(parent).m_pLeft == element;
        const auto near = isLeft ? &Links::m_pLeft : &Links::m_pRight;
        const auto far = isLeft ? &Links::m_pRight : &Links::m_pLeft;

        Element* sibling = LinksOf(parent).*far;
        if (sibling != nullptr && !IsBlack(sibling)) {
            SetBlack(sibling);
            LinksOf(parent).SetRed();
            isLeft ? RotateLeft(parent) : RotateRight(parent);
            parent = LinksOf(element).GetParent();
            sibling = LinksOf(parent).*far;
        }
        if (sibling == nullptr) {
            element = parent;
            continue;
        }
        Element* nearNephew = LinksOf(sibling).*near;
        if (IsBlack(nearNephew) && IsBlack(LinksOf(sibling).*far)) {
            LinksOf(sibling).SetRed();
            element = parent;
            continue;
        }
        if (IsBlack(LinksOf(sibling).*far)) {
            SetBlack(nearNephew);
            LinksOf(sibling).SetRed();
            isLeft ? RotateRight(sibling) : RotateLeft(sibling);
            parent = LinksOf(element).GetParent();
            sibling = LinksOf(parent).*far;
        }
        LinksOf(sibling).CopyColor(LinksOf(parent));
        SetBlack(parent);
        SetBlack(LinksOf(sibling).*far);
        isLeft ? RotateLeft(parent) : RotateRight(parent);
        element = m_pRoot;
    }
}

template <class Element, class Key, MapLink<Element, Key> Element::*Link, class Less>
Element* IntrusiveMap<Element, Key, Link, Less>::Find(const Key& key) const {
    Element* element = m_pRoot;
    while (element != nullptr) {
        if (Less()(LinksOf(element).m_key, key)) {
            element = LinksOf(element).m_pRight;
        } else if (Less()(key, LinksOf(element).m_key)) {
            element = LinksOf(element).m_pLeft;
        } else {
            break;
        }
    }
    if (element != nullptr && m_allowsDuplicates) {
        for (Element* previous = Previous(element);
             previous != nullptr && !Less()(LinksOf(previous).m_key, key) && !Less()(key, LinksOf(previous).m_key);
             previous = Previous(previous)) {
            element = previous;
        }
    }
    return element;
}

template <class Element, class Key, MapLink<Element, Key> Element::*Link, class Less>
Element* IntrusiveMap<Element, Key, Link, Less>::Next(const Element* element) {
    if (LinksOf(element).m_pRight != nullptr) {
        return Leftmost(LinksOf(element).m_pRight);
    }
    Element* parent = LinksOf(element).GetParent();
    while (parent != nullptr && LinksOf(parent).m_pRight == element) {
        element = parent;
        parent = LinksOf(element).GetParent();
    }
    return parent;
}

template <class Element, class Key, MapLink<Element, Key> Element::*Link, class Less>
Element* IntrusiveMap<Element, Key, Link, Less>::Previous(const Element* element) {
    if (LinksOf(element).m_pLeft != nullptr) {
        return Rightmost(LinksOf(element).m_pLeft);
    }
    Element* parent = LinksOf(element).GetParent();
    while (parent != nullptr && LinksOf(parent).m_pLeft == element) {
        element = parent;
        parent = LinksOf(element).GetParent();
    }
    return parent;
}

template <class Element, class Key, MapLink<Element, Key> Element::*Link, class Less>
void IntrusiveMap<Element, Key, Link, Less>::RotateRight(Element* element) {
    Element* child = LinksOf(element).m_pLeft;
    LinksOf(element).m_pLeft = LinksOf(child).m_pRight;
    if (LinksOf(child).m_pRight != nullptr) {
        LinksOf(LinksOf(child).m_pRight).SetParent(element);
    }
    LinksOf(child).SetParent(LinksOf(element).GetParent());
    ReplaceChild(LinksOf(element).GetParent(), element, child);
    LinksOf(child).m_pRight = element;
    LinksOf(element).SetParent(child);
}

template <class Element, class Key, MapLink<Element, Key> Element::*Link, class Less>
void IntrusiveMap<Element, Key, Link, Less>::RotateLeft(Element* element) {
    Element* child = LinksOf(element).m_pRight;
    LinksOf(element).m_pRight = LinksOf(child).m_pLeft;
    if (LinksOf(child).m_pLeft != nullptr) {
        LinksOf(LinksOf(child).m_pLeft).SetParent(element);
    }
    LinksOf(child).SetParent(LinksOf(element).GetParent());
    ReplaceChild(LinksOf(element).GetParent(), element, child);
    LinksOf(child).m_pLeft = element;
    LinksOf(element).SetParent(child);
}

} // namespace rage
