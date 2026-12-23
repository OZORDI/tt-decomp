/**
 * rl_notifier.hpp — lists of functions to call when something happens
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original has one copy of this code per type of notifier; copies that only differ in types were
 * merged by its linker. The addresses below are those of the notifiers of rlSession and snSession.
 */
#pragma once

#include <cstdint>

#include "rage/safe_list.hpp"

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

template <class Source, class Code, class Argument> class rlNotifier;

/** A function that is called. NotifyHandler of the notifier in the original. */
template <class Source, class Code, class Argument>
class rlNotifyHandler : public NotifyFunctor<Source, Code, Argument> {
public:
    using Notifier = rlNotifier<Source, Code, Argument>;

    rlNotifyHandler() = default;
    rlNotifyHandler(const rlNotifyHandler&) = delete;
    rlNotifyHandler& operator=(const rlNotifyHandler&) = delete;
    ~rlNotifyHandler() override { Unregister(); }   // @ 0x823E9078 for rlSession, 0x822F9888, 0x82336F38

    /** The other handlers are called before this one. @ 0x823DD170 for rlSession */
    void Register(Notifier& notifier) { notifier.Add(this); }
    void Unregister() {
        if (m_pNotifier != nullptr) {
            m_pNotifier->Remove(this);
            m_pNotifier = nullptr;
        }
    }

    ListLinks<rlNotifyHandler> m_links;   // +0x0C
    Notifier* m_pNotifier = nullptr;      // +0x14
};

/** Handlers can be added and removed while they are being called. */
template <class Source, class Code, class Argument>
class rlNotifier : public SafeList<rlNotifyHandler<Source, Code, Argument>> {
public:
    using NotifyHandler = rlNotifyHandler<Source, Code, Argument>;

    /** The original also has copies that are not inlined. @ 0x822EDAD8, 0x82329DD0 */
    void Add(NotifyHandler* handler) {
        this->PushBack(handler);
        handler->m_pNotifier = this;
    }

    void Notify(Source* source, Code code, Argument* argument) {   // @ 0x82371BF8
        for (typename rlNotifier::Iterator iterator(*this); iterator.Get() != nullptr; iterator.Next()) {
            (*iterator.Get())(source, code, argument);
        }
    }
};

} // namespace rage
