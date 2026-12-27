/**
 * host_latency.cpp — see platform/host_latency.hpp
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. A picture goes through three stages at once with others: the updates, the drawing calls in a
 * thread of their own, and the graphics chip. When the last one is the slowest, the first two run ahead of it, and what the
 * player does shows only two or three pictures later. Here the first stage starts so that the picture is finished just when
 * its turn comes, which is the later one of
 *
 *     (picture n left the chip) + (pictures since n) * (time of the slowest stage) - (time of all stages) - margin
 *     (picture n was shown) + (pictures since n) * (shortest time that the screen allows) - (time of all stages) - margin
 *
 * It counts from the last real event each time, so a wrong estimate costs one picture at most and does not add up.
 * TT_LATENCY=1 writes the mean times to the log, TT_LATENCY=0 also switches the waiting off.
 */
#include "platform/platform.h"

#if TT_PLATFORM_APPLE

#include "platform/host_latency.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>

#include <mach/mach_time.h>

#include "platform/apple/picture_times.hpp"

namespace {

constexpr double kMargin = 0.002;           // seconds that a picture is ready too early, and
constexpr double kChipMargin = 0.1;         // this part of the time of the chip, which is the least steady one
constexpr double kLongestWait = 0.1;        // for a picture that does not come, for example because nobody sees the window
constexpr double kLongestStage = 0.1;       // longer ones are pauses
constexpr uint32_t kMostOnTheirWay = 2;     // pictures that are not finished when the updates of another one start

double GetTime() {
    static const double s_secondsPerTick = [] {
        mach_timebase_info_data_t info;
        mach_timebase_info(&info);
        return 1e-9 * info.numer / info.denom;
    }();
    return static_cast<double>(mach_absolute_time()) * s_secondsPerTick;
}

/** The time of a stage, once rather too long and once rather too short: each follows at once to its side and slowly back. */
class StageTime {
public:
    void Add(double seconds) {
        const double time = std::clamp(seconds, 0.0, kLongestStage);
        m_long += (time - m_long) * (time > m_long ? kFast : kSlow);
        m_short += (time - m_short) * (time < m_short ? kFast : kSlow);
    }
    double GetLong() const { return m_long; }
    double GetShort() const { return m_short; }

private:
    static constexpr double kFast = 0.5, kSlow = 0.08;

    double m_long = 0.0, m_short = 0.0;
};

struct Updates {
    double m_start, m_end;
};

/** The last picture that has got so far. */
struct Event {
    uint32_t m_picture = 0;
    double   m_time = 0.0;
};

struct State {
    std::mutex              m_mutex;
    std::condition_variable m_changed;

    double              m_start = 0.0;          // of the updates that run now
    std::deque<Updates> m_updates;              // of the pictures that are not presented yet, the oldest first
    uint32_t            m_presentedCount = 0;
    double              m_presentedTime = 0.0;  // when the thread that draws was free again
    double              m_waited = 0.0;         // by that thread, in this picture
    Event               m_drawn, m_shown;
    double              m_shortestTime = 0.0;
    StageTime           m_updateTime, m_drawTime, m_chipTime;

    // For the log
    static constexpr uint32_t kStartCount = 16;
    double   m_starts[kStartCount] = {};        // by the number of the picture
    double   m_ageSum = 0.0, m_waitSum = 0.0, m_logTime = 0.0;
    uint32_t m_ageCount = 0;
};

/** Never destroyed: other threads can outlive the static objects. */
State& s_state = *new State;

int GetMode() {
    static const int s_mode = [] {
        const char* const pText = std::getenv("TT_LATENCY");
        return pText != nullptr ? std::atoi(pText) : -1;
    }();
    return s_mode;
}

void Log(double now) {
    State& state = s_state;
    if (state.m_logTime == 0.0) {
        state.m_logTime = now;
    }
    constexpr double kLogTime = 2.0;
    if (now - state.m_logTime < kLogTime || state.m_ageCount == 0) {
        return;
    }
    const double count = state.m_ageCount;
    std::fprintf(stderr, "[latency] %.1f pictures/s, input %.1f ms old, waited %.1f; updates %.1f, drawing %.1f, chip %.1f ms\n",
                 count / (now - state.m_logTime), state.m_ageSum / count * 1e3, state.m_waitSum / count * 1e3,
                 state.m_updateTime.GetLong() * 1e3, state.m_drawTime.GetLong() * 1e3, state.m_chipTime.GetLong() * 1e3);
    state.m_ageSum = state.m_waitSum = 0.0;
    state.m_ageCount = 0;
    state.m_logTime = now;
}

/** When the updates of a picture have to start, from what is known now. In doubt too early: a late one costs pictures. */
double GetStart(uint32_t picture) {
    const State& state = s_state;
    const double updates = state.m_updateTime.GetLong();
    const double drawing = state.m_drawTime.GetLong();
    const auto from = [picture](const Event& event, double timePerPicture) {
        return event.m_time + static_cast<double>(picture - event.m_picture) * timePerPicture;
    };
    const double chip = state.m_chipTime.GetShort();
    const double free = from(state.m_drawn, std::max({state.m_updateTime.GetShort(), state.m_drawTime.GetShort(), chip})) - chip;
    const double due = from(state.m_shown, state.m_shortestTime) - state.m_chipTime.GetLong();
    return std::max(free, due) - updates - drawing - kMargin - state.m_chipTime.GetLong() * kChipMargin;
}

}  // namespace

void hostLatency_WaitForInput() {
    State& state = s_state;
    std::unique_lock<std::mutex> lock(state.m_mutex);
    const double begin = GetTime();
    const uint32_t picture = state.m_presentedCount + static_cast<uint32_t>(state.m_updates.size()) + 1;
    if (GetMode() != 0) {
        for (double now = begin; now < begin + kLongestWait; now = GetTime()) {
            const bool hasTooMany = picture > state.m_drawn.m_picture + kMostOnTheirWay + 1;
            const double start = hasTooMany ? begin + kLongestWait : std::min(GetStart(picture), begin + kLongestWait);
            if (now >= start) {
                break;
            }
            state.m_changed.wait_for(lock, std::chrono::duration<double>(start - now));
        }
    }
    state.m_start = GetTime();
    state.m_starts[picture % State::kStartCount] = state.m_start;
    state.m_waitSum += state.m_start - begin;
}

void hostLatency_EndUpdates() {
    constexpr size_t kMostUpdates = 2;    // of the picture that is drawn and of the next one; more were never presented
    State& state = s_state;
    std::lock_guard<std::mutex> lock(state.m_mutex);
    const double now = GetTime();
    state.m_updateTime.Add(now - state.m_start);
    if (state.m_updates.size() >= kMostUpdates) {
        state.m_updates.pop_front();
    }
    state.m_updates.push_back({state.m_start, now});
}

namespace metal::times {

void AddWait(double seconds) {
    std::lock_guard<std::mutex> lock(s_state.m_mutex);
    s_state.m_waited += seconds;
}

void OnCommitted(uint32_t picture, double shortestTime) {
    State& state = s_state;
    std::lock_guard<std::mutex> lock(state.m_mutex);
    state.m_shortestTime = shortestTime;
    if (!state.m_updates.empty()) {
        // It began when both the updates and the picture before were done.
        const double start = std::max(state.m_updates.front().m_end, state.m_presentedTime);
        state.m_drawTime.Add(GetTime() - start - state.m_waited);
        state.m_updates.pop_front();
    }
    state.m_presentedCount = picture;
}

void OnPresented() {
    std::lock_guard<std::mutex> lock(s_state.m_mutex);
    s_state.m_presentedTime = GetTime();
    s_state.m_waited = 0.0;
}

void OnDrawn(uint32_t picture, double workTime) {
    {
        std::lock_guard<std::mutex> lock(s_state.m_mutex);
        s_state.m_drawn = {picture, GetTime()};
        s_state.m_chipTime.Add(workTime);
    }
    s_state.m_changed.notify_all();
}

void OnShown(uint32_t picture) {
    State& state = s_state;
    {
        std::lock_guard<std::mutex> lock(state.m_mutex);
        const double now = GetTime();
        state.m_shown = {picture, now};
        const double age = now - state.m_starts[picture % State::kStartCount];
        if (GetMode() >= 0 && age < 1.0) {
            state.m_ageSum += age;
            ++state.m_ageCount;
            Log(now);
        }
    }
    state.m_changed.notify_all();
}

}  // namespace metal::times

#endif  // TT_PLATFORM_APPLE
