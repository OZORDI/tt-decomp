/**
 * pong_net_events.cpp — posting of game events
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_events.hpp"

#include <cstdarg>
#include <cstddef>
#include <cstring>
#include <mutex>

#include "game/match/pong_context.hpp"
#include "platform/host_address.h"
#include "game/match/event_targets.hpp"
#include "rage/debug_log.h"

extern "C" {
extern uint32_t g_messageSinkCount;         // @ 0x825F3864  number of listeners
extern void*    g_messageSinks[256];        // @ 0x825F3868  the listeners
extern uint32_t g_messageSinkGroups[256];   // @ 0x825F3968  bit n: listens to event group n
extern uint8_t  g_messageSinkTargets[64];   // @ 0x825F3A68  same bits as pongMessage::m_targets
}

namespace {

constexpr int kPlayerBits = 0x1F;
constexpr int kGroupShift = 11;
constexpr int kQueueWords = 1024;

// Two buffers that are swapped after every frame. Events are packed: four bytes
// and the arguments. As in the original there is no check for a full buffer.
uint32_t s_queueLength;              // @ 0x825F3860  words used
uint8_t  s_queueIndex;               // @ 0x825EE297
uint32_t s_queue[2][kQueueWords];    // @ 0x825F3AA8

std::recursive_mutex s_queueMutex;   // @ 0x82619DA0  a critical section in the original

/** @ 0x8225E7F8 | size: 0xC4 */
void DispatchGameEvent(const pongMessage& event) {
    const uint32_t groupBit = 1u << (event.m_id >> kGroupShift);
    // The list may change while the listeners run.
    for (uint32_t i = 0; i < g_messageSinkCount; ++i) {
        if ((g_messageSinkGroups[i] & groupBit) == 0) {
            continue;
        }
        const uint8_t flags = g_messageSinkTargets[i];
        if ((event.m_targets & kEventToEveryone) != 0 || ((flags | event.m_targets) & kPlayerBits) != 0 ||
            (flags & kEventToEveryone) != 0) {
            static_cast<msgMsgSink*>(g_messageSinks[i])
                ->Process(reinterpret_cast<const pongMessage*>(&event));
        }
    }
}

/** Shared end of the two posting functions. `event` is complete. */
void SendOrQueue(const pongMessage& event) {
    if ((event.m_targets & kEventSendNow) != 0) {
        DispatchGameEvent(event);
        return;
    }
    const uint32_t words = event.m_argumentCount + 1u;
    std::memcpy(&s_queue[s_queueIndex][s_queueLength], &event, words * sizeof(uint32_t));
    s_queueLength += words;
}

void BeginEvent(pongMessage& event, int eventId, int targets) {
    event.m_id = static_cast<uint16_t>(eventId);
    event.m_targets = static_cast<uint8_t>(targets);
    event.m_argumentCount = 0;
}

} // namespace

/** pongMessage::GetPlayerID @ 0x8225E408 | size: 0x78 */
int pongMessage::GetPlayerID(bool reportsError) const {
    const int target = m_targets & 0x1F;
    if (target == 1) {
        return 0;
    }
    if (target == 2) {
        return 1;
    }
    if (reportsError) {
        rage_DebugLog("GetPlayerID - msg tgt not player 0 ^ 1!");
    }
    return -1;
}

/** PostGameMessage @ 0x8225E6E0 | size: 0x118 */
void PostGameMessage(int eventId, int targets, int argumentCount, void* arguments) {
    const std::lock_guard<std::recursive_mutex> lock(s_queueMutex);
    pongMessage event;
    BeginEvent(event, eventId, targets);
    event.m_argumentCount = static_cast<uint8_t>(argumentCount);
    const size_t byteCount = event.m_argumentCount * sizeof(uint32_t);
    if (arguments != nullptr) {
        std::memcpy(event.m_arguments, arguments, byteCount);
    } else {
        std::memset(event.m_arguments, 0, byteCount);   // not set in the original
    }
    SendOrQueue(event);
}

/** PostGameMessagef @ 0x8225E480 | size: 0x25C */
void PostGameMessagef(int eventId, int targets, const char* format, ...) {
    const std::lock_guard<std::recursive_mutex> lock(s_queueMutex);
    pongMessage event;
    BeginEvent(event, eventId, targets);

    uint32_t* word = event.m_arguments;
    va_list arguments;
    va_start(arguments, format);
    for (const char* letter = format; *letter != '\0'; ++letter) {
        switch (*letter) {
        case 'i':
            *word++ = va_arg(arguments, uint32_t);
            break;
        case 'f': {
            const auto value = static_cast<float>(va_arg(arguments, double));
            std::memcpy(word++, &value, sizeof(value));
            break;
        }
        case 's': {
            // The bytes after the end of the string, up to the next word, are not
            // cleared; the original copies what follows the string.
            const char* text = va_arg(arguments, const char*);
            const size_t length = std::strlen(text);
            std::memcpy(word, text, length + 1);
            word += (length + 4) / sizeof(uint32_t);
            break;
        }
        default:
            break;
        }
    }
    va_end(arguments);

    event.m_argumentCount = static_cast<uint8_t>(word - event.m_arguments);
    SendOrQueue(event);
}

void DispatchQueuedGameEvents() {
    const std::lock_guard<std::recursive_mutex> lock(s_queueMutex);
    // Events posted meanwhile are added to the same buffer and also sent.
    for (uint32_t position = 0; position < s_queueLength;) {
        const auto* event = reinterpret_cast<const pongMessage*>(&s_queue[s_queueIndex][position]);
        DispatchGameEvent(*event);
        position += event->m_argumentCount + 1u;
    }
    s_queueLength = 0;
    s_queueIndex ^= 1;
}

/** Name used by the screens for the same function. The last argument was a guest address. */
void SendContextMessage(int message, int targets, int argumentCount, int arguments) {
    PostGameMessage(message, targets, argumentCount,
                    HostPointer(static_cast<uint32_t>(arguments)));
}
