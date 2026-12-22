/**
 * pong_camera_helpers.cpp
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Event-timeline queries and small container helpers behind pongCameraMgr.
 *
 * The "game state" passed to these functions owns a ring buffer of timestamped
 * events. A query asks for the first event at or after a given time that has a
 * given mode and satisfies a list of property conditions.
 *
 * Guest-memory overlays below keep the PPC32 layout: pointers are 32-bit
 * guest addresses, following the convention used in pong_camera.cpp.
 */

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "pong_camera_conditions.hpp"

extern uint32_t g_cameraDataPtr;    // @ 0x8271A2EC — guest address of the game data block

extern void* rage_Alloc(uint32_t size);  // @ 0x820DEC88
extern void  rage_free(void* ptr);       // @ 0x820C00C0

namespace {

// One entry in the shared property ring. Query conditions use the same layout.
struct EventProperty {
    int32_t type;   // +0x00  1..5 = integer, 6 = float, anything else never matches
    int32_t value;  // +0x04  integer, or raw float bits
};
static_assert(sizeof(EventProperty) == sizeof(EventCondition), "conditions match properties");

struct TimelineEvent {
    float    time;           // +0x00
    uint32_t window;         // +0x04
    int32_t  mode;           // +0x08
    int32_t  firstProperty;  // +0x0C  index into the property ring, before wrapping
    int32_t  propertyCount;  // +0x10
};
static_assert(sizeof(TimelineEvent) == 20, "TimelineEvent stride");

// Position in a ring; persists between pg_6F68 calls.
struct RingCursor {
    int32_t index;     // +0x00
    int32_t capacity;  // +0x04
};

struct EventTimeline {
    uint8_t    _pad_0x00[8];
    int32_t    searchLimit;  // +0x08  most slots pg_6F68 examines to find the window
    uint32_t   events;       // +0x0C  guest TimelineEvent*
    int32_t    end;          // +0x10  one past the last event
    uint8_t    _pad_0x14[4];
    int32_t    begin;     // +0x18
    int32_t    capacity;  // +0x1C
    RingCursor cursor;    // +0x20
};
static_assert(offsetof(EventTimeline, events) == 0x0C, "EventTimeline::events");
static_assert(offsetof(EventTimeline, begin) == 0x18, "EventTimeline::begin");
static_assert(offsetof(EventTimeline, cursor) == 0x20, "EventTimeline::cursor");

struct PropertyRing {
    uint8_t  _pad_0x00[8];
    uint32_t properties;  // +0x08  guest EventProperty*
    uint8_t  _pad_0x0C[4];
    int32_t  capacity;  // +0x10
};
static_assert(offsetof(PropertyRing, capacity) == 0x10, "PropertyRing::capacity");

// Offset of the PropertyRing pointer inside the game data block.
constexpr uint32_t kPropertyRingOffset = 0x68D1C;

template <typename T>
T* GuestPtr(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

bool PropertyMatches(const EventProperty& property, const EventCondition& condition) {
    if (property.type != condition.property || property.type <= 0) return false;
    if (property.type <= 5) return property.value == condition.value;
    if (property.type == 6) {
        float actual, wanted;
        std::memcpy(&actual, &property.value, sizeof(actual));
        std::memcpy(&wanted, &condition.value, sizeof(wanted));
        return actual == wanted;
    }
    return false;
}

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_5CE8_2hr @ 0x82215CE8 | size: 0x120
//
// Returns true when every condition is met by some property of the event.
// A null or empty condition list always matches.
// ─────────────────────────────────────────────────────────────────────────────
bool EventMatchesConditions(const TimelineEvent& event, const EventCondition* conditions,
                            int conditionCount) {
    if (conditions == nullptr || conditionCount <= 0) return true;

    const uint32_t ringAddress = *GuestPtr<const uint32_t>(g_cameraDataPtr + kPropertyRingOffset);
    const PropertyRing* ring = GuestPtr<const PropertyRing>(ringAddress);

    for (int c = 0; c < conditionCount; ++c) {
        bool found = false;
        for (int p = 0; p < event.propertyCount && !found; ++p) {
            const int index = (event.firstProperty + p) % ring->capacity;
            found = PropertyMatches(GuestPtr<const EventProperty>(ring->properties)[index],
                                    conditions[c]);
        }
        if (!found) return false;
    }
    return true;
}

// pg_C4E8_g @ 0x820DC4E8 | size: 0x58 — wraps value into the inclusive range [low, high].
int WrapInclusive(int value, int low, int high) {
    if (high == low) return low;
    if (high < low) return value;
    const int base = (value < low) ? high + 1 : low;
    return (value - low) % (high - low + 1) + base;
}

// pg_5B10_fw @ 0x82215B10 | size: 0xB8
// Steps the cursor forward. The live range includes the `end` slot, and a cursor
// outside the live range of a wrapped ring does not move.
void AdvanceCursor(RingCursor& cursor, int begin, int end) {
    if (end > begin) {
        cursor.index = WrapInclusive(cursor.index + 1, begin, end);
    } else if (end < begin) {
        if (cursor.index >= begin) {
            if (++cursor.index >= cursor.capacity) cursor.index = 0;
        } else if (cursor.index <= end) {
            if (++cursor.index > end) cursor.index = begin;
        }
    }
}

// pg_5BC8_fw @ 0x82215BC8 | size: 0xB8 — steps the cursor back; mirror of AdvanceCursor.
void RetreatCursor(RingCursor& cursor, int begin, int end) {
    if (end > begin) {
        cursor.index = WrapInclusive(cursor.index - 1, begin, end);
    } else if (end < begin) {
        if (cursor.index >= begin) {
            if (--cursor.index < begin) cursor.index = end;
        } else if (cursor.index <= end) {
            if (--cursor.index < 0) cursor.index = cursor.capacity - 1;
        }
    }
}

// Mode 0 marks an empty slot. The window is half-open: [start, start + length).
bool IsInWindow(const TimelineEvent& event, float start, float length) {
    return event.mode != 0 && event.time >= start && event.time < length + start;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_6E08 @ 0x82216E08 | size: 0x15C
//
// Finds the first event at or after query->time whose mode matches and whose
// properties satisfy every condition. On success, writes the event's time to
// query->time and returns 1; otherwise leaves query unchanged and returns 0.
//
// `conditions` points to `conditionCount` EventCondition records, or is null
// to match on mode alone.
// ─────────────────────────────────────────────────────────────────────────────
uint8_t pongCameraMgr_6E08(void* gameState, EventQuery* query, int mode,
                           const EventCondition* conditions, int conditionCount) {
    const EventTimeline* timeline = static_cast<const EventTimeline*>(gameState);
    const TimelineEvent* events   = GuestPtr<const TimelineEvent>(timeline->events);

    // Skip everything earlier than the requested time.
    int index = timeline->begin;
    while (index != timeline->end && !(events[index].time >= query->time)) {
        index = (index + 1) % timeline->capacity;
    }

    for (; index != timeline->end; index = (index + 1) % timeline->capacity) {
        const TimelineEvent& event = events[index];
        if (event.mode == mode &&
            EventMatchesConditions(event, conditions, conditionCount)) {
            query->time = event.time;
            return 1;
        }
    }
    return 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// pg_6F68 @ 0x82216F68 | size: 0x310
//
// Like 6E08, but only considers events inside the time window given by the query
// (start time, length), and resumes from the timeline's saved cursor.
//
// It moves the cursor to any event in the window, rewinds to the window's first
// event, then walks forward until an event matches or the window ends. On
// success, writes the event's time to query->time and returns true.
// ─────────────────────────────────────────────────────────────────────────────
extern "C" bool pg_6F68(void* gameState, EventQuery* query, int mode,
                        const EventCondition* conditions, int conditionCount) {
    EventTimeline*       timeline = static_cast<EventTimeline*>(gameState);
    const TimelineEvent* events   = GuestPtr<const TimelineEvent>(timeline->events);
    RingCursor&          cursor   = timeline->cursor;
    const int            begin    = timeline->begin;
    const int            end      = timeline->end;

    const EventQuery window = *query;
    const auto inWindow = [&] { return IsInWindow(events[cursor.index], window.time, window.window); };

    // Find any event in the window.
    int examined = 0;
    while (examined < timeline->searchLimit && !inWindow()) {
        AdvanceCursor(cursor, begin, end);
        ++examined;
    }
    if (examined >= timeline->searchLimit) return false;

    // Rewind to just before the window, then step onto its first event.
    const int found = cursor.index;
    do {
        RetreatCursor(cursor, begin, end);
    } while (inWindow() && cursor.index != found);
    AdvanceCursor(cursor, begin, end);

    const auto matches = [&] {
        const TimelineEvent& event = events[cursor.index];
        return event.mode == mode &&
               EventMatchesConditions(event, conditions, conditionCount);
    };

    // The original tests the first event without rechecking the window.
    bool matched = matches();
    if (!matched) {
        AdvanceCursor(cursor, begin, end);
        const int first = cursor.index;
        while (inWindow()) {
            matched = matches();
            if (matched) break;
            AdvanceCursor(cursor, begin, end);
            if (cursor.index == first) break;
        }
    }
    if (!matched) return false;

    query->time = events[cursor.index].time;
    return true;
}

namespace {

struct ParameterSlot {
    uint32_t words[6];
};
static_assert(sizeof(ParameterSlot) == 24, "ParameterSlot stride");

// Growable array header; 8 bytes in the original (32-bit pointer).
struct ParameterArray {
    ParameterSlot* slots;     // +0x00
    uint16_t       count;     // +0x04
    uint16_t       capacity;  // +0x06
};

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// pongCameraMgr_B9B0_g @ 0x8220B9B0 | size: 0x170
//
// Appends one slot to a ParameterArray, growing it by 16 when full, and returns
// the new slot for the caller to fill. The caller passes 16 as the second
// argument, but the original ignores it.
// ─────────────────────────────────────────────────────────────────────────────
void* pongCameraMgr_B9B0_g(void* self, int /*growBy*/) {
    ParameterArray* array = static_cast<ParameterArray*>(self);

    if (array->count == array->capacity) {
        array->capacity = static_cast<uint16_t>(array->capacity + 16);

        ParameterSlot* grown =
            static_cast<ParameterSlot*>(rage_Alloc(array->capacity * sizeof(ParameterSlot)));
        if (grown != nullptr) {
            // The slot constructor leaves words 3 and 5 uninitialised.
            for (int i = 0; i < array->capacity; ++i) {
                grown[i].words[0] = 0;
                grown[i].words[1] = 0;
                grown[i].words[2] = 0;
                grown[i].words[4] = 0;
            }
        }
        if (array->count != 0) {
            std::memcpy(grown, array->slots, array->count * sizeof(ParameterSlot));
        }
        rage_free(array->slots);
        array->slots = grown;
    }

    return &array->slots[array->count++];
}
