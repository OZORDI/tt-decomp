/**
 * pong_camera_conditions.cpp
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Named conditions that camera scripts test against the match event timeline.
 * See pong_camera_conditions.hpp for the naming scheme and where names come from.
 */

#include "pong_camera_conditions.hpp"

#include <cmath>
#include <initializer_list>

extern uint32_t g_pReplayMgr;             // @ 0x8271A2EC — guest address of the game data block
extern int32_t  g_cameraState;            // @ 0x825C5EB8
extern float    g_cameraCounterLimit;     // @ 0x825C5EBC — no code writes this; initially 99999
extern float    g_cameraTimeLimit;        // @ 0x825C5EC0 — look-ahead limit; 99999 = none
extern float    g_cameraTransitionTime;   // @ 0x826064BC — clock value at the last transition
extern int32_t  g_cameraOnceTimerState;   // @ 0x826064C0 — 2 disables the once-timers
extern int32_t  g_cameraHitCount;         // @ 0x826064C4 — paddle hits since the last transition
extern float    g_cameraBallSpeedScale;   // @ 0x826064C8 — divisor for the ball's z travel
extern uint8_t  g_swapNearFar;            // @ 0x826064CC — swaps the near/far sides
extern uint8_t  g_cameraSideFlag0;        // @ 0x826064CD
extern uint8_t  g_cameraSideFlag1;        // @ 0x826064CE
extern uint32_t g_cameraShotMasks;        // @ 0x826064D0
extern float    g_cameraBallPosPrev[4];   // @ 0x82619AD0
extern float    g_cameraBallPos[4];       // @ 0x82619AE0
extern uint8_t  g_poiInFrustumPPBB;       // @ 0x825EDD3E
extern uint8_t  g_poiInFrustumPPB;        // @ 0x825EDD3F
extern uint8_t  g_poiInFrustumPPBA;       // @ 0x825EE294

namespace {

enum EventType {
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
    kEventEndOfPoint     = 15,
    kEventMiss           = 16,
    kEventAlmostWayLow   = 17,
    kEventAlmostFarApart = 18,
    kEventReturnOut      = 19,
    kEventSlam           = 20,
    kEventPlayerCollide  = 21,
};

enum EventPropertyType {
    kPropertyTableEnd   = 1,
    kPropertyTableSide  = 2,
    kPropertyPlayer     = 3,
    kPropertyStroke     = 4,
    kPropertyNetOutcome = 5,
};

constexpr EventCondition kEndPZ      = {kPropertyTableEnd, 0};
constexpr EventCondition kEndNZ      = {kPropertyTableEnd, 1};
constexpr EventCondition kPlayerA    = {kPropertyPlayer, 0};
constexpr EventCondition kPlayerB    = {kPropertyPlayer, 1};
constexpr EventCondition kForehand   = {kPropertyStroke, 0};
constexpr EventCondition kBackhand   = {kPropertyStroke, 1};
constexpr EventCondition kNetRebound = {kPropertyNetOutcome, 0};
constexpr EventCondition kNetOver    = {kPropertyNetOutcome, 1};

enum ShotMask : uint32_t {
    kMaskFocusShotA    = 0x00002,
    kMaskFocusShotB    = 0x00004,
    kMaskJustInTimeA   = 0x00010,
    kMaskJustInTimeB   = 0x00100,
    kMaskOverTheTableA = 0x10000,
};

constexpr int kRallyInterestEvents[] = {
    kEventLunge,  kEventJustInTime,  kEventOverTheTable, kEventFocusShot,
    kEventPopFly, kEventTableEndHit, kEventTableSideHit,
};

constexpr float kNoTimeLimit        = 99999.0f;  // @ 0x82079B4C
constexpr float kServiceLeadTime    = 1.25f;     // @ 0x8202CFF4
constexpr float kNextHitOffset      = 0.001f;    // @ 0x8202D168
constexpr float kSlamScoreDelay     = 1.0f;      // @ 0x8202D108
constexpr float kShotMaskLookAhead  = 0.65f;     // @ 0x825C8110

// Offsets inside the game data block.
constexpr uint32_t kElapsedTimeOffset = 0x68CE4;
constexpr uint32_t kTimelineOffset    = 0x68D18;

template <typename T>
T* GuestPtr(uint32_t address) {
    return reinterpret_cast<T*>(static_cast<uintptr_t>(address));
}

void* CurrentTimeline() {
    return GuestPtr<void>(*GuestPtr<const uint32_t>(g_pReplayMgr + kTimelineOffset));
}

// Events store an absolute side; the camera's near side depends on g_swapNearFar.
EventCondition NearSide() {
    return {kPropertyTableSide, g_swapNearFar != 0 ? 1 : 0};
}
EventCondition FarSide() {
    return {kPropertyTableSide, g_swapNearFar != 0 ? 0 : 1};
}

const EventCondition* ConditionData(std::initializer_list<EventCondition> conditions) {
    return conditions.size() != 0 ? conditions.begin() : nullptr;
}

// The original passes a count of -1 with a null list to match on event type alone.
int ConditionCount(std::initializer_list<EventCondition> conditions) {
    return conditions.size() != 0 ? static_cast<int>(conditions.size()) : -1;
}

bool MatchInWindow(EventQuery* query, void* timeline, int eventType,
                   std::initializer_list<EventCondition> conditions = {}) {
    return EventTimeline_FindEventInWindow(timeline, query, eventType, ConditionData(conditions),
                                           ConditionCount(conditions));
}

// The span between query.time and the look-ahead limit, whichever way round they are.
struct SearchSpan {
    EventQuery start;
    float      latest;
};
SearchSpan SpanToLimit(const EventQuery& query) {
    const float time  = query.time;
    const float limit = g_cameraTimeLimit;
    SearchSpan  span;
    span.start.time   = (limit - time >= 0.0f) ? time : limit;
    span.start.window = query.window;
    span.latest       = (time - limit >= 0.0f) ? time : limit;
    return span;
}

// Shared body of the MatchWindow* conditions.
bool MatchConditionsUpToLimit(EventQuery* query, void* timeline, int eventType,
                    std::initializer_list<EventCondition> conditions = {}) {
    SearchSpan span = SpanToLimit(*query);
    if (!EventTimeline_FindNextEvent(timeline, &span.start, eventType, ConditionData(conditions),
                                     ConditionCount(conditions))) {
        return false;
    }
    if (span.start.time > span.latest) return false;
    query->time = span.start.time;
    return true;
}

// pongCameraMgr_3500_fw @ 0x821F3500 | size: 0x9C
bool MatchUpToLimit(EventQuery* query, void* timeline, int eventType) {
    return MatchConditionsUpToLimit(query, timeline, eventType);
}

// pongCameraMgr_35A0_fw @ 0x821F35A0 | size: 0xAC
bool MatchUpToLimitA(EventQuery* query, void* timeline, int eventType) {
    return MatchConditionsUpToLimit(query, timeline, eventType, {kPlayerA});
}

// pongCameraMgr_3650_fw @ 0x821F3650 | size: 0xAC
bool MatchUpToLimitB(EventQuery* query, void* timeline, int eventType) {
    return MatchConditionsUpToLimit(query, timeline, eventType, {kPlayerB});
}

// True when the player scores after `hit` without another paddle hit of theirs in between.
bool ScoresBeforeNextHit(const EventQuery& hit, void* timeline, EventCondition player) {
    EventQuery next = hit;
    if (!EventTimeline_FindNextEvent(timeline, &next, kEventScore, &player, 1)) return false;

    // The original searches from the hit, not from the score it just found, so this
    // compares the following hit against the first one.
    next.time = hit.time + kNextHitOffset;
    return !EventTimeline_FindNextEvent(timeline, &next, kEventPaddleHit, &player, 1) ||
           next.time < hit.time;
}

// pongCameraMgr_3ED8_2h @ 0x821F3ED8 | size: 0x124
bool FindPaddleHitThenScore(EventQuery* query, void* timeline, int playerIndex) {
    const EventCondition player = {kPropertyPlayer, playerIndex};

    SearchSpan span = SpanToLimit(*query);
    if (!EventTimeline_FindNextEvent(timeline, &span.start, kEventPaddleHit, &player, 1)) return false;
    if (span.start.time > span.latest) return false;
    if (!ScoresBeforeNextHit(span.start, timeline, player)) return false;
    query->time = span.start.time;
    return true;
}

bool PaddleHitInWindowThenScore(EventQuery* query, void* timeline, EventCondition player) {
    EventQuery hit = *query;
    if (!EventTimeline_FindEventInWindow(timeline, &hit, kEventPaddleHit, &player, 1)) return false;
    if (!ScoresBeforeNextHit(hit, timeline, player)) return false;
    query->time = hit.time;
    return true;
}

// The shooter plays the shot and the opponent misses. Both searches start from the
// same time, so the miss is not required to follow the shot.
bool ShotWinsPoint(EventQuery* query, void* timeline, int shot, EventCondition shooter,
                   EventCondition opponent) {
    const SearchSpan span = SpanToLimit(*query);

    EventQuery shotQuery = span.start;
    if (!EventTimeline_FindNextEvent(timeline, &shotQuery, shot, &shooter, 1)) return false;
    if (shotQuery.time > span.latest) return false;

    EventQuery missQuery = span.start;
    if (!EventTimeline_FindNextEvent(timeline, &missQuery, kEventMiss, &opponent, 1)) return false;
    if (missQuery.time > span.latest) return false;

    query->time = missQuery.time;
    return true;
}

// The player attempts the shot, then misses within the query window after it.
bool ShotThenMiss(EventQuery* query, void* timeline, int shot, EventCondition player) {
    SearchSpan span = SpanToLimit(*query);
    if (!EventTimeline_FindNextEvent(timeline, &span.start, shot, &player, 1)) return false;
    if (span.start.time > span.latest) return false;
    if (!EventTimeline_FindEventInWindow(timeline, &span.start, kEventMiss, &player, 1)) return false;
    if (span.start.time > span.latest) return false;
    query->time = span.start.time;
    return true;
}

// Seconds the ball needs to travel `distance`, at most 1. Speed is clamped to [0.1, 10].
float DisplacementTime(float distance) {
    float speed = std::fabs((g_cameraBallPos[2] - g_cameraBallPosPrev[2]) / g_cameraBallSpeedScale);
    speed       = (speed - 0.1f >= 0.0f) ? speed : 0.1f;
    speed       = (speed - 10.0f >= 0.0f) ? 10.0f : speed;

    const float seconds = distance / speed;
    return (seconds - 1.0f >= 0.0f) ? 1.0f : seconds;
}

float TimeSinceTransition() {
    return *GuestPtr<const float>(g_pReplayMgr + kElapsedTimeOffset) - g_cameraTransitionTime;
}

bool OnceTimerElapsed(float seconds) {
    if (g_cameraOnceTimerState == 2) return false;
    g_cameraOnceTimerState = 1;
    return TimeSinceTransition() >= seconds;
}

// pg_7CD8_2h @ 0x821F7CD8 | size: 0x11C
//
// True when a paddle hit in the window will bring the hit count to `hits`. A second
// hit just after the window (within 1 ms of the first) counts one fewer.
bool HitCountReached(EventQuery* query, void* timeline, float, float, int hits) {
    const int count = g_cameraHitCount;
    if (g_cameraCounterLimit <= 0.0f) return count == hits;
    if (!(g_cameraCounterLimit > 0.0f)) return false;

    EventQuery afterWindow = *query;
    afterWindow.time       = query->window + afterWindow.time;

    if (!EventTimeline_FindEventInWindow(timeline, query, kEventPaddleHit, nullptr, -1)) return false;
    const float firstHit = query->time;
    if (!MatchUpToLimit(&afterWindow, timeline, kEventPaddleHit)) return false;

    const bool sameHit = std::fabs(firstHit - afterWindow.time) < kNextHitOffset;
    return count == (sameHit ? hits - 1 : hits - 2);
}

// No event of the type, by any player, up to `latest`.
bool NoEventBefore(const EventQuery* query, void* timeline, int eventType, float latest) {
    EventQuery copy = *query;
    return !EventTimeline_FindNextEvent(timeline, &copy, eventType, nullptr, -1) || copy.time > latest;
}

// pongCameraMgr_83B8_fw @ 0x821F83B8 | size: 0x6C
bool NoEventBeforeA(const EventQuery* query, void* timeline, int eventType, float latest) {
    const EventCondition player = kPlayerA;
    EventQuery           copy   = *query;
    return !EventTimeline_FindNextEvent(timeline, &copy, eventType, &player, 1) || copy.time > latest;
}

// pongCameraMgr_8428_fw @ 0x821F8428 | size: 0x6C
bool NoEventBeforeB(const EventQuery* query, void* timeline, int eventType, float latest) {
    const EventCondition player = kPlayerB;
    EventQuery           copy   = *query;
    return !EventTimeline_FindNextEvent(timeline, &copy, eventType, &player, 1) || copy.time > latest;
}

// None of the showy shots happens up to `latest`. Every search runs.
template <typename Search>
bool NoRallyInterestBefore(Search noEventBefore, const EventQuery* query, void* timeline, float latest) {
    bool clear = true;
    for (int eventType : kRallyInterestEvents) {
        EventQuery copy = *query;
        if (!noEventBefore(&copy, timeline, eventType, latest)) clear = false;
    }
    return clear;
}

// True when no condition matches between now and `tolerance` past the look-ahead limit.
// Every condition runs, because some of them move the timeline cursor.
template <int N>
bool NothingAlmostMatches(CameraConditionFn* const (&conditions)[N], const EventQuery* query,
                          void* timeline, float param, float tolerance) {
    const float latest = g_cameraTimeLimit + tolerance;
    bool        clear  = true;
    for (CameraConditionFn* condition : conditions) {
        EventQuery copy = {latest, query->window};
        if (condition(&copy, timeline, param, tolerance) && !(copy.time > latest)) {
            clear = false;
        }
    }
    return clear;
}

bool AlmostMatches(const EventQuery* query, void* timeline, int eventType,
                   EventCondition player, float tolerance) {
    EventQuery copy = *query;
    if (!EventTimeline_FindNextEvent(timeline, &copy, eventType, &player, 1)) return false;
    return copy.time <= g_cameraTimeLimit + tolerance && copy.time >= query->time;
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Serves, lets and paddle hits
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F3780 — The next serve, however far ahead; moves the query to 1.25 s before it.
bool MatchService(EventQuery* query, void* timeline, float, float) {
    if (!EventTimeline_FindNextEvent(timeline, query, kEventServeHit, nullptr, -1)) return false;
    query->time -= kServiceLeadTime;
    return true;
}

// @ 0x821F3800
bool MatchServeHit(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventServeHit);
}

// @ 0x821F3850
bool MatchServeHitA(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventServeHit, {kPlayerA});
}

// @ 0x821F38B0
bool MatchServeHitB(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventServeHit, {kPlayerB});
}

// @ 0x821F3910
bool MatchWindowServeHit(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimit(query, timeline, kEventServeHit);
}

// @ 0x821F3948
bool MatchWindowServeHitA(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitA(query, timeline, kEventServeHit);
}

// @ 0x821F3980
bool MatchWindowServeHitB(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitB(query, timeline, kEventServeHit);
}

// @ 0x821F39B8
bool MatchLetA(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventLet, {kPlayerA});
}

// @ 0x821F3A18
bool MatchLetB(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventLet, {kPlayerB});
}

// @ 0x821F3A78
bool MatchPaddleHit(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventPaddleHit);
}

// @ 0x821F3AC8
bool MatchPaddleHitA(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventPaddleHit, {kPlayerA});
}

// @ 0x821F3B28
bool MatchPaddleHitB(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventPaddleHit, {kPlayerB});
}

// @ 0x821F3B88
bool MatchWindowPaddleHit(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimit(query, timeline, kEventPaddleHit);
}

// @ 0x821F3BC0
bool MatchWindowPaddleHitA(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitA(query, timeline, kEventPaddleHit);
}

// @ 0x821F3BF8
bool MatchWindowPaddleHitB(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitB(query, timeline, kEventPaddleHit);
}

// @ 0x821F3C30 — A paddle hit, searched from the time the ball needs to cover `distance` earlier.
bool MatchPaddleHitDisplaced(EventQuery* query, void* timeline, float distance, float) {
    EventQuery displaced = *query;
    displaced.time -= DisplacementTime(distance);
    return EventTimeline_FindEventInWindow(timeline, &displaced, kEventPaddleHit, nullptr, -1);
}

// @ 0x821F3D08
bool MatchPaddleHitDisplacedA(EventQuery* query, void* timeline, float distance, float) {
    const EventCondition player    = kPlayerA;
    EventQuery           displaced = *query;
    displaced.time -= DisplacementTime(distance);
    return EventTimeline_FindEventInWindow(timeline, &displaced, kEventPaddleHit, &player, 1);
}

// @ 0x821F3DF0
bool MatchPaddleHitDisplacedB(EventQuery* query, void* timeline, float distance, float) {
    const EventCondition player    = kPlayerB;
    EventQuery           displaced = *query;
    displaced.time -= DisplacementTime(distance);
    return EventTimeline_FindEventInWindow(timeline, &displaced, kEventPaddleHit, &player, 1);
}

// ─────────────────────────────────────────────────────────────────────────────
// Points
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F4000 — Moves the query to the earlier of the two results, even if one was not found.
bool MatchWindowPaddleHitThenScore(EventQuery* query, void* timeline, float, float) {
    EventQuery hitA = *query;
    EventQuery hitB = *query;
    const bool foundA = FindPaddleHitThenScore(&hitA, timeline, 0);
    const bool foundB = FindPaddleHitThenScore(&hitB, timeline, 1);
    query->time = (hitA.time - hitB.time >= 0.0f) ? hitB.time : hitA.time;
    return foundA || foundB;
}

// @ 0x821F4080
bool MatchPaddleHitThenScoreA(EventQuery* query, void* timeline, float, float) {
    return PaddleHitInWindowThenScore(query, timeline, kPlayerA);
}

// @ 0x821F4180
bool MatchPaddleHitThenScoreB(EventQuery* query, void* timeline, float, float) {
    return PaddleHitInWindowThenScore(query, timeline, kPlayerB);
}

// @ 0x821F4280
bool MatchWindowPaddleHitThenScoreA(EventQuery* query, void* timeline, float, float) {
    return FindPaddleHitThenScore(query, timeline, 0);
}

// @ 0x821F43A8
bool MatchWindowPaddleHitThenScoreB(EventQuery* query, void* timeline, float, float) {
    return FindPaddleHitThenScore(query, timeline, 1);
}

// @ 0x821F44D0
bool MatchScore(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventScore);
}

// @ 0x821F4520
bool MatchScoreA(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventScore, {kPlayerA});
}

// @ 0x821F4580
bool MatchScoreB(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventScore, {kPlayerB});
}

// @ 0x821F45E0
bool MatchWindowScore(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimit(query, timeline, kEventScore);
}

// @ 0x821F4618
bool MatchWindowScoreA(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitA(query, timeline, kEventScore);
}

// @ 0x821F4650
bool MatchWindowScoreB(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitB(query, timeline, kEventScore);
}

// @ 0x821F4688
bool MatchWindowScoreNotMiss(EventQuery* query, void* timeline, float param, float tolerance) {
    EventQuery scoreQuery = *query;
    EventQuery missQuery  = *query;
    const bool scored = MatchWindowScore(&scoreQuery, timeline, param, tolerance);
    const bool missed = MatchWindowMiss(&missQuery, timeline, param, tolerance);
    return scored && !missed;
}

// @ 0x821F46F8
bool MatchWindowScoreBNotMissA(EventQuery* query, void* timeline, float param, float tolerance) {
    EventQuery scoreQuery = *query;
    EventQuery missQuery  = *query;
    const bool scored = MatchWindowScoreB(&scoreQuery, timeline, param, tolerance);
    const bool missed = MatchWindowMissA(&missQuery, timeline, param, tolerance);
    return scored && !missed;
}

// @ 0x821F4768
bool MatchWindowScoreANotMissB(EventQuery* query, void* timeline, float param, float tolerance) {
    EventQuery scoreQuery = *query;
    EventQuery missQuery  = *query;
    const bool scored = MatchWindowScoreA(&scoreQuery, timeline, param, tolerance);
    const bool missed = MatchWindowMissB(&missQuery, timeline, param, tolerance);
    return scored && !missed;
}

// @ 0x821F47D8 — Each search starts from the event the previous one found.
bool MatchWindowMissOrScoreNotReturnOut(EventQuery* query, void* timeline,
                                        float param, float tolerance) {
    const bool missed    = MatchWindowMiss(query, timeline, param, tolerance);
    const bool scored    = MatchWindowScore(query, timeline, param, tolerance);
    const bool returnOut = MatchWindowReturnOut(query, timeline, param, tolerance);
    return (missed || scored) && !returnOut;
}

// @ 0x821F4850
bool MatchMiss(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventMiss);
}

// @ 0x821F48A0
bool MatchMissA(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventMiss, {kPlayerA});
}

// @ 0x821F4900
bool MatchMissB(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventMiss, {kPlayerB});
}

// @ 0x821F4960
bool MatchWindowMiss(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimit(query, timeline, kEventMiss);
}

// @ 0x821F4998
bool MatchWindowMissA(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitA(query, timeline, kEventMiss);
}

// @ 0x821F49D0
bool MatchWindowMissB(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitB(query, timeline, kEventMiss);
}

// @ 0x821F4FB0
bool MatchEndOfPointA(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventEndOfPoint, {kPlayerA});
}

// @ 0x821F5010
bool MatchEndOfPointB(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventEndOfPoint, {kPlayerB});
}

// @ 0x821F5070
bool MatchWindowEndOfPointA(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitA(query, timeline, kEventEndOfPoint);
}

// @ 0x821F50A8
bool MatchWindowEndOfPointB(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitB(query, timeline, kEventEndOfPoint);
}

// ─────────────────────────────────────────────────────────────────────────────
// Returns out
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F4A08
bool MatchReturnOut(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventReturnOut);
}

// @ 0x821F4A58
bool MatchReturnOutSideNearPZ(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventReturnOut, {kEndPZ, NearSide()});
}

// @ 0x821F4AD8
bool MatchReturnOutSideNearNZ(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventReturnOut, {kEndNZ, NearSide()});
}

// @ 0x821F4B50
bool MatchReturnOutSideFarPZ(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventReturnOut, {kEndPZ, FarSide()});
}

// @ 0x821F4BC8
bool MatchReturnOutSideFarNZ(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventReturnOut, {kEndNZ, FarSide()});
}

// @ 0x821F4C40
bool MatchWindowReturnOut(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimit(query, timeline, kEventReturnOut);
}

// @ 0x821F4C78
bool MatchWindowReturnOutSideNearPZ(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventReturnOut, {kEndPZ, NearSide()});
}

// @ 0x821F4D48
bool MatchWindowReturnOutSideNearNZ(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventReturnOut, {kEndNZ, NearSide()});
}

// @ 0x821F4E18
bool MatchWindowReturnOutSideFarPZ(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventReturnOut, {kEndPZ, FarSide()});
}

// @ 0x821F4EE8
bool MatchWindowReturnOutSideFarNZ(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventReturnOut, {kEndNZ, FarSide()});
}

// ─────────────────────────────────────────────────────────────────────────────
// Net, player and table collisions
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F50E0
bool MatchWindowPlayerCollide(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimit(query, timeline, kEventPlayerCollide);
}

// @ 0x821F5118
bool MatchWindowPlayerCollideA(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitA(query, timeline, kEventPlayerCollide);
}

// @ 0x821F5150
bool MatchWindowPlayerCollideB(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitB(query, timeline, kEventPlayerCollide);
}

// @ 0x821F5188
bool MatchWindowNetCollideReboundA(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventNetCollide, {kPlayerA, kNetRebound});
}

// @ 0x821F5248
bool MatchWindowNetCollideReboundB(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventNetCollide, {kPlayerB, kNetRebound});
}

// @ 0x821F5308
bool MatchWindowNetCollideRebound(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventNetCollide, {kNetRebound});
}

// @ 0x821F53B8
bool MatchWindowNetCollideOver(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventNetCollide, {kNetOver});
}

// @ 0x821F5468
bool MatchTableEndHitPZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableEndHit, {kPlayerA, kEndPZ});
}

// @ 0x821F54D0
bool MatchTableEndHitPZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableEndHit, {kPlayerB, kEndPZ});
}

// @ 0x821F5538
bool MatchTableEndHitNZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableEndHit, {kPlayerA, kEndNZ});
}

// @ 0x821F55A0
bool MatchTableEndHitNZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableEndHit, {kPlayerB, kEndNZ});
}

// @ 0x821F5608
bool MatchWindowTableEndHitPZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableEndHit, {kPlayerA, kEndPZ});
}

// @ 0x821F56C8
bool MatchWindowTableEndHitPZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableEndHit, {kPlayerB, kEndPZ});
}

// @ 0x821F5788
bool MatchWindowTableEndHitNZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableEndHit, {kPlayerA, kEndNZ});
}

// @ 0x821F5848
bool MatchWindowTableEndHitNZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableEndHit, {kPlayerB, kEndNZ});
}

// @ 0x821F5900
bool MatchTableSideHitNearPZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableSideHit, {kPlayerA, kEndPZ, NearSide()});
}

// @ 0x821F5988
bool MatchTableSideHitNearPZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableSideHit, {kPlayerB, kEndPZ, NearSide()});
}

// @ 0x821F5A10
bool MatchTableSideHitNearNZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableSideHit, {kPlayerA, kEndNZ, NearSide()});
}

// @ 0x821F5A98
bool MatchTableSideHitNearNZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableSideHit, {kPlayerB, kEndNZ, NearSide()});
}

// @ 0x821F5B20
bool MatchTableSideHitFarPZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableSideHit, {kPlayerA, kEndPZ, FarSide()});
}

// @ 0x821F5BA8
bool MatchTableSideHitFarPZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableSideHit, {kPlayerB, kEndPZ, FarSide()});
}

// @ 0x821F5C30
bool MatchTableSideHitFarNZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableSideHit, {kPlayerA, kEndNZ, FarSide()});
}

// @ 0x821F5CB8
bool MatchTableSideHitFarNZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventTableSideHit, {kPlayerB, kEndNZ, FarSide()});
}

// @ 0x821F5D38
bool MatchWindowTableSideHitNearPZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableSideHit, {kPlayerA, kEndPZ, NearSide()});
}

// @ 0x821F5E18
bool MatchWindowTableSideHitNearPZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableSideHit, {kPlayerB, kEndPZ, NearSide()});
}

// @ 0x821F5EF8
bool MatchWindowTableSideHitNearNZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableSideHit, {kPlayerA, kEndNZ, NearSide()});
}

// @ 0x821F5FD8
bool MatchWindowTableSideHitNearNZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableSideHit, {kPlayerB, kEndNZ, NearSide()});
}

// @ 0x821F60B0
bool MatchWindowTableSideHitFarPZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableSideHit, {kPlayerA, kEndPZ, FarSide()});
}

// @ 0x821F6188
bool MatchWindowTableSideHitFarPZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableSideHit, {kPlayerB, kEndPZ, FarSide()});
}

// @ 0x821F6260
bool MatchWindowTableSideHitFarNZ_A(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableSideHit, {kPlayerA, kEndNZ, FarSide()});
}

// @ 0x821F6338
bool MatchWindowTableSideHitFarNZ_B(EventQuery* query, void* timeline, float, float) {
    return MatchConditionsUpToLimit(query, timeline, kEventTableSideHit, {kPlayerB, kEndNZ, FarSide()});
}

// ─────────────────────────────────────────────────────────────────────────────
// Shot types
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F6410
bool MatchLungeForehandA(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventLunge, {kPlayerA, kForehand});
}

// @ 0x821F6478
bool MatchLungeForehandB(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventLunge, {kPlayerB, kForehand});
}

// @ 0x821F64E8
bool MatchLungeBackhandA(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventLunge, {kPlayerA, kBackhand});
}

// @ 0x821F6558
bool MatchLungeBackhandB(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventLunge, {kPlayerB, kBackhand});
}

// @ 0x821F65C0
bool MatchLungeForehand(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventLunge, {kForehand});
}

// @ 0x821F6620
bool MatchLungeBackhand(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventLunge, {kBackhand});
}

// @ 0x821F6680
bool MatchLunge(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventLunge);
}

// @ 0x821F66D0
bool MatchJustInTime(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventJustInTime);
}

// @ 0x821F6720
bool MatchOverTheTable(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventOverTheTable);
}

// @ 0x821F6770
bool MatchOverTheTableForehand(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventOverTheTable, {kForehand});
}

// @ 0x821F67D0
bool MatchOverTheTableBackhand(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventOverTheTable, {kBackhand});
}

// @ 0x821F6830
bool MatchFocusShot(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventFocusShot);
}

// @ 0x821F6880
bool MatchSlam(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventSlam);
}

// @ 0x821F68D0
bool MatchSlamA(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventSlam, {kPlayerA});
}

// @ 0x821F6930
bool MatchSlamB(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventSlam, {kPlayerB});
}

// @ 0x821F6990 — No registered name; this one is descriptive.
// The score search starts 1 s after the query time, not after the slam.
bool SlamThenScore(EventQuery* query, void* timeline, float param, float tolerance) {
    EventQuery slamQuery = *query;
    if (!MatchWindowSlam(&slamQuery, timeline, param, tolerance)) return false;

    EventQuery scoreQuery = *query;
    scoreQuery.time += kSlamScoreDelay;
    return MatchWindowScore(&scoreQuery, timeline, param, tolerance);
}

// @ 0x821F6A20
bool SlamThenScoreA(EventQuery* query, void* timeline, float param, float tolerance) {
    EventQuery slamQuery = *query;
    if (!MatchWindowSlamA(&slamQuery, timeline, param, tolerance)) return false;

    EventQuery scoreQuery = *query;
    scoreQuery.time += kSlamScoreDelay;
    return MatchWindowScore(&scoreQuery, timeline, param, tolerance);
}

// @ 0x821F6AB0
bool SlamThenScoreB(EventQuery* query, void* timeline, float param, float tolerance) {
    EventQuery slamQuery = *query;
    if (!MatchWindowSlamB(&slamQuery, timeline, param, tolerance)) return false;

    EventQuery scoreQuery = *query;
    scoreQuery.time += kSlamScoreDelay;
    return MatchWindowScore(&scoreQuery, timeline, param, tolerance);
}

// @ 0x821F6B40
bool MatchWindowSlam(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimit(query, timeline, kEventSlam);
}

// @ 0x821F6B78
bool MatchWindowSlamA(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitA(query, timeline, kEventSlam);
}

// @ 0x821F6BB0
bool MatchWindowSlamB(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitB(query, timeline, kEventSlam);
}

// @ 0x821F6D00
bool MatchWindowFocusWinPointA(EventQuery* query, void* timeline, float, float) {
    return ShotWinsPoint(query, timeline, kEventFocusShot, kPlayerA, kPlayerB);
}

// @ 0x821F6DE0
bool MatchWindowFocusWinPointB(EventQuery* query, void* timeline, float, float) {
    return ShotWinsPoint(query, timeline, kEventFocusShot, kPlayerB, kPlayerA);
}

// @ 0x821F6EC0
bool MatchWindowFocusMissA(EventQuery* query, void* timeline, float, float) {
    return ShotThenMiss(query, timeline, kEventFocusShot, kPlayerA);
}

// @ 0x821F6FA8
bool MatchWindowFocusMissB(EventQuery* query, void* timeline, float, float) {
    return ShotThenMiss(query, timeline, kEventFocusShot, kPlayerB);
}

// @ 0x821F7090
bool MatchWindowLungeWinPointA(EventQuery* query, void* timeline, float, float) {
    return ShotWinsPoint(query, timeline, kEventLunge, kPlayerA, kPlayerB);
}

// @ 0x821F7170
bool MatchWindowLungeWinPointB(EventQuery* query, void* timeline, float, float) {
    return ShotWinsPoint(query, timeline, kEventLunge, kPlayerB, kPlayerA);
}

// @ 0x821F7250
bool MatchWindowLungeMissA(EventQuery* query, void* timeline, float, float) {
    return ShotThenMiss(query, timeline, kEventLunge, kPlayerA);
}

// @ 0x821F7338
bool MatchWindowLungeMissB(EventQuery* query, void* timeline, float, float) {
    return ShotThenMiss(query, timeline, kEventLunge, kPlayerB);
}

// @ 0x821F7420
bool MatchPopFlyA(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventPopFly, {kPlayerA});
}

// @ 0x821F7480
bool MatchPopFlyB(EventQuery* query, void* timeline, float, float) {
    return MatchInWindow(query, timeline, kEventPopFly, {kPlayerB});
}

// @ 0x821F74E0
bool MatchWindowPopFlyA(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitA(query, timeline, kEventPopFly);
}

// @ 0x821F7518
bool MatchWindowPopFlyB(EventQuery* query, void* timeline, float, float) {
    return MatchUpToLimitB(query, timeline, kEventPopFly);
}

// ─────────────────────────────────────────────────────────────────────────────
// Shot masks and view-frustum flags
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F3700 — Registered without a name.
bool MatchSideFlagA(EventQuery*, void*, float, float) {
    return (g_swapNearFar != 0 ? g_cameraSideFlag1 : g_cameraSideFlag0) != 0;
}

// @ 0x821F3740 — Registered without a name.
bool MatchSideFlagB(EventQuery*, void*, float, float) {
    return (g_swapNearFar != 0 ? g_cameraSideFlag0 : g_cameraSideFlag1) != 0;
}

// @ 0x821F6BE8
bool MatchJustInTimeMaskA(EventQuery*, void*, float, float) {
    return (g_cameraShotMasks & kMaskJustInTimeA) != 0;
}

// @ 0x821F6C20
bool MatchJustInTimeMaskB(EventQuery*, void*, float, float) {
    return (g_cameraShotMasks & kMaskJustInTimeB) != 0;
}

// @ 0x821F6C58
bool MatchOverTheTableMaskA(EventQuery*, void*, float, float) {
    return (g_cameraShotMasks & kMaskOverTheTableA) != 0;
}

// @ 0x821F6C90
bool MatchFocusShotMaskA(EventQuery*, void*, float, float) {
    return (g_cameraShotMasks & kMaskFocusShotA) != 0;
}

// @ 0x821F6CC8
bool MatchFocusShotMaskB(EventQuery*, void*, float, float) {
    return (g_cameraShotMasks & kMaskFocusShotB) != 0;
}

// @ 0x821F98A8
bool MatchPOI_PPBA_EnteringViewFrustum(EventQuery*, void*, float, float) {
    return g_poiInFrustumPPBA != 0;
}

// @ 0x821F98B8
bool MatchPOI_PPBB_EnteringViewFrustum(EventQuery*, void*, float, float) {
    return g_poiInFrustumPPBB != 0;
}

// @ 0x821F98C8
bool MatchPOI_PPB_EnteringViewFrustum(EventQuery*, void*, float, float) {
    return g_poiInFrustumPPB != 0;
}

// @ 0x821F98D8
bool MatchPOI_PPBA_ExitingViewFrustum(EventQuery*, void*, float, float) {
    return g_poiInFrustumPPBA == 0;
}

// @ 0x821F98F0
bool MatchPOI_PPBB_ExitingViewFrustum(EventQuery*, void*, float, float) {
    return g_poiInFrustumPPBB == 0;
}

// @ 0x821F9908
bool MatchPOI_PPB_ExitingViewFrustum(EventQuery*, void*, float, float) {
    return g_poiInFrustumPPB == 0;
}

// ─────────────────────────────────────────────────────────────────────────────
// Timers
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F7550
bool MatchTimer(EventQuery*, void*, float, float seconds) {
    return TimeSinceTransition() >= seconds;
}

// @ 0x821F7588
bool MatchTimerPointFiveSec(EventQuery*, void*, float, float) {
    return TimeSinceTransition() >= 0.5f;
}

// @ 0x821F75C8
bool MatchTimerPointThreeSevenFiveSec(EventQuery*, void*, float, float) {
    return TimeSinceTransition() >= 0.375f;
}

// @ 0x821F7608
bool MatchTimerPointSevenFiveSec(EventQuery*, void*, float, float) {
    return TimeSinceTransition() >= 0.75f;
}

// @ 0x821F7648
bool MatchTimerOneSec(EventQuery*, void*, float, float) {
    return TimeSinceTransition() >= 1.0f;
}

// @ 0x821F7688
bool MatchTimerTwoSec(EventQuery*, void*, float, float) {
    return TimeSinceTransition() >= 2.0f;
}

// @ 0x821F76C8
bool MatchOnceTimerPointTwoFiveSec(EventQuery*, void*, float, float) {
    return OnceTimerElapsed(0.25f);
}

// @ 0x821F7738
bool MatchOnceTimerPointThreeSevenFiveSec(EventQuery*, void*, float, float) {
    return OnceTimerElapsed(0.375f);
}

// @ 0x821F77A8
bool MatchOnceTimerPointFiveSec(EventQuery*, void*, float, float) {
    return OnceTimerElapsed(0.5f);
}

// ─────────────────────────────────────────────────────────────────────────────
// Rally hit counter
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F7DF8
bool MatchCounterOneHits(EventQuery* query, void* timeline, float param, float tolerance) {
    return HitCountReached(query, timeline, param, tolerance, 1);
}

// @ 0x821F7E00
bool MatchCounterTwoHits(EventQuery* query, void* timeline, float param, float tolerance) {
    return HitCountReached(query, timeline, param, tolerance, 2);
}

// @ 0x821F7E08
bool MatchCounterThreeHits(EventQuery* query, void* timeline, float param, float tolerance) {
    return HitCountReached(query, timeline, param, tolerance, 3);
}

// @ 0x821F7E10
bool MatchCounterFourHits(EventQuery* query, void* timeline, float param, float tolerance) {
    return HitCountReached(query, timeline, param, tolerance, 4);
}

// @ 0x821F7E18
bool MatchCounterFiveHits(EventQuery* query, void* timeline, float param, float tolerance) {
    return HitCountReached(query, timeline, param, tolerance, 5);
}

// @ 0x821F7E20
bool MatchCounterSixHits(EventQuery* query, void* timeline, float param, float tolerance) {
    return HitCountReached(query, timeline, param, tolerance, 6);
}

// ─────────────────────────────────────────────────────────────────────────────
// Points of interest
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F80E0 — Any showy shot in the window.
// Every search runs, because each one moves the timeline cursor.
bool MatchInterestRally(EventQuery* query, void* timeline, float, float) {
    bool found = false;
    for (int eventType : kRallyInterestEvents) {
        EventQuery copy = *query;
        found |= EventTimeline_FindEventInWindow(timeline, &copy, eventType, nullptr, -1);
    }
    return found;
}

// @ 0x821F8250 — Any showy way for the point to end.
bool MatchWindowInterestConclude(EventQuery* query, void* timeline, float param, float tolerance) {
    static CameraConditionFn* const kConditions[] = {
        MatchWindowPlayerCollide,
        SlamThenScore,
        MatchWindowNetCollideRebound,
        MatchWindowFocusMissA,
        MatchWindowFocusMissB,
        MatchWindowLungeMissA,
        MatchWindowLungeMissB,
    };
    bool found = false;
    for (CameraConditionFn* condition : kConditions) {
        EventQuery copy = *query;
        found |= condition(&copy, timeline, param, tolerance);
    }
    return found;
}

// @ 0x821F8498
bool MatchNotAlmostInterestRallyA(EventQuery* query, void* timeline, float, float tolerance) {
    return NoRallyInterestBefore(NoEventBeforeA, query, timeline, g_cameraTimeLimit + tolerance);
}

// @ 0x821F85D8
bool MatchNotAlmostInterestRallyB(EventQuery* query, void* timeline, float, float tolerance) {
    return NoRallyInterestBefore(NoEventBeforeB, query, timeline, g_cameraTimeLimit + tolerance);
}

// @ 0x821F8718
bool MatchNotAlmostInterestRally(EventQuery* query, void* timeline, float, float tolerance) {
    return NoRallyInterestBefore(NoEventBefore, query, timeline, g_cameraTimeLimit + tolerance);
}

// @ 0x821F8960
bool MatchNotAlmostInterestConcludeExcludeScore(EventQuery* query, void* timeline,
                                                float param, float tolerance) {
    static CameraConditionFn* const kConditions[] = {
        MatchWindowPlayerCollide,
        SlamThenScore,
        MatchWindowNetCollideRebound,
        MatchWindowFocusMissA,
        MatchWindowFocusMissB,
        MatchWindowLungeMissA,
        MatchWindowLungeMissB,
        MatchWindowMiss,
        MatchWindowReturnOut,
    };
    return NothingAlmostMatches(kConditions, query, timeline, param, tolerance);
}

// @ 0x821F8C98
bool MatchNotAlmostInterestConcludeA(EventQuery* query, void* timeline,
                                     float param, float tolerance) {
    static CameraConditionFn* const kConditions[] = {
        MatchWindowPlayerCollideA,
        SlamThenScoreA,
        MatchWindowPaddleHitThenScoreA,
        MatchWindowNetCollideRebound,
        MatchWindowFocusMissA,
        MatchWindowLungeMissA,
        MatchWindowMissA,
        MatchWindowReturnOut,
    };
    return NothingAlmostMatches(kConditions, query, timeline, param, tolerance);
}

// @ 0x821F8F88
bool MatchNotAlmostInterestConcludeB(EventQuery* query, void* timeline,
                                     float param, float tolerance) {
    static CameraConditionFn* const kConditions[] = {
        MatchWindowPlayerCollideB,
        SlamThenScoreB,
        MatchWindowPaddleHitThenScoreB,
        MatchWindowNetCollideRebound,
        MatchWindowFocusMissB,
        MatchWindowLungeMissB,
        MatchWindowMissB,
        MatchWindowReturnOut,
    };
    return NothingAlmostMatches(kConditions, query, timeline, param, tolerance);
}

// @ 0x821F9278
bool MatchNotAlmostInterestConclude(EventQuery* query, void* timeline,
                                    float param, float tolerance) {
    static CameraConditionFn* const kConditions[] = {
        MatchWindowPlayerCollide,
        SlamThenScore,
        MatchWindowPaddleHitThenScoreA,
        MatchWindowPaddleHitThenScoreB,
        MatchWindowNetCollideRebound,
        MatchWindowFocusMissA,
        MatchWindowFocusMissB,
        MatchWindowLungeMissA,
        MatchWindowLungeMissB,
        MatchWindowMiss,
        MatchWindowReturnOut,
    };
    return NothingAlmostMatches(kConditions, query, timeline, param, tolerance);
}

// @ 0x821F9648
bool MatchAlmostWayLowA(EventQuery* query, void* timeline, float, float tolerance) {
    return AlmostMatches(query, timeline, kEventAlmostWayLow, kPlayerA, tolerance);
}

// @ 0x821F96E0
bool MatchAlmostWayLowB(EventQuery* query, void* timeline, float, float tolerance) {
    return AlmostMatches(query, timeline, kEventAlmostWayLow, kPlayerB, tolerance);
}

// @ 0x821F9778
bool MatchAlmostFarApartA(EventQuery* query, void* timeline, float, float tolerance) {
    return AlmostMatches(query, timeline, kEventAlmostFarApart, kPlayerA, tolerance);
}

// @ 0x821F9810
bool MatchAlmostFarApartB(EventQuery* query, void* timeline, float, float tolerance) {
    return AlmostMatches(query, timeline, kEventAlmostFarApart, kPlayerB, tolerance);
}

// ─────────────────────────────────────────────────────────────────────────────
// Current camera state (registered without names)
// ─────────────────────────────────────────────────────────────────────────────

// @ 0x821F7E28
bool MatchCameraState0(EventQuery*, void*, float, float) {
    return g_cameraState == 0;
}

// @ 0x821F7E40
bool MatchCameraState1(EventQuery*, void*, float, float) {
    return g_cameraState == 1;
}

// @ 0x821F7E60
bool MatchCameraState2(EventQuery*, void*, float, float) {
    return g_cameraState == 2;
}

// @ 0x821F7E80
bool MatchCameraState3(EventQuery*, void*, float, float) {
    return g_cameraState == 3;
}

// @ 0x821F7EA0
bool MatchCameraState4(EventQuery*, void*, float, float) {
    return g_cameraState == 4;
}

// @ 0x821F7EC0
bool MatchCameraState5(EventQuery*, void*, float, float) {
    return g_cameraState == 5;
}

// @ 0x821F7EE0
bool MatchCameraState6(EventQuery*, void*, float, float) {
    return g_cameraState == 6;
}

// @ 0x821F7F00
bool MatchCameraState7(EventQuery*, void*, float, float) {
    return g_cameraState == 7;
}

// @ 0x821F7F20
bool MatchCameraState8(EventQuery*, void*, float, float) {
    return g_cameraState == 8;
}

// @ 0x821F7F40
bool MatchCameraState9(EventQuery*, void*, float, float) {
    return g_cameraState == 9;
}

// @ 0x821F7F60
bool MatchCameraState10(EventQuery*, void*, float, float) {
    return g_cameraState == 10;
}

// @ 0x821F7F80
bool MatchCameraState11(EventQuery*, void*, float, float) {
    return g_cameraState == 11;
}

// @ 0x821F7FA0
bool MatchCameraState12(EventQuery*, void*, float, float) {
    return g_cameraState == 12;
}

// @ 0x821F7FC0
bool MatchCameraState13(EventQuery*, void*, float, float) {
    return g_cameraState == 13;
}

// @ 0x821F7FE0
bool MatchCameraState14(EventQuery*, void*, float, float) {
    return g_cameraState == 14;
}

// @ 0x821F8000
bool MatchCameraState15(EventQuery*, void*, float, float) {
    return g_cameraState == 15;
}

// @ 0x821F8020
bool MatchCameraState16(EventQuery*, void*, float, float) {
    return g_cameraState == 16;
}

// @ 0x821F8040
bool MatchCameraState17(EventQuery*, void*, float, float) {
    return g_cameraState == 17;
}

// @ 0x821F8060
bool MatchCameraState18(EventQuery*, void*, float, float) {
    return g_cameraState == 18;
}

// @ 0x821F8080
bool MatchCameraState19(EventQuery*, void*, float, float) {
    return g_cameraState == 19;
}

// @ 0x821F80A0
bool MatchCameraState20(EventQuery*, void*, float, float) {
    return g_cameraState == 20;
}

// @ 0x821F80C0
bool MatchCameraState21(EventQuery*, void*, float, float) {
    return g_cameraState == 21;
}

// ─────────────────────────────────────────────────────────────────────────────
// Per-frame updates
// ─────────────────────────────────────────────────────────────────────────────

// pg_7818 @ 0x821F7818 | size: 0xBC
void UpdatePaddleHitCount(const EventQuery* query) {
    void*      timeline = CurrentTimeline();
    EventQuery copy     = *query;
    if (MatchPaddleHitA(&copy, timeline, 0.0f, 0.0f) ||
        MatchPaddleHitB(&copy, timeline, 0.0f, 0.0f)) {
        ++g_cameraHitCount;
    }
}

// pongCameraMgr_78D8_2h @ 0x821F78D8 | size: 0x3FC
//
// Looks 0.65 s ahead of the query. If a rally-ending hit is coming, the masks are
// cleared; otherwise each shot type found in that span sets its bit.
//
// The results of the last five searches are not used.
void UpdateShotMasks(const EventQuery* query) {
    void*            timeline  = CurrentTimeline();
    const EventQuery lookAhead = {query->time + kShotMaskLookAhead, query->window};

    // Limits every MatchWindow* search below to the span [query, lookAhead].
    g_cameraTimeLimit = query->time;

    EventQuery copy = lookAhead;
    if (MatchWindowPaddleHitThenScore(&copy, timeline, 0.0f, 0.0f)) {
        g_cameraShotMasks = 0;
        g_cameraTimeLimit = kNoTimeLimit;
        return;
    }

    using PlayerSearch = bool(EventQuery*, void*, int);
    const auto updateMask = [&](uint32_t mask, int eventType, PlayerSearch* search) {
        if ((g_cameraShotMasks & mask) != 0) return;
        EventQuery shotQuery = lookAhead;
        if (search(&shotQuery, timeline, eventType)) g_cameraShotMasks |= mask;
    };
    updateMask(kMaskFocusShotA, kEventFocusShot, MatchUpToLimitA);
    updateMask(kMaskFocusShotB, kEventFocusShot, MatchUpToLimitB);
    updateMask(kMaskJustInTimeA, kEventJustInTime, MatchUpToLimitA);
    updateMask(kMaskJustInTimeB, kEventJustInTime, MatchUpToLimitB);
    updateMask(kMaskOverTheTableA, kEventOverTheTable, MatchUpToLimitA);

    copy = lookAhead;
    MatchUpToLimitB(&copy, timeline, kEventOverTheTable);
    for (EventCondition stroke : {kForehand, kBackhand}) {
        for (EventCondition player : {kPlayerA, kPlayerB}) {
            copy = lookAhead;
            MatchConditionsUpToLimit(&copy, timeline, kEventLunge, {player, stroke});
        }
    }

    g_cameraTimeLimit = kNoTimeLimit;
}
