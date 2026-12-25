/**
 * gd_timeline.hpp — the events of a rally with their times, which the camera scripts look for
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

/** Named by the conditions of the camera scripts. */
enum gdEventType : int32_t {
    kEventNone           = 0,
    kEventService        = 1,       // together with kEventServeHit, but without attributes
    kEventServeHit       = 2,
    kEventScore          = 3,
    kEventLet            = 4,
    kEventPaddleHit      = 5,
    kEventNetCollide     = 6,
    kEventLunge          = 7,
    kEventJustInTime     = 8,
    kEventOverTheTable   = 9,
    kEventFocusShot      = 10,
    kEventTableEndHit    = 11,
    kEventTableSideHit   = 12,
    kEventPopFly         = 13,
    kEventSwingSpeed     = 14,
    kEventEndOfPoint     = 15,
    kEventMiss           = 16,
    kEventAlmostWayLow   = 17,
    kEventAlmostFarApart = 18,
    kEventReturnOut      = 19,
    kEventSlam           = 20,
    kEventPlayerCollide  = 21,
};

enum gdAttributeType : int32_t {
    kAttributeNone       = 0,
    kAttributeTableEnd   = 1,       // 1: negative z
    kAttributeTableSide  = 2,       // 1: negative x
    kAttributePlayer     = 3,
    kAttributeStroke     = 4,       // 1: backhand
    kAttributeNetOutcome = 5,       // 1: the ball goes over the net
    kAttributeSpeed      = 6,       // the only one with a float
};

struct gdAttribute {
    int32_t m_type;                 // +0x00
    union {
        int32_t m_value;            // +0x04
        float   m_speed;
    };
};
static_assert(sizeof(gdAttribute) == 8, "gdAttribute size");

/** gdAttributeBuffer — vtable @ 0x8204BB94, the ring with the attributes of all events. */
class gdAttributeBuffer {
public:
    explicit gdAttributeBuffer(int32_t size);   // expanded inline in the original
    gdAttributeBuffer(const gdAttributeBuffer&) = delete;
    gdAttributeBuffer& operator=(const gdAttributeBuffer&) = delete;
    virtual ~gdAttributeBuffer();               // [0] @ 0x82215C80

    gdAttribute& At(int32_t index) const { return m_pAttributes[index % m_size]; }

    int32_t      m_count;                       // +0x04  the same as m_size
    gdAttribute* m_pAttributes;                 // +0x08  owned
    int32_t      m_writeIndex = 0;              // +0x0C
    int32_t      m_size;                        // +0x10
};

/** The attributes of one event. */
struct gdAttributeRange {
    int32_t m_first = -1;           // +0x00  index into the buffer, before wrapping
    int32_t m_count = 0;            // +0x04
};

struct gdEventTime {
    float m_time = 0.0f;            // +0x00
    float m_reservedAfterTime = 0.0f;  // +0x04  always 0, purpose unknown
};

/** A time and a length in seconds. A search that finds an event usually moves the time to it. */
struct EventQuery {
    float time;                     // +0x00
    float window;                   // +0x04
};
static_assert(sizeof(EventQuery) == 8, "EventQuery size");

/** One event. The Set functions give it a type and take attributes from the replay manager's buffer. */
struct gdEvent {
    void SetPaddleHit(int32_t player, float unused = 1.0f, int32_t unused2 = 1);    // @ 0x82215F28
    void SetScore(int32_t player);                                  // @ 0x82215FD0
    void SetNetCollide(int32_t player, bool isOver);                // @ 0x82216078
    void SetLunge(int32_t player, int32_t stroke);                  // @ 0x822161A0
    void SetJustInTime(int32_t player, int32_t stroke);             // @ 0x822162C8
    void SetOverTheTable(int32_t player, int32_t stroke);           // @ 0x822163F0
    void SetTableEndHit(int32_t player, int32_t tableEnd);          // @ 0x82216518
    void SetTableSideHit(int32_t player, int32_t tableEnd, int32_t tableSide);      // @ 0x82216640
    void SetSlam(int32_t player, int32_t stroke);                   // @ 0x822167D8
    void SetSwingSpeed(int32_t player, float speed);                // @ 0x82216900
    void SetReturnOut(int32_t tableEnd, int32_t tableSide);         // @ 0x82216A30

    // Expanded inline in the original.
    void SetService() { m_type = kEventService; m_attributes = {0, 0}; }
    void SetServeHit(int32_t player) { SetForPlayer(kEventServeHit, player); }
    void SetLet(int32_t player) { SetForPlayer(kEventLet, player); }
    void SetFocusShot(int32_t player) { SetForPlayer(kEventFocusShot, player); }
    void SetPopFly(int32_t player) { SetForPlayer(kEventPopFly, player); }
    void SetEndOfPoint(int32_t player) { SetForPlayer(kEventEndOfPoint, player); }
    void SetMiss(int32_t player) { SetForPlayer(kEventMiss, player); }
    void SetAlmostWayLow(int32_t player) { SetForPlayer(kEventAlmostWayLow, player); }
    void SetAlmostFarApart(int32_t player) { SetForPlayer(kEventAlmostFarApart, player); }
    void SetPlayerCollide(int32_t player) { SetForPlayer(kEventPlayerCollide, player); }

    // These two are true without any attributes to look for.
    /** Whether the event has these attributes. @ 0x82215CE8 */
    bool HasAttributes(const gdAttribute* pWanted, int32_t wantedCount) const;
    /** Fills in the values of attributes of the given types; false if one is missing. @ 0x82215E08 */
    bool ReadAttributes(gdAttribute* pWanted, int32_t wantedCount) const;

    void Clear() {
        m_type = kEventNone;
        m_attributes = {};
    }

    gdEventTime      m_time;                    // +0x00
    int32_t          m_type = kEventNone;       // +0x08  gdEventType
    gdAttributeRange m_attributes;              // +0x0C

private:
    void SetForPlayer(gdEventType type, int32_t player);
};
static_assert(sizeof(gdEvent) == 0x14, "gdEvent size");

/** A place in the ring of events. */
struct gdTimelineCursor {
    /** One step inside the range, whose end counts as part of it. @ 0x82215B10, 0x82215BC8 */
    void Advance(const int32_t& begin, const int32_t& end);
    void Retreat(const int32_t& begin, const int32_t& end);

    int32_t m_index = 0;            // +0x00
    int32_t m_size;                 // +0x04
};

/** gdTimeline — vtable @ 0x8204BB88, a ring of events in the order of time. */
class gdTimeline {
public:
    gdTimeline(int32_t unused, gdAttributeBuffer* pAttributes);     // @ 0x82216B50
    gdTimeline(const gdTimeline&) = delete;
    gdTimeline& operator=(const gdTimeline&) = delete;
    virtual ~gdTimeline();                                          // [0] @ 0x82216C28

    /** A new event without a type. The oldest one is lost if there is no room. @ 0x82216C90 */
    gdEvent* Add(const gdEventTime& time);

    // Searches for an event of a type that has all given attributes; none are given for any event.
    /** The first one at or after a time. @ 0x82216E08 */
    bool FindNextEvent(EventQuery* pQuery, int32_t type, const gdAttribute* pAttributes, int32_t attributeCount) const;
    /** The first one in the window. Begins at m_cursor and moves it. @ 0x82216F68 */
    bool FindEventInWindow(EventQuery* pQuery, int32_t type, const gdAttribute* pAttributes, int32_t attributeCount);
    /** The same for an event that has attributes of the given types. Fills in their values. @ 0x82217278 */
    bool ReadEventInWindow(EventQuery* pQuery, int32_t type, gdAttribute* pAttributes, int32_t attributeCount);

    static constexpr int32_t kEventCount = 100;

    gdAttributeBuffer* m_pAttributes;                       // +0x04  not owned
    int32_t            m_eventCount = kEventCount;          // +0x08
    gdEvent*           m_pEvents;                           // +0x0C  owned
    gdTimelineCursor   m_end = {0, kEventCount};            // +0x10  the next event goes here
    gdTimelineCursor   m_begin = {0, kEventCount};          // +0x18
    gdTimelineCursor   m_cursor = {0, kEventCount};         // +0x20  where the last search in a window ended

private:
    void ClearAttributes(gdAttributeRange* pRange);
    template <typename Matcher>
    bool FindInWindow(EventQuery* pQuery, int32_t type, Matcher hasAttributes);
};

/** Wraps a value into a range that includes both ends. @ 0x820DC4E8 */
int WrapInclusive(int value, int low, int high);
