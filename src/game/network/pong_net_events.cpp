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

extern "C" {
extern uint32_t g_messageSinkCount;         // @ 0x825F3864  number of listeners
extern void*    g_messageSinks[256];        // @ 0x825F3868  the listeners
extern uint32_t g_messageSinkGroups[256];   // @ 0x825F3968  bit n: listens to event group n
extern uint8_t  g_messageSinkTargets[64];   // @ 0x825F3A68  same bits as pongGameEvent::m_targets
}

namespace {

constexpr int kSendNow = 0x40;       // target bit: do not queue
constexpr int kEveryone = 0x80;      // target bit, also a listener flag: ignore the player bits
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
void DispatchGameEvent(const pongGameEvent& event) {
    const uint32_t groupBit = 1u << (event.m_id >> kGroupShift);
    // The list may change while the listeners run.
    for (uint32_t i = 0; i < g_messageSinkCount; ++i) {
        if ((g_messageSinkGroups[i] & groupBit) == 0) {
            continue;
        }
        const uint8_t flags = g_messageSinkTargets[i];
        if ((event.m_targets & kEveryone) != 0 || ((flags | event.m_targets) & kPlayerBits) != 0 ||
            (flags & kEveryone) != 0) {
            static_cast<pongMessageSink*>(g_messageSinks[i])
                ->OnMessage(reinterpret_cast<const pongMessage*>(&event));
        }
    }
}

/** Shared end of the two posting functions. `event` is complete. */
void SendOrQueue(const pongGameEvent& event) {
    if ((event.m_targets & kSendNow) != 0) {
        DispatchGameEvent(event);
        return;
    }
    const uint32_t words = event.m_argumentCount + 1u;
    std::memcpy(&s_queue[s_queueIndex][s_queueLength], &event, words * sizeof(uint32_t));
    s_queueLength += words;
}

void BeginEvent(pongGameEvent& event, int eventId, int targets) {
    event.m_id = static_cast<uint16_t>(eventId);
    event.m_targets = static_cast<uint8_t>(targets);
    event.m_argumentCount = 0;
}

} // namespace

/** PostGameMessage @ 0x8225E6E0 (was pg_E6E0_msg) | size: 0x118 */
void PostGameMessage(int eventId, int targets, int argumentCount, void* arguments) {
    const std::lock_guard<std::recursive_mutex> lock(s_queueMutex);
    pongGameEvent event;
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

/** PostGameMessagef @ 0x8225E480 (was pg_E480) | size: 0x25C */
void PostGameMessagef(int eventId, int targets, const char* format, ...) {
    const std::lock_guard<std::recursive_mutex> lock(s_queueMutex);
    pongGameEvent event;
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
        const auto* event = reinterpret_cast<const pongGameEvent*>(&s_queue[s_queueIndex][position]);
        DispatchGameEvent(*event);
        position += event->m_argumentCount + 1u;
    }
    s_queueLength = 0;
    s_queueIndex ^= 1;
}

/** Name used by the screens for the same function. The last argument was a guest address. */
void SendContextMessage(int message, int targets, int argumentCount, int arguments) {
    PostGameMessage(message, targets, argumentCount,
                    reinterpret_cast<void*>(static_cast<uintptr_t>(static_cast<uint32_t>(arguments))));
}
