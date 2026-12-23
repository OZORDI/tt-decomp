/**
 * rl_notifier.hpp — lists of functions to call when something happens
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original has one copy of this code per type of notifier; copies that only differ in types were
 * merged by its linker. The addresses below are those of the notifiers of rlSession and snSession.
 */
#pragma once

#include <cstdint>

#include "rage/intrusive_list.hpp"

namespace rage {

/** A function with the object that it belongs to. rage::atFunctor3 in the original. */
template <class Source, class Code, class Argument> class NotifyFunctor {
public:
    virtual ~NotifyFunctor() = default;

    void operator()(Source* source, Code code, Argument* argument) const {
        m_function(m_object, source, code, argument);
    }

    /** Sets a member function: Bind<T, &T::Method>(object). */
    template <class T, void (T::*Method)(Source*, Code, Argument*)> void Bind(T* object) {
        m_object = object;
        m_function = [](void* self, Source* source, Code code, Argument* argument) {
            (static_cast<T*>(self)->*Method)(source, code, argument);
        };
    }
    void Unbind() {
        m_object = nullptr;
        m_function = nullptr;
    }

private:
    void* m_object = nullptr;                                     // +0x04
    void (*m_function)(void*, Source*, Code, Argument*) = nullptr;   // +0x08
};

/**
 * Handlers can be added and removed while they are being called: an iterator is linked into
 * the list that it walks, and moves on when its current handler is removed.
 */
template <class Source, class Code, class Argument> class rlNotifier {
public:
    class NotifyHandler : public NotifyFunctor<Source, Code, Argument> {
    public:
        NotifyHandler() = default;
        NotifyHandler(const NotifyHandler&) = delete;
        NotifyHandler& operator=(const NotifyHandler&) = delete;
        ~NotifyHandler() override { Unregister(); }   // @ 0x823E9078 for rlSession

        void Register(rlNotifier& notifier) { notifier.Add(this); }
        void Unregister() {
            if (m_pNotifier != nullptr) {
                m_pNotifier->Remove(this);
                m_pNotifier = nullptr;
            }
        }

        ListLinks<NotifyHandler> m_links;    // +0x0C
        rlNotifier* m_pNotifier = nullptr;   // +0x14
    };

    virtual ~rlNotifier() {                      // @ 0x823E9140, body @ 0x823E8FB0
        while (m_iterators.First() != nullptr) {
            Release(m_iterators.First());
        }
    }

    void Add(NotifyHandler* handler) {
        m_handlers.PushBack(handler);
        handler->m_pNotifier = this;
    }
    void Remove(NotifyHandler* handler);         // @ 0x823B3D80
    void Notify(Source* source, Code code, Argument* argument);   // @ 0x82371BF8

private:
    struct Iterator {
        void Start(rlNotifier* notifier, NotifyHandler* first);   // @ 0x82415EA0
        void Next();                                              // @ 0x82415520
        void Stop() {
            if (m_pNotifier != nullptr) {
                m_pNotifier->m_iterators.Remove(this);
            }
            m_pCurrent = nullptr;
            m_pNotifier = nullptr;
            m_advances = true;
        }

        NotifyHandler* m_pCurrent = nullptr;   // +0x00
        rlNotifier* m_pNotifier = nullptr;     // +0x04
        ListLinks<Iterator> m_links;           // +0x08
        uint8_t m_advances : 1 = 1;            // +0x10  bit 7; 0 if the current handler was
                                               //        removed and Next() is therefore done
    };

    void Release(Iterator* iterator) { iterator->Stop(); }   // @ 0x823735A8

    IntrusiveList<NotifyHandler, &NotifyHandler::m_links> m_handlers;   // +0x04
    IntrusiveList<Iterator, &Iterator::m_links> m_iterators;            // +0x10
};

template <class Source, class Code, class Argument>
void rlNotifier<Source, Code, Argument>::Remove(NotifyHandler* handler) {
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

template <class Source, class Code, class Argument>
void rlNotifier<Source, Code, Argument>::Notify(Source* source, Code code, Argument* argument) {
    Iterator iterator;
    for (iterator.Start(this, m_handlers.First()); iterator.m_pCurrent != nullptr; iterator.Next()) {
        (*iterator.m_pCurrent)(source, code, argument);
    }
    Release(&iterator);
}

template <class Source, class Code, class Argument>
void rlNotifier<Source, Code, Argument>::Iterator::Start(rlNotifier* notifier, NotifyHandler* first) {
    if (notifier == nullptr || first == nullptr) {
        Stop();
        return;
    }
    m_pCurrent = first;
    m_pNotifier = notifier;
    m_advances = true;
    notifier->m_iterators.PushBack(this);
}

template <class Source, class Code, class Argument>
void rlNotifier<Source, Code, Argument>::Iterator::Next() {
    if (!m_advances) {
        m_advances = true;
    } else if (m_pCurrent != nullptr) {
        m_pCurrent = m_pCurrent->m_links.m_pNext;
    }
    if (m_pCurrent == nullptr && m_pNotifier != nullptr) {
        Stop();
    }
}

} // namespace rage
