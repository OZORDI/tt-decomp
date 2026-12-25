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

struct pongMessage;
void Message_ReadArguments(const pongMessage* message, const char* format, ...);   // @ 0x8225E998

/** Event as the listeners get it. */
struct pongGameEvent {
    static constexpr int kMaxArguments = 255;

    uint16_t m_id;                       // +0x00  bits 11..15 are the group
    uint8_t  m_targets;                  // +0x02  see EventTarget
    uint8_t  m_argumentCount;            // +0x03  in words
    uint32_t m_arguments[kMaxArguments]; // +0x04  only m_argumentCount of them exist

    /** The int argument of an event that has one. */
    int32_t GetArgument() const {
        int32_t value;
        Message_ReadArguments(reinterpret_cast<const pongMessage*>(this), "i", &value);
        return value;
    }
};

/** Posts an event with its arguments as an array of words. @ 0x8225E6E0 */
void PostGameMessage(int eventId, int targets, int argumentCount, void* arguments);

/**
 * Posts an event with a list of arguments: one letter each, 'i' for an int, 'f'
 * for a float and 's' for a string, which is copied. @ 0x8225E480
 */
void PostGameMessagef(int eventId, int targets, const char* format, ...);

/** Calls the listeners of the queued events. Inlined in the game update 0x822BCF08. */
void DispatchQueuedGameEvents();
