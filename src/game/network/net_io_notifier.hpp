/**
 * net_io_notifier.hpp — event callbacks of the online services code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * RTTI names several rage::rlNotifier instantiations; this is the layout they
 * share.
 */
#pragma once

#include <cstdint>

namespace rage {

struct rlNotifierIterator;

struct rlNotifyHandler {
    using Callback = void (*)(void* target, void* sender, int32_t eventType, const void* eventData);

    void*            m_unk00;      // +0x00
    void*            m_pTarget;    // +0x04
    Callback         m_pCallback;  // +0x08
    void*            m_unk0C;      // +0x0C
    rlNotifyHandler* m_pNext;      // +0x10
};

struct rlNotifier {
    void*               m_unk00;            // +0x00
    rlNotifyHandler*    m_pFirstHandler;    // +0x04
    void*               m_unk08;            // +0x08
    void*               m_unk0C;            // +0x0C
    rlNotifierIterator* m_pFirstIterator;   // +0x10
    rlNotifierIterator* m_pLastIterator;    // +0x14
    int32_t             m_iteratorCount;    // +0x18
};

// Position in a handler list. Iterators are registered with the notifier while
// in use, so that removing a handler can move them along.
struct rlNotifierIterator {
    rlNotifyHandler*    m_pCurrent;   // +0x00
    rlNotifier*         m_pNotifier;  // +0x04
    rlNotifierIterator* m_pPrev;      // +0x08
    rlNotifierIterator* m_pNext;      // +0x0C
    uint8_t             m_flags;      // +0x10

    // Clear when m_pCurrent has already been moved to the next handler.
    static constexpr uint8_t kMustAdvance = 0x80;

    void Begin(rlNotifier* notifier, rlNotifyHandler* first);  // @ 0x82415EA0
    void Advance();                                            // @ 0x82415520
    void Detach();                                             // @ 0x823735A8
};

// @ 0x82371BF8
void rlNotifier_Notify(rlNotifier* notifier, void* sender, int32_t eventType,
                       const void* eventData);

} // namespace rage
