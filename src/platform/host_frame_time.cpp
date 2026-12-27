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

#include "game/creature/fx_cloth.hpp"
#include "game/creature/pong_creature.hpp"
#include "game/data/gd_game_data.hpp"
#include "game/data/player_slots.hpp"
#include "game/match/pong_context.hpp"
#include "game/player/pong_player.hpp"
#include "game/pong_drawable.hpp"
#include "game/pong_motion_blur.hpp"
#include "game/pong_post_effects.hpp"
#include "game/pong_shell.hpp"
#include "graphics/draw_frames.h"
#include "platform/host_clock.h"
#include "rage/time_manager.hpp"
#include "xam/xapi.h"

namespace {

constexpr double kTicksPerSecond = 49875000.0;
constexpr double kConsoleRate = 60.0;
constexpr double kConsoleTime = 1.0 / kConsoleRate;
constexpr double kLongestTime = 1.0 / 30.0;     // of one update; the slowest rate that the game was made for
constexpr double kLongestPicture = 1.0 / 10.0;  // with several updates; below this rate the game is slower
constexpr double kShortestTime = 1.0 / 1000.0;

/**
 * The time between two pictures as the processor sees it jumps, because it waits for the screen and the graphics chip at
 * different places. GetNext gives the mean of the last pictures instead, and what is missing a little later.
 */
class PictureClock {
public:
    /** The time for one picture. `longest`: what the game can take now. */
    double GetNext(double longest);

private:
    uint64_t m_lastTicks = 0;
    double   m_mean = kConsoleTime;
    double   m_missing = 0.0;       // real time that the game has not had yet
};

struct State {
    PictureClock m_clock;
    double   m_partOfStep = 0.0;    // of 1/60 s that has not ended
    double   m_updateTime = kConsoleTime;
    int      m_updatesLeft = 0;     // of this picture
    int      m_shellState = -1;     // in which this picture began
} s_state;

// This update, in 1/60 s. The thread that draws reads them as well.
std::atomic<float> s_steps{1.0f};
std::atomic<int>   s_stepCount{1};
std::atomic<float> s_pictureTime{1.0f / 60.0f};    // with all its updates, in seconds
std::atomic<int>   s_missedMoviePictures{0};

/** Not while the program starts, and not online, where both games count their updates: there a picture has one update. */
bool MayRepeatUpdate() {
    const pongShell& shell = *g_pShell;
    if (g_pGameData->IsOnlineMatch()) {
        return false;
    }
    switch (shell.m_currentState) {
    case GAME_STATE_ATTRACT:
    case GAME_STATE_FRONTEND:
    case GAME_STATE_CHAR_VIEW:
    case GAME_STATE_LOADING:
    case GAME_STATE_CREDITS:
    case GAME_STATE_GAME:
    case GAME_STATE_PAUSE:
    case GAME_STATE_DIALOG:
    case GAME_STATE_TRAINING_UI:
        return true;
    default:
        return false;
    }
}

/** Each update starts a step of the cloths in their own threads. As pongShell::onEndRender does before it draws. */
void WaitForCloths() {
    for (int slot = 0; slot < plrPlayerMgr::SLOT_COUNT; ++slot) {
        const pongPlayer* const player = GetPlayerManager()->m_pPlayers[slot];
        if (player == nullptr || player->m_creature == nullptr) {
            continue;
        }
        const pongDrawable* const drawable = player->m_creature->m_type->m_drawable;
        for (fxCloth* const cloth : {drawable->m_pShirt, drawable->m_pShorts}) {
            if (cloth != nullptr && cloth->m_isRunning) {
                sysThread_WaitTimeout(cloth->m_doneEvent, static_cast<uint32_t>(-1));
                cloth->m_isRunning = false;
            }
        }
    }
}

double PictureClock::GetNext(double longest) {
    constexpr double kWeight = 0.1;
    constexpr double kLargestChange = 1.0 / 8.0;    // of the speed, while it makes up for a delay
    constexpr double kMostMissing = 1.5;            // pictures; the rest is made up for at once
    constexpr double kLongestPause = 0.1;           // it does not make up for more, for example while something is loaded
    constexpr double kNewStart = 0.5;               // nobody has asked for so long that the last pictures do not matter
    const uint64_t ticks = hostClock_ReadTimeBase();
    const double measured = static_cast<double>(ticks - m_lastTicks) / kTicksPerSecond;
    const bool isFirst = m_lastTicks == 0 || measured > kNewStart;
    m_lastTicks = ticks;
    if (isFirst) {
        m_missing = 0.0;
        return std::min(m_mean, longest);
    }
    m_mean += (std::clamp(measured, kShortestTime, m_mean * 2.0) - m_mean) * kWeight;
    m_mean = std::min(m_mean, longest);
    const double missing = m_missing + std::min(measured, kLongestPause) - m_mean;
    const double most = m_mean * kLargestChange;
    const double mostMissing = m_mean * kMostMissing;
    const double excess = missing - std::clamp(missing, -mostMissing, mostMissing);     // the pictures have become slower or faster
    const double next = std::clamp(m_mean + excess + std::clamp(missing * kWeight, -most, most), kShortestTime, longest);
    m_missing = std::clamp(missing + m_mean - next, -kLongestPause, kLongestPause);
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
        for (const char* pName : {"TT_BUTTONS", "TT_TAPS", "TT_PICTURES", "TT_BALL_TEST"}) {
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
    if (s_state.m_updatesLeft == 0) {
        const double longest = MayRepeatUpdate() ? kLongestPicture : kLongestTime;
        const double rate = hostFrameTime_GetFixedRate();
        const double pictureTime = rate > 0.0 ? std::min(1.0 / rate, longest) : s_state.m_clock.GetNext(longest);
        s_pictureTime = static_cast<float>(pictureTime);
        // 0.001: exactly 1/30 s is one update.
        s_state.m_updatesLeft = std::max(static_cast<int>(std::ceil(pictureTime / kLongestTime - 0.001)), 1);
        s_state.m_updateTime = pictureTime / s_state.m_updatesLeft;
        s_state.m_shellState = g_pShell->m_currentState;
    }
    --s_state.m_updatesLeft;
    const double time = s_state.m_updateTime;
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

bool hostFrameTime_NeedsUpdate() {
    const pongShell& shell = *g_pShell;
    // A new state, somebody has drawn already, or a pause or a transition needs the picture as it is now: the rest is dropped.
    if (!shell.m_bRunning || shell.m_bFramePresented || shell.m_currentState != s_state.m_shellState ||
        shell.m_requestedState != pongShell::kNoState || g_renderContext->m_bKeepsFrame[g_phFrameIndex]) {
        s_state.m_updatesLeft = 0;
    }
    if (s_state.m_updatesLeft == 0) {
        return false;
    }
    // The camera has another place from the next update on, which now is in the same picture.
    if (g_pMotionBlur->m_isCutNext[g_phFrameIndex]) {
        g_pMotionBlur->m_isCut[g_phFrameIndex] = true;
    }
    WaitForCloths();
    return true;
}

float hostFrameTime_GetDrawnTime(float updateTime) {
    return hostFrameTime_IsConsoleStep() ? updateTime : s_pictureTime.load();
}

void hostFrameTime_BeginLoadingPicture() {
    if (hostFrameTime_IsConsoleStep()) {
        return;
    }
    static PictureClock s_clock;
    const double rate = hostFrameTime_GetFixedRate();
    const double time = rate > 0.0 ? std::min(1.0 / rate, kLongestPicture) : s_clock.GetNext(kLongestPicture);
    s_pictureTime = static_cast<float>(time);
    s_steps = static_cast<float>(time * kConsoleRate);
    g_timeManager.m_realFrameTime = static_cast<float>(time);    // for the transition to this screen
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
    // A clock of its own: a movie also runs while the program starts, without any updates.
    static PictureClock s_clock;
    static float s_part = 1.0f;    // of a picture of the movie that is over
    const double rate = hostFrameTime_GetFixedRate();
    const double time = rate > 0.0 ? std::min(1.0 / rate, kLongestPicture) : s_clock.GetNext(kLongestPicture);
    s_part += static_cast<float>(time) * picturesPerSecond;
    if (s_part < 0.999f) {
        return false;
    }
    constexpr float kMostMissed = 6.0f;
    s_part = std::min(std::max(s_part - 1.0f, 0.0f), kMostMissed);
    const int missed = static_cast<int>(s_part + 0.001f);
    s_part -= static_cast<float>(missed);
    s_missedMoviePictures = missed;
    return true;
}

int hostFrameTime_TakeMissedMoviePictures() {
    return s_missedMoviePictures.exchange(0);
}
