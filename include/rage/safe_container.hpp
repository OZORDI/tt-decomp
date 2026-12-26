/**
 * safe_container.hpp — base class of the list and the map that can be changed while they are walked through
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The container knows its iterators. An iterator whose element is removed moves to the next one, and its next
 * step then does nothing.
 *
 * The type information names the class as the base of every atSafeDLListSimple and atSafeInBinTree, with the
 * element and the container inside as arguments. It has a vtable of its own, and its destructor stops the
 * iterators. Which functions belong to it and which to the derived classes is not known, except for Stop, which
 * gets the container and the iterator, and for Iterator::Start, of which lists and maps share one copy.
 */
#pragma once

#include <cstdint>

#include "rage/intrusive_list.hpp"

namespace rage {

/** Elements in a Container, which is a DLListSimple or an atInBinTree. It does not own them. */
template <class Element, class Container> class atSafeContainer {
public:
    class Iterator {
    public:
        Iterator() = default;
        explicit Iterator(atSafeContainer& container) : Iterator(container, container.First()) {}
        Iterator(atSafeContainer& container, Element* first) { Start(&container, first); }
        ~Iterator() { Stop(); }
        Iterator(const Iterator&) = delete;
        Iterator& operator=(const Iterator&) = delete;

        void Start(atSafeContainer* container, Element* first);   // @ 0x82415EA0
        void Next();                                              // @ 0x82415520
        void Stop() {                                             // @ 0x82415998
            if (m_pContainer != nullptr) {
                m_pContainer->Stop(this);
            }
        }
        Element* Get() const { return m_pCurrent; }

    private:
        friend class atSafeContainer;

        /** Inlined in the original. */
        void Reset() {
            if (m_pContainer != nullptr) {
                m_pContainer->m_iterators.Remove(this);
            }
            m_pCurrent = nullptr;
            m_pContainer = nullptr;
            m_advances = true;
        }

        Element* m_pCurrent = nullptr;               // +0x00
        atSafeContainer* m_pContainer = nullptr;     // +0x04
        ListLinks<Iterator> m_links;                 // +0x08
        uint8_t m_advances : 1 = 1;                  // +0x10  bit 7; 0 if the current element was removed
                                                     //        and Next() is therefore done
    };

    atSafeContainer() = default;
    atSafeContainer(const atSafeContainer&) = delete;
    atSafeContainer& operator=(const atSafeContainer&) = delete;
    virtual ~atSafeContainer() {     // of the list of rlGamer: @ 0x82369E28, body @ 0x82369D68
        while (m_iterators.First() != nullptr) {
            Stop(m_iterators.First());
        }
    }

    Element* First() const { return m_elements.First(); }
    int GetCount() const { return m_elements.GetCount(); }
    void Remove(Element* element);   // @ 0x823B3D80 for lists, 0x82415C10 for maps
    void Clear() {                   // @ 0x82415898 for lists, 0x82415FE0 for maps
        Iterator iterator(*this);
        while (iterator.Get() != nullptr) {
            Remove(iterator.Get());
        }
    }

protected:
    Container m_elements;                                      // +0x04

private:
    void Stop(Iterator* iterator) { iterator->Reset(); }       // @ 0x823735A8

    DLListSimple<Iterator, &Iterator::m_links> m_iterators;    // +0x10
};

template <class Element, class Container> void atSafeContainer<Element, Container>::Remove(Element* element) {
    for (Iterator* iterator = m_iterators.First(); iterator != nullptr; iterator = iterator->m_links.m_pNext) {
        if (iterator->m_pCurrent == element) {
            if (element != nullptr) {
                iterator->m_pCurrent = Container::Next(element);
            }
            iterator->m_advances = 0;
        }
    }
    m_elements.Remove(element);
}

template <class Element, class Container>
void atSafeContainer<Element, Container>::Iterator::Start(atSafeContainer* container, Element* first) {
    if (container == nullptr || first == nullptr) {
        Reset();
        return;
    }
    m_pCurrent = first;
    m_pContainer = container;
    m_advances = true;
    container->m_iterators.PushBack(this);
}

template <class Element, class Container> void atSafeContainer<Element, Container>::Iterator::Next() {
    if (!m_advances) {
        m_advances = true;
    } else if (m_pCurrent != nullptr) {
        m_pCurrent = Container::Next(m_pCurrent);
    }
    if (m_pCurrent == nullptr && m_pContainer != nullptr) {
        Stop();
    }
}

} // namespace rage
