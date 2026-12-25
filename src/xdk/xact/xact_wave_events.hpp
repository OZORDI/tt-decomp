/**
 * xact_wave_events.hpp — XACT: two small events of a wave
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Part of Microsoft's library; see msg_xact.hpp for where the names come from.
 */
#pragma once

#include "game/network/msg_xact_bank.hpp"

namespace xact {

// Has no effect and is over at once.
struct InstantEvent : ScheduledEvent {
    uint32_t m_reserved;  // +0x30  always 0

    InstantEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference);
    // Table at 0x82005678.
    InstantEvent* Delete(uint32_t flags);  // [0] @ 0x8245EC68
    void Fire();                           // [1] @ 0x8245EC30
};
static_assert(sizeof(InstantEvent) == 0x34, "InstantEvent is overlaid on guest memory");

// Plays another sound of the bank as a cue of its own.
struct CueEvent : ScheduledEvent {
    int32_t       m_notifyOnLoop;  // +0x30
    GuestPtr<Cue> m_pCue;          // +0x34

    CueEvent* Construct(Engine* engine, Wave* wave, EventData* data, ScheduledEvent* reference);
    // Table at 0x82005690. The others are those of every event, or of PlayEvent.
    CueEvent* Delete(uint32_t flags);  // [0] @ 0x8245EDE0
    void Fire();                       // [1] @ 0x8245ED20
    Result Prepare(int32_t time);      // [2] @ 0x8245EE70
    int32_t IsPrepared();              // [5] @ 0x8245ED80
};
static_assert(sizeof(CueEvent) == 0x38, "CueEvent is overlaid on guest memory");

}  // namespace xact
