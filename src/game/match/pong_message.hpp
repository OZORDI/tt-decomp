/**
 * pong_message.hpp — a game message as the listeners get it
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** The original hands one object to all receivers: 0x8239E288 passes its message on to OnEvent as it is. The name is ours. */
struct pongMessage {
    static constexpr int kMaxArguments = 255;

    /** The player that the message is about: 0, 1, or -1 when the targets name neither. @ 0x8225E408 */
    int GetPlayerID(bool reportsError = true) const;
    /**
     * Copies the arguments out, one pointer for each letter of the format: 'i' an int, 'f' a float, 's' a string, which
     * stays inside the message. @ 0x8225E998
     */
    void ReadArguments(const char* format, ...) const;
    /** The int argument of a message that has one. */
    int32_t GetArgument() const {
        int32_t value;
        ReadArguments("i", &value);
        return value;
    }

    uint16_t m_id;                       // +0x00  bits 11..15 are the group
    uint8_t  m_targets;                  // +0x02  see EventTarget
    uint8_t  m_argumentCount;            // +0x03  in words
    uint32_t m_arguments[kMaxArguments]; // +0x04  only m_argumentCount of them exist
};
