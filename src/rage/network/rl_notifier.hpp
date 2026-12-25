/**
 * rl_notifier.hpp — lists of functions to call when something happens
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original has one copy of this code per type of notifier; copies that only differ in types were
 * merged by its linker. The addresses below are those of the notifiers of rlSession and snSession.
 *
 * Other copies: constructors of a handler 0x82371BA0 (rlGamer), 0x822F9760 (snSession) and 0x823E8D00
 * (rlSession); destructors of a handler 0x82371D90 (rlGamer), 0x823B3938 (rlFriendsReader),
 * 0x823B39B0 (rlAchievementWriter), 0x823B3A28 (rlAchievementReader), 0x823B3AA0 (rlGamerProfileReader),
 * 0x823B3B18 (rlQos), 0x823B3B90 (rlSessionFinder) and 0x823B3C08 (snSessionFinder); destructors of the
 * list 0x82369DC8 and 0x82369E28 (rlGamer), 0x8236BE78, 0x8236BF48 and 0x8236BFA8 (rlVoice), 0x823E91A0,
 * 0x82371E08 and 0x82371E68 (rlSession), 0x82373498, 0x823734F8 and 0x82373558 (rlStatsReader),
 * 0x823B3478, 0x823B3C80 and 0x823B3CE0 (snSessionFinder).
 */
#pragma once

#include <cstdint>

#include "rage/safe_list.hpp"

namespace rage {

/** A member function with three arguments, together with its object. */
template <class Result, class First, class Second, class Third> class atFunctor3 {
public:
    virtual ~atFunctor3() = default;

    Result operator()(First first, Second second, Third third) const {
        return m_function(m_object, first, second, third);
    }

    /** Sets a member function: Bind<T, &T::Method>(object). */
    template <class T, Result (T::*Method)(First, Second, Third)> void Bind(T* object) {
        m_object = object;
        m_function = [](void* self, First first, Second second, Third third) {
            return (static_cast<T*>(self)->*Method)(first, second, third);
        };
    }
    void Unbind() {
        m_object = nullptr;
        m_function = nullptr;
    }

private:
    void* m_object = nullptr;                                          // +0x04
    Result (*m_function)(void*, First, Second, Third) = nullptr;   // +0x08
};

/** Calls handlers when something happens to a Source. They can be added and removed while they are being called. */
template <class Source, class Argument> class rlNotifier {
public:
    using Code = typename Source::NotifyCode;

    /** A function that is called. */
    class NotifyHandler : public atFunctor3<void, Source*, const Code, Argument*> {
    public:
        NotifyHandler() = default;
        NotifyHandler(const NotifyHandler&) = delete;
        NotifyHandler& operator=(const NotifyHandler&) = delete;
        ~NotifyHandler() override { Unregister(); }   // @ 0x823E9078 for rlSession, 0x822F9888, 0x82336F38

        /** The other handlers are called before this one. Inlined in the original. */
        void Register(rlNotifier& notifier) { notifier.Add(this); }
        void Unregister() {
            if (m_pNotifier != nullptr) {
                m_pNotifier->Remove(this);
            }
        }

        ListLinks<NotifyHandler> m_links;    // +0x0C
        rlNotifier* m_pNotifier = nullptr;   // +0x14
    };

    /** The original also has a copy that is not inlined. @ 0x82329DD0 */
    void Add(NotifyHandler* handler) {
        m_handlers.PushBack(handler);
        handler->m_pNotifier = this;
    }
    /** Inlined everywhere. The handler does not have to be in the list. */
    void Remove(NotifyHandler* handler) {
        m_handlers.Remove(handler);
        handler->m_pNotifier = nullptr;
    }

    void Notify(Source* source, Code code, Argument* argument) {   // @ 0x82371BF8
        for (typename atSafeDLListSimple<NotifyHandler>::Iterator iterator(m_handlers); iterator.Get() != nullptr;
             iterator.Next()) {
            (*iterator.Get())(source, code, argument);
        }
    }

private:
    atSafeDLListSimple<NotifyHandler> m_handlers;   // +0x00
};

} // namespace rage
