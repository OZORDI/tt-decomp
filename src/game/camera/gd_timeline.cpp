/**
 * gd_timeline.cpp — the events of a rally with their times
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "gd_timeline.hpp"

#include <initializer_list>

#include "replay_data.hpp"

extern gdReplayMgr* g_pReplayMgr;            // @ 0x8271A2EC  gdReplayMgr

/** WrapInclusive @ 0x820DC4E8 | size: 0x58 (was pg_C4E8_g) */
int WrapInclusive(int value, int low, int high) {
    if (high == low) return low;
    if (high < low) return value;
    const int base = (value < low) ? high + 1 : low;
    return (value - low) % (high - low + 1) + base;
}

namespace {

gdAttributeBuffer* GetAttributeBuffer() {
    return g_pReplayMgr->m_pAttributes;
}

/** Takes places in the buffer of the replay manager. Their old contents get lost. */
void SetAttributes(gdAttributeRange* pRange, std::initializer_list<gdAttribute> attributes) {
    gdAttributeBuffer* const pBuffer = GetAttributeBuffer();
    pRange->m_count = static_cast<int32_t>(attributes.size());
    pRange->m_first = pBuffer->m_writeIndex;
    for (int32_t i = 0; i < pRange->m_count; i++) {
        pBuffer->m_writeIndex = (pBuffer->m_writeIndex + 1) % pBuffer->m_size;
    }
    int32_t index = pRange->m_first;
    for (const gdAttribute& attribute : attributes) {
        pBuffer->At(index++) = attribute;
    }
}

void SetStroke(gdEvent* pEvent, gdEventType type, int32_t player, int32_t stroke) {
    pEvent->m_type = type;
    SetAttributes(&pEvent->m_attributes, {{kAttributePlayer, {player}}, {kAttributeStroke, {stroke}}});
}

bool IsSameAttribute(const gdAttribute& attribute, const gdAttribute& wanted) {
    if (attribute.m_type != wanted.m_type || attribute.m_type <= kAttributeNone) return false;
    if (attribute.m_type < kAttributeSpeed) return attribute.m_value == wanted.m_value;
    return attribute.m_type == kAttributeSpeed && attribute.m_speed == wanted.m_speed;
}

/** The window does not include its end. */
bool IsInWindow(const gdEvent& event, const EventQuery& window) {
    return event.m_type != kEventNone && event.m_time.m_time >= window.time &&
           event.m_time.m_time < window.window + window.time;
}

}  // namespace

// ── gdAttributeBuffer ───────────────────────────────────────────────────────

gdAttributeBuffer::gdAttributeBuffer(int32_t size)
    : m_count(size), m_pAttributes(new gdAttribute[size]), m_size(size) {
    for (int32_t i = 0; i < size; i++) {
        m_pAttributes[i] = {kAttributeNone, {-1}};
    }
}

/** gdAttributeBuffer::~gdAttributeBuffer @ 0x82215C80 | size: 0x68 */
gdAttributeBuffer::~gdAttributeBuffer() {
    delete[] m_pAttributes;
    m_pAttributes = nullptr;
}

// ── gdEvent ─────────────────────────────────────────────────────────────────

/** Expanded inline in the original. */
void gdEvent::SetForPlayer(gdEventType type, int32_t player) {
    m_type = type;
    SetAttributes(&m_attributes, {{kAttributePlayer, {player}}});
}

/** gdEvent::SetPaddleHit @ 0x82215F28 | size: 0xA8 (was pongCSReplayDirector_5F28_wrh) */
void gdEvent::SetPaddleHit(int32_t player, float, int32_t) {
    SetForPlayer(kEventPaddleHit, player);
}

/** gdEvent::SetScore @ 0x82215FD0 | size: 0xA8 (was pongCSReplayDirector_5FD0_wrh) */
void gdEvent::SetScore(int32_t player) {
    SetForPlayer(kEventScore, player);
}

/** gdEvent::SetNetCollide @ 0x82216078 | size: 0x128 (was pongCSReplayDirector_6078_wrh) */
void gdEvent::SetNetCollide(int32_t player, bool isOver) {
    m_type = kEventNetCollide;
    SetAttributes(&m_attributes, {{kAttributePlayer, {player}}, {kAttributeNetOutcome, {isOver}}});
}

/** gdEvent::SetLunge @ 0x822161A0 | size: 0x128 (was pongCSReplayDirector_61A0_wrh) */
void gdEvent::SetLunge(int32_t player, int32_t stroke) {
    SetStroke(this, kEventLunge, player, stroke);
}

/** gdEvent::SetJustInTime @ 0x822162C8 | size: 0x128 (was pongCSReplayDirector_62C8_wrh) */
void gdEvent::SetJustInTime(int32_t player, int32_t stroke) {
    SetStroke(this, kEventJustInTime, player, stroke);
}

/** gdEvent::SetOverTheTable @ 0x822163F0 | size: 0x128 (was pongCSReplayDirector_63F0_wrh) */
void gdEvent::SetOverTheTable(int32_t player, int32_t stroke) {
    SetStroke(this, kEventOverTheTable, player, stroke);
}

/** gdEvent::SetTableEndHit @ 0x82216518 | size: 0x128 (was pongCSReplayDirector_6518_wrh) */
void gdEvent::SetTableEndHit(int32_t player, int32_t tableEnd) {
    m_type = kEventTableEndHit;
    SetAttributes(&m_attributes, {{kAttributePlayer, {player}}, {kAttributeTableEnd, {tableEnd}}});
}

/** gdEvent::SetTableSideHit @ 0x82216640 | size: 0x198 (was pongCSReplayDirector_6640_wrh) */
void gdEvent::SetTableSideHit(int32_t player, int32_t tableEnd, int32_t tableSide) {
    m_type = kEventTableSideHit;
    SetAttributes(&m_attributes, {{kAttributePlayer, {player}},
                                  {kAttributeTableEnd, {tableEnd}},
                                  {kAttributeTableSide, {tableSide}}});
}

/** gdEvent::SetSlam @ 0x822167D8 | size: 0x128 (was pongCSReplayDirector_67D8_wrh) */
void gdEvent::SetSlam(int32_t player, int32_t stroke) {
    SetStroke(this, kEventSlam, player, stroke);
}

/** gdEvent::SetSwingSpeed @ 0x82216900 | size: 0x130 (was pongCSReplayDirector_6900_wrh) */
void gdEvent::SetSwingSpeed(int32_t player, float speed) {
    m_type = kEventSwingSpeed;
    gdAttribute speedAttribute = {kAttributeSpeed, {}};
    speedAttribute.m_speed = speed;
    SetAttributes(&m_attributes, {{kAttributePlayer, {player}}, speedAttribute});
}

/** gdEvent::SetReturnOut @ 0x82216A30 | size: 0x120 (was pongCSReplayDirector_6A30_wrh) */
void gdEvent::SetReturnOut(int32_t tableEnd, int32_t tableSide) {
    m_type = kEventReturnOut;
    SetAttributes(&m_attributes, {{kAttributeTableEnd, {tableEnd}}, {kAttributeTableSide, {tableSide}}});
}

/** gdEvent::HasAttributes @ 0x82215CE8 | size: 0x120 (was pongCameraMgr_5CE8_2hr) */
bool gdEvent::HasAttributes(const gdAttribute* pWanted, int32_t wantedCount) const {
    if (pWanted == nullptr) return true;

    const gdAttributeBuffer* const pBuffer = GetAttributeBuffer();
    for (int32_t w = 0; w < wantedCount; ++w) {
        bool isFound = false;
        for (int32_t i = 0; i < m_attributes.m_count && !isFound; ++i) {
            isFound = IsSameAttribute(pBuffer->At(m_attributes.m_first + i), pWanted[w]);
        }
        if (!isFound) return false;
    }
    return true;
}

/** gdEvent::ReadAttributes @ 0x82215E08 | size: 0x120 (was pongCameraMgr_5E08_wrh) */
bool gdEvent::ReadAttributes(gdAttribute* pWanted, int32_t wantedCount) const {
    if (pWanted == nullptr) return true;

    const gdAttributeBuffer* const pBuffer = GetAttributeBuffer();
    for (int32_t w = 0; w < wantedCount; ++w) {
        bool isFound = false;
        for (int32_t i = 0; i < m_attributes.m_count && !isFound; ++i) {
            const gdAttribute& attribute = pBuffer->At(m_attributes.m_first + i);
            if (attribute.m_type == pWanted[w].m_type && attribute.m_type > kAttributeNone &&
                attribute.m_type <= kAttributeSpeed) {
                pWanted[w].m_value = attribute.m_value;
                isFound = true;
            }
        }
        if (!isFound) return false;
    }
    return true;
}

// ── gdTimeline ──────────────────────────────────────────────────────────────

/** gdTimeline::gdTimeline @ 0x82216B50 | size: 0xD8 (was xe_6B50) */
gdTimeline::gdTimeline(int32_t, gdAttributeBuffer* pAttributes)
    : m_pAttributes(pAttributes), m_pEvents(new gdEvent[kEventCount]) {}

/** gdTimeline::~gdTimeline @ 0x82216C28 | size: 0x68 */
gdTimeline::~gdTimeline() {
    delete[] m_pEvents;
    m_pEvents = nullptr;
}

/** Expanded inline in the original. */
void gdTimeline::ClearAttributes(gdAttributeRange* pRange) {
    for (int32_t i = 0; i < pRange->m_count; i++) {
        m_pAttributes->At(pRange->m_first + i).m_type = kAttributeNone;
    }
    *pRange = {};
}

/** gdTimeline::Add @ 0x82216C90 | size: 0x178 (was pongCSReplayDirector_6C90_wrh) */
gdEvent* gdTimeline::Add(const gdEventTime& time) {
    gdEvent* const pEvent = &m_pEvents[m_end.m_index];
    m_end.m_index = (m_end.m_index + 1) % m_end.m_size;
    if (m_begin.m_index == m_end.m_index) {
        if (pEvent->m_type != kEventNone) {
            ClearAttributes(&pEvent->m_attributes);
        }
        m_begin.m_index = (m_begin.m_index + 1) % m_begin.m_size;
    }
    pEvent->Clear();
    pEvent->m_time = time;
    return pEvent;
}

/**
 * gdTimelineCursor::Advance @ 0x82215B10 | size: 0xB8 (was pg_5B10_fw)
 *
 * In a range that wraps, a cursor outside of it does not move. The ends are compared without sign.
 */
void gdTimelineCursor::Advance(const int32_t& begin, const int32_t& end) {
    if (static_cast<uint32_t>(end) > static_cast<uint32_t>(begin)) {
        m_index = WrapInclusive(m_index + 1, begin, end);
    } else if (static_cast<uint32_t>(end) < static_cast<uint32_t>(begin)) {
        if (m_index >= begin) {
            if (++m_index >= m_size) m_index = 0;
        } else if (m_index <= end) {
            if (++m_index > end) m_index = begin;
        }
    }
}

/** gdTimelineCursor::Retreat @ 0x82215BC8 | size: 0xB8 (was pg_5BC8_fw) */
void gdTimelineCursor::Retreat(const int32_t& begin, const int32_t& end) {
    if (static_cast<uint32_t>(end) > static_cast<uint32_t>(begin)) {
        m_index = WrapInclusive(m_index - 1, begin, end);
    } else if (end < begin) {
        if (m_index >= begin) {
            if (--m_index < begin) m_index = end;
        } else if (m_index <= end) {
            if (--m_index < 0) m_index = m_size - 1;
        }
    }
}

/** gdTimeline::FindNextEvent @ 0x82216E08 | size: 0x15C (was pongCameraMgr_6E08) */
bool gdTimeline::FindNextEvent(EventQuery* pQuery, int32_t type, const gdAttribute* pAttributes,
                               int32_t attributeCount) const {
    int32_t index = m_begin.m_index;
    while (index != m_end.m_index && !(m_pEvents[index].m_time.m_time >= pQuery->time)) {
        index = (index + 1) % m_begin.m_size;
    }
    for (; index != m_end.m_index; index = (index + 1) % m_begin.m_size) {
        const gdEvent& event = m_pEvents[index];
        if (event.m_type == type && event.HasAttributes(pAttributes, attributeCount)) {
            pQuery->time = event.m_time.m_time;
            return true;
        }
    }
    return false;
}

/** Expanded in both functions below in the original. */
template <typename Matcher>
bool gdTimeline::FindInWindow(EventQuery* pQuery, int32_t type, Matcher hasAttributes) {
    const auto isInWindow = [&] { return IsInWindow(m_pEvents[m_cursor.m_index], *pQuery); };

    // Any event in the window will do at first.
    int32_t examined = 0;
    while (examined < m_eventCount && !isInWindow()) {
        m_cursor.Advance(m_begin.m_index, m_end.m_index);
        ++examined;
    }
    if (examined >= m_eventCount) return false;

    // Back to the first one.
    const int32_t found = m_cursor.m_index;
    do {
        m_cursor.Retreat(m_begin.m_index, m_end.m_index);
    } while (isInWindow() && m_cursor.m_index != found);
    m_cursor.Advance(m_begin.m_index, m_end.m_index);

    const auto isWanted = [&] {
        const gdEvent& event = m_pEvents[m_cursor.m_index];
        return event.m_type == type && hasAttributes(event);
    };

    // For this one the window is not tested again.
    bool isFound = isWanted();
    if (!isFound) {
        m_cursor.Advance(m_begin.m_index, m_end.m_index);
        const int32_t first = m_cursor.m_index;
        while (isInWindow()) {
            isFound = isWanted();
            if (isFound) break;
            m_cursor.Advance(m_begin.m_index, m_end.m_index);
            if (m_cursor.m_index == first) break;
        }
    }
    if (!isFound) return false;

    pQuery->time = m_pEvents[m_cursor.m_index].m_time.m_time;
    return true;
}

/** gdTimeline::FindEventInWindow @ 0x82216F68 | size: 0x310 (was pg_6F68) */
bool gdTimeline::FindEventInWindow(EventQuery* pQuery, int32_t type, const gdAttribute* pAttributes,
                                   int32_t attributeCount) {
    return FindInWindow(pQuery, type, [=](const gdEvent& event) {
        return event.HasAttributes(pAttributes, attributeCount);
    });
}

/**
 * gdTimeline::ReadEventInWindow @ 0x82217278 | size: 0x308 (was pongCameraMgr_7278_2h)
 *
 * The compiler built the original for its only use, with the type kEventSwingSpeed and one attribute.
 */
bool gdTimeline::ReadEventInWindow(EventQuery* pQuery, int32_t type, gdAttribute* pAttributes,
                                   int32_t attributeCount) {
    return FindInWindow(pQuery, type, [=](const gdEvent& event) {
        return event.ReadAttributes(pAttributes, attributeCount);
    });
}
