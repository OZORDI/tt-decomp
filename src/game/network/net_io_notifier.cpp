/**
 * net_io_notifier.cpp — event callbacks of the online services code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/net_io_notifier.hpp"

namespace rage {

/**
 * rlNotifierIterator::Detach @ 0x823735A8 | size: 0xA4
 *
 * Takes the iterator off its notifier. The original receives the notifier in
 * r3 as well, but does not read it.
 */
void rlNotifierIterator::Detach() {
    if (m_pNotifier == nullptr) {
        return;
    }
    if (m_pPrev == nullptr) {
        m_pNotifier->m_pFirstIterator = m_pNext;
        if (m_pNext != nullptr) {
            m_pNext->m_pPrev = nullptr;
        } else {
            m_pNotifier->m_pLastIterator = nullptr;
        }
    } else {
        m_pPrev->m_pNext = m_pNext;
        if (m_pNext != nullptr) {
            m_pNext->m_pPrev = m_pPrev;
        } else {
            m_pNotifier->m_pLastIterator = m_pPrev;
        }
    }
    m_pNext = nullptr;
    m_pPrev = nullptr;
    --m_pNotifier->m_iteratorCount;

    m_pCurrent = nullptr;
    m_pNotifier = nullptr;
    m_flags |= kMustAdvance;
}

/**
 * rlNotifierIterator::Begin @ 0x82415EA0 | size: 0x13C
 *
 * Starts at `first` and registers with the notifier. With nothing to iterate
 * the iterator is detached and reset instead.
 */
void rlNotifierIterator::Begin(rlNotifier* notifier, rlNotifyHandler* first) {
    if (notifier == nullptr || first == nullptr) {
        Detach();
        m_pCurrent = nullptr;
        m_pNotifier = nullptr;
        m_flags |= kMustAdvance;
        return;
    }

    m_pCurrent = first;
    m_pNotifier = notifier;
    m_flags |= kMustAdvance;
    if (notifier->m_pFirstIterator != nullptr) {
        rlNotifierIterator* last = notifier->m_pLastIterator;
        m_pNext = last->m_pNext;
        if (last->m_pNext != nullptr) {
            last->m_pNext->m_pPrev = this;
        } else {
            notifier->m_pLastIterator = this;
        }
        last->m_pNext = this;
        m_pPrev = last;
    } else {
        notifier->m_pFirstIterator = this;
        notifier->m_pLastIterator = this;
        m_pPrev = nullptr;
        m_pNext = nullptr;
    }
    ++notifier->m_iteratorCount;
}

/**
 * rlNotifierIterator::Advance @ 0x82415520 | size: 0xF8
 */
void rlNotifierIterator::Advance() {
    if ((m_flags & kMustAdvance) == 0) {
        m_flags |= kMustAdvance;
    } else if (m_pCurrent != nullptr) {
        m_pCurrent = m_pCurrent->m_pNext;
    }
    if (m_pCurrent == nullptr) {
        Detach();
    }
}

/**
 * rlNotifier_Notify @ 0x82371BF8 | size: 0x134
 *
 * Calls every handler. Handlers may be removed from within a callback.
 */
void rlNotifier_Notify(rlNotifier* notifier, void* sender, int32_t eventType,
                       const void* eventData) {
    rlNotifierIterator iterator = {};
    iterator.Begin(notifier, notifier->m_pFirstHandler);
    while (iterator.m_pCurrent != nullptr) {
        const rlNotifyHandler* handler = iterator.m_pCurrent;
        handler->m_pCallback(handler->m_pTarget, sender, eventType, eventData);
        iterator.Advance();
    }
    iterator.Detach();
}

} // namespace rage
