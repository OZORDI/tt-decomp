/**
 * intrusive_list.hpp — doubly linked list whose links are part of its elements
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

namespace rage {

template <class Element> struct ListLinks {
    Element* m_pPrevious = nullptr;   // +0x00
    Element* m_pNext = nullptr;       // +0x04
};

/** List of Elements, which are linked through their member `Link`. It does not own them. */
template <class Element, ListLinks<Element> Element::*Link> class IntrusiveList {
public:
    Element* First() const { return m_pFirst; }
    static Element* Next(const Element* element) { return (element->*Link).m_pNext; }
    int GetCount() const { return m_count; }

    void PushFront(Element* element) {
        ListLinks<Element>& links = element->*Link;
        if (m_pFirst == nullptr) {
            m_pFirst = element;
            m_pLast = element;
            links = {};
        } else {
            Element* first = m_pFirst;
            links.m_pPrevious = (first->*Link).m_pPrevious;
            if (links.m_pPrevious != nullptr) {
                (links.m_pPrevious->*Link).m_pNext = element;
            } else {
                m_pFirst = element;
            }
            (first->*Link).m_pPrevious = element;
            links.m_pNext = first;
        }
        ++m_count;
    }

    void PushBack(Element* element) {   // @ 0x823EC068 for events, 0x824187F8 for messages, 0x8236BED8 for talkers
        ListLinks<Element>& links = element->*Link;
        if (m_pFirst == nullptr) {
            m_pFirst = element;
            m_pLast = element;
            links = {};
        } else {
            Element* last = m_pLast;
            links.m_pNext = (last->*Link).m_pNext;
            if (links.m_pNext != nullptr) {
                (links.m_pNext->*Link).m_pPrevious = element;
            } else {
                m_pLast = element;
            }
            (last->*Link).m_pNext = element;
            links.m_pPrevious = last;
        }
        ++m_count;
    }

    /** Returns the element that came after it. */
    Element* Remove(Element* element) {   // @ 0x82418868 for messages
        ListLinks<Element>& links = element->*Link;
        Element* const next = links.m_pNext;
        if (links.m_pPrevious != nullptr) {
            (links.m_pPrevious->*Link).m_pNext = links.m_pNext;
        } else {
            m_pFirst = links.m_pNext;
        }
        if (links.m_pNext != nullptr) {
            (links.m_pNext->*Link).m_pPrevious = links.m_pPrevious;
        } else {
            m_pLast = links.m_pPrevious;
        }
        links = {};
        --m_count;
        return next;
    }

private:
    Element* m_pFirst = nullptr;   // +0x00
    Element* m_pLast = nullptr;    // +0x04
    int32_t m_count = 0;           // +0x08
};

} // namespace rage
