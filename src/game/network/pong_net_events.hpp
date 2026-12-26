/**
 * pong_net_events.hpp — posting of game events
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * An event is a number with a few arguments. Every object of the broadcast list
 * (g_messageSinks, filled by RegisterMessageSink) that listens to it is
 * called. Events are queued until the next frame unless the target bit 0x40 is
 * set. LogicNetworkClient listens too and sends some of them to the other machine.
 */
#pragma once

#include <cstdint>

#include "game/match/pong_message.hpp"

/** Posts an event with its arguments as an array of words. @ 0x8225E6E0 */
void PostGameMessage(int eventId, int targets, int argumentCount, void* arguments);

/**
 * Posts an event with a list of arguments: one letter each, 'i' for an int, 'f'
 * for a float and 's' for a string, which is copied. @ 0x8225E480
 */
void PostGameMessagef(int eventId, int targets, const char* format, ...);

/** Calls the listeners of the queued events. Inlined in the game update 0x822BCF08. */
void DispatchQueuedGameEvents();
