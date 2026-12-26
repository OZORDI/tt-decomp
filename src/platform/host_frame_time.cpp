/**
 * host_frame_time.cpp — see platform/host_frame_time.hpp
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/host_frame_time.hpp"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>

#include "platform/host_clock.h"
#include "rage/time_manager.hpp"

namespace {

constexpr double kTicksPerSecond = 49875000.0;
constexpr double kConsoleRate = 60.0;
constexpr double kConsoleTime = 1.0 / kConsoleRate;
constexpr double kLongestTime = 1.0 / 30.0;     // the slowest rate that the game was made for; below it the game is slower
constexpr double kShortestTime = 1.0 / 1000.0;

/**
 * The time between two pictures as the processor sees it jumps, because it waits for the screen and the graphics chip at
 * different places. The game gets the mean of the last pictures instead, and what is missing a little later.
 */
struct State {
    uint64_t m_lastTicks = 0;
    double   m_mean = kConsoleTime;
    double   m_missing = 0.0;       // real time that the game has not had yet
    double   m_partOfStep = 0.0;    // of 1/60 s that has not ended
} s_state;

// This picture, in 1/60 s. The thread that draws reads them as well.
std::atomic<float> s_steps{1.0f};
std::atomic<int>   s_stepCount{1};

double GetNextTime() {
    constexpr double kWeight = 0.1;
    constexpr double kLargestChange = 1.0 / 8.0;    // of the speed, while it makes up for a delay
    constexpr double kLongestPause = 0.1;           // the game does not make up for more, for example while something is loaded
    const uint64_t ticks = hostClock_ReadTimeBase();
    const double measured = static_cast<double>(ticks - s_state.m_lastTicks) / kTicksPerSecond;
    const bool isFirst = s_state.m_lastTicks == 0;
    s_state.m_lastTicks = ticks;
    if (isFirst) {
        return kConsoleTime;
    }
    s_state.m_mean += (std::clamp(measured, kShortestTime, s_state.m_mean * 2.0) - s_state.m_mean) * kWeight;
    s_state.m_mean = std::min(s_state.m_mean, kLongestTime);
    const double missing = s_state.m_missing + std::min(measured, kLongestPause) - s_state.m_mean;
    const double most = s_state.m_mean * kLargestChange;
    const double next = std::clamp(s_state.m_mean + std::clamp(missing * kWeight, -most, most), kShortestTime, kLongestTime);
    s_state.m_missing = std::clamp(missing + s_state.m_mean - next, -kLongestPause, kLongestPause);
    return next;
}

/** The clock is a float. Added to it, a short picture is rounded more the longer the program runs, so the sum is kept here. */
void CorrectClock() {
    static double   s_sum = 0.0;
    static float    s_lastTime = 0.0f;
    static uint32_t s_lastFrame = 0;
    if (g_timeManager.m_frame == s_lastFrame + 1 && g_timeManager.m_lastTime == s_lastTime) {
        s_sum += g_timeManager.m_frameTime;
        g_timeManager.m_time = static_cast<float>(s_sum);
    } else if (g_timeManager.m_frame != s_lastFrame) {
        s_sum = g_timeManager.m_time;    // the first picture, or somebody has set the clock
    }
    s_lastTime = g_timeManager.m_time;
    s_lastFrame = g_timeManager.m_frame;
}

}  // namespace

double hostFrameTime_GetFixedRate() {
    static const double s_rate = [] {
        if (const char* const pText = std::getenv("TT_FIXED_STEP")) {
            const double rate = std::atof(pText);
            return rate == 1.0 ? kConsoleRate : rate;
        }
        for (const char* pName : {"TT_BUTTONS", "TT_PICTURES", "TT_BALL_TEST"}) {
            if (std::getenv(pName) != nullptr) {
                return kConsoleRate;
            }
        }
        return 0.0;
    }();
    return s_rate;
}

bool hostFrameTime_IsConsoleStep() {
    return hostFrameTime_GetFixedRate() == kConsoleRate;
}

void hostFrameTime_BeginUpdate() {
    if (hostFrameTime_IsConsoleStep()) {
        return;
    }
    CorrectClock();
    const double rate = hostFrameTime_GetFixedRate();
    const double time = rate > 0.0 ? 1.0 / rate : GetNextTime();
    const double steps = time * kConsoleRate;
    s_state.m_partOfStep += steps;
    // 0.001: the sum of two halves can be a little less than 1.
    const int count = static_cast<int>(s_state.m_partOfStep + 0.001);
    s_state.m_partOfStep -= count;
    s_stepCount = count;
    s_steps = static_cast<float>(steps);

    g_timeManager.m_fixedFrameTime = static_cast<float>(time);
    g_timeManager.m_fixedFrameRate = static_cast<float>(1.0 / time);
    g_timeManager.m_fixedStepCount = 1;
    g_timeManager.m_realFrameTime = static_cast<float>(time);    // for the menus of a pause, in which the clock stands still
}

float hostFrameTime_PerPicture(float amount) {
    return amount * s_steps;
}

float hostFrameTime_PerConsolePicture(float amount) {
    return amount / s_steps;
}

float hostFrameTime_Keep(float share) {
    const float steps = s_steps;
    return steps == 1.0f || share <= 0.0f ? share : std::pow(share, steps);
}

float hostFrameTime_Take(float share) {
    const float steps = s_steps;
    return steps == 1.0f || share <= 0.0f || share >= 1.0f ? share : 1.0f - std::pow(1.0f - share, steps);
}

uint32_t hostFrameTime_GetPictures(uint32_t count) {
    const float pictures = std::round(static_cast<float>(count) / s_steps);
    return static_cast<uint32_t>(std::max(pictures, 1.0f));
}

int hostFrameTime_GetStepCount() {
    return s_stepCount;
}

bool hostFrameTime_IsMovieDue(float picturesPerSecond) {
    if (hostFrameTime_IsConsoleStep()) {
        return true;    // the game counts pictures then
    }
    static float s_part = 1.0f;    // of a picture of the movie that is over
    s_part += s_steps / static_cast<float>(kConsoleRate) * picturesPerSecond;
    if (s_part < 0.999f) {
        return false;
    }
    s_part = std::min(s_part - 1.0f, 1.0f);
    return true;
}
