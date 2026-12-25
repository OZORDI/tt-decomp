/**
 * safe_list.hpp — list of handlers that can be changed while it is walked through
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The list knows its iterators. An iterator whose handler is removed moves to the next one, and
 * its next step then does nothing. In the original the second argument is the offset of the links, and the
 * class has the base class atSafeContainer<Handler, DLListSimple<Handler, 0>>.
 *
 * The original has one copy per type of element; those that only differ in types were merged by its
 * linker. The addresses at the functions are those of one copy. The others:
 *
 *   netConnectionManager::CxnRecord        Remove 0x824157C8, PushBack 0x82415688, Iterator() 0x82415940,
 *                                          Next 0x82415A40; vtables 0x820785E0 and 0x820785F8 (the base
 *                                          class) with the destructors 0x82415D40 and 0x82415DA0,
 *                                          body 0x824156F8
 *   netConnectionManager::MessageHandler   vtables 0x820785C8 and 0x820785D4, destructors 0x82415C90 and
 *                                          0x82415CF0, body 0x82415450
 *   snConnectionManager::MessageHandler    vtables 0x82071F30 and 0x82071F3C, destructors 0x823DB978 and
 *                                          0x823DB9D8, body 0x823DB8A8
 *
 *   the notifier of rlGamer                vtables 0x820668EC and 0x820668F8, body of the destructors 0x82369D68
 *
 * The others of the notifiers are listed in rl_notifier.hpp.
 */
#pragma once

#include <cstdint>

#include "rage/intrusive_list.hpp"

namespace rage {

/** List of Handlers, which are linked through their member m_links. It does not own them. */
template <class Handler> class atSafeDLListSimple {
public:
    class Iterator {
    public:
        Iterator() = default;
        explicit Iterator(atSafeDLListSimple& list) { Start(&list, list.m_handlers.First()); }
        ~Iterator() { Stop(); }

        void Start(atSafeDLListSimple* list, Handler* first);   // @ 0x82415EA0
        void Next();                                  // @ 0x82415520
        void Stop() {                                 // @ 0x823735A8
            if (m_pList != nullptr) {
                m_pList->m_iterators.Remove(this);
            }
            m_pCurrent = nullptr;
            m_pList = nullptr;
            m_advances = true;
        }
        Handler* Get() const { return m_pCurrent; }

    private:
        friend class atSafeDLListSimple;

        Handler* m_pCurrent = nullptr;     // +0x00
        atSafeDLListSimple* m_pList = nullptr;       // +0x04
        ListLinks<Iterator> m_links;       // +0x08
        uint8_t m_advances : 1 = 1;        // +0x10  bit 7; 0 if the current handler was removed
                                           //        and Next() is therefore done
    };

    virtual ~atSafeDLListSimple() {   // of rlNotifier: @ 0x823E9140, body @ 0x823E8FB0
        while (m_iterators.First() != nullptr) {
            m_iterators.First()->Stop();
        }
    }

    void PushFront(Handler* handler) { m_handlers.PushFront(handler); }
    void PushBack(Handler* handler) { m_handlers.PushBack(handler); }
    void Remove(Handler* handler);         // @ 0x823B3D80
    void Clear() {                         // @ 0x82415898
        Iterator iterator(*this);
        while (iterator.Get() != nullptr) {
            Remove(iterator.Get());
        }
    }
    Handler* First() const { return m_handlers.First(); }
    int GetCount() const { return m_handlers.GetCount(); }

private:
    DLListSimple<Handler, &Handler::m_links> m_handlers;      // +0x04
    DLListSimple<Iterator, &Iterator::m_links> m_iterators;   // +0x10
};

template <class Handler> void atSafeDLListSimple<Handler>::Remove(Handler* handler) {
    for (Iterator* iterator = m_iterators.First(); iterator != nullptr; iterator = iterator->m_links.m_pNext) {
        if (iterator->m_pCurrent == handler) {
            if (handler != nullptr) {
                iterator->m_pCurrent = handler->m_links.m_pNext;
            }
            iterator->m_advances = 0;
        }
    }
    m_handlers.Remove(handler);
}

template <class Handler> void atSafeDLListSimple<Handler>::Iterator::Start(atSafeDLListSimple* list, Handler* first) {
    if (list == nullptr || first == nullptr) {
        Stop();
        return;
    }
    m_pCurrent = first;
    m_pList = list;
    m_advances = true;
    list->m_iterators.PushBack(this);
}

template <class Handler> void atSafeDLListSimple<Handler>::Iterator::Next() {
    if (!m_advances) {
        m_advances = true;
    } else if (m_pCurrent != nullptr) {
        m_pCurrent = m_pCurrent->m_links.m_pNext;
    }
    if (m_pCurrent == nullptr && m_pList != nullptr) {
        Stop();
    }
}

} // namespace rage
