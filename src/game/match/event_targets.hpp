/**
 * event_targets.hpp — who gets an event, and when
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

/**
 * Bits of the `targets` argument of PostGameMessage, kept in pongGameEvent::m_targets. Named by their use:
 *
 *   0x40  PostGameMessage (0x8225E71C) calls the dispatcher at once. Without it the event waits in the queue.
 *   0x80  The dispatcher (0x8225E85C) passes the event to a listener without a look at the bits of the players.
 *
 * All listeners of the game register with 0x80 as well, so that each of them gets every event of its groups.
 */
enum EventTarget : int {
    kEventPlayer0 = 0x01,
    kEventPlayer1 = 0x02,
    kEventSendNow = 0x40,
    kEventToEveryone = 0x80,
    kEventSendNowToEveryone = kEventSendNow | kEventToEveryone,
};
