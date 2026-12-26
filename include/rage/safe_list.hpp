/**
 * safe_list.hpp — list of handlers that can be changed while it is walked through
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The iterators are those of the base class atSafeContainer. In the original the second argument is the offset
 * of the links.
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

#include "rage/intrusive_list.hpp"
#include "rage/safe_container.hpp"

namespace rage {

/** List of Handlers, which are linked through their member m_links. It does not own them. */
template <class Handler>
class atSafeDLListSimple : public atSafeContainer<Handler, DLListSimple<Handler, &Handler::m_links>> {
public:
    ~atSafeDLListSimple() override = default;   // of rlNotifier: @ 0x823E9140, body of the base class @ 0x823E8FB0

    void PushFront(Handler* handler) { this->m_elements.PushFront(handler); }
    void PushBack(Handler* handler) { this->m_elements.PushBack(handler); }
};

} // namespace rage
