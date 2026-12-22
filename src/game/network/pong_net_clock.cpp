/**
 * pong_net_clock.cpp — clocks of the network code
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_net_clock.hpp"

#include <cstdio>
#if !defined(__PPC__)
#include <chrono>
#endif

#include "game/network/pong_net_game_access.hpp"

extern "C" {
void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail
extern void* g_pShell;                        // @ 0x825EAB30 — game loop

extern float    g_cm_frameRate;               // @ 0x825CAEC4 — 60
extern uint32_t g_unk825CAEE0;                // @ 0x825CAEE0 — number of the frame

void     pg_SleepYield(int milliseconds);     // @ 0x82566C80
uint32_t sysThread_WaitTimeout(void* handle, int timeout) __asm__("_sysThread_WaitTimeout");   // @ 0x8242C3B8
void     sysIpcSetEvent(void* event) __asm__("_sysIpcSetEvent");          // @ 0x82566C40
void* xam_CreateEvent(void* attributes, int manualReset, int initialState, const char* name);   // @ 0x82566C88
void  sysIpcHandle_Close(void* handle) __asm__("_sysIpcHandle_Close");    // @ 0x82566F10
}

namespace pongnet {

namespace {

constexpr int64_t kTicksPerSecond = 49875000;
constexpr float kSecondsPerTick = 1.0f / static_cast<float>(kTicksPerSecond);   // @ 0x8202D998

/** Time base register of the processor. */
uint64_t ReadTicks() {
#if defined(__PPC__)
    uint64_t ticks = 0;
    __asm__ volatile("mftb %L0" : "+r"(ticks));   // one instruction reads all 64 bits on this processor
    return ticks;
#else
    using Ticks = std::chrono::duration<int64_t, std::ratio<1, kTicksPerSecond>>;
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    return static_cast<uint64_t>(std::chrono::duration_cast<Ticks>(now).count());
#endif
}

constexpr int kNoFrame = -1;
constexpr int kInfinite = -1;

/** Moves the whole part of `fraction` above 1 to `whole` once it exceeds 2. */
void CarryFrames(int32_t& whole, float& fraction) {
    if (fraction > 2.0f) {
        const auto frames = static_cast<int32_t>(fraction - 1.0f);
        whole += frames;
        fraction -= static_cast<float>(frames);
    }
}

void SetTextToZero(NetTimerBase& timer) {
    std::snprintf(timer.m_text, kTimeTextSize, "0:00:000");
}

} // namespace

// ── NetTimerBase ────────────────────────────────────────────────────────────

/** NetTimerBase::NetTimerBase @ 0x8239BD98 | size: 0x64 */
NetTimerBase::NetTimerBase() {
    SetTextToZero(*this);
}

/** NetTimerBase::Reset @ 0x8239BE00 | size: 0x30 */
void NetTimerBase::Reset() {
    m_seconds = 0;
    m_fraction = 0.0f;
    m_formattedTime = 0.0f;
    SetTextToZero(*this);
}

// ── NetTimer ────────────────────────────────────────────────────────────────

/** NetTimer::NetTimer @ 0x8239BFC0 | size: 0x164 */
NetTimer::NetTimer()
    : m_frameStart(ReadTicks()),
      m_pFrameTime(new FrameTimeEstimate),
      m_pUnkFrameTime(new FrameTimeEstimate) {
    m_peer.m_hEvent = xam_CreateEvent(nullptr, 1, 1, nullptr);
    m_frameStart = ReadTicks();
    ReadFrameRate();
}

/** NetTimer::~NetTimer @ 0x8239C128 | size: 0xAC */
NetTimer::~NetTimer() {
    delete m_pFrameTime;
    delete m_pUnkFrameTime;
    sysIpcHandle_Close(m_peer.m_hEvent);
}

void NetTimer::ReadFrameRate() {
    const float frameRate = Field<float>(g_pShell, 0x208);
    m_frameLength = 1.0f / frameRate;
    m_frameRate = frameRate;
    m_unsleptFrameLength = m_frameLength;
    m_unsleptFrameRate = m_frameRate;
}

void NetTimer::StartFrame() {
    const auto ticks = static_cast<int64_t>(ReadTicks() - m_frameStart);
    m_frameStart = ReadTicks();
    m_frameLength = static_cast<float>(ticks) * kSecondsPerTick;
    m_frameRate = 1.0f / m_frameLength;
    Advance(m_frameLength);
    m_pFrameTime->Update(m_frameLength);

    m_unsleptFrameLength = m_frameLength - m_peer.m_sleptTime;
    m_unsleptFrameRate = 1.0f / m_unsleptFrameLength;
    m_pUnkFrameTime->Update(m_unsleptFrameLength);

    m_peer.m_frameRate = m_pUnkFrameTime->m_frameRate;
    m_peer.Update(m_frameLength);
}

/** NetTimer::Reset @ 0x8239C1D8 | size: 0x98 */
void NetTimer::Reset() {
    NetTimerBase::Reset();
    m_frameStart = ReadTicks();
    ReadFrameRate();
}

void NetTimer::Release() {
    if (m_referenceCount > 0) {
        --m_referenceCount;
        return;
    }
    nop_8240E6D0("NetTimer::Release() called with bad ref count %d", m_referenceCount);
    m_referenceCount = 0;
}

float NetTimer::SecondsSinceFrameStart() const {
    return static_cast<float>(static_cast<int64_t>(ReadTicks() - m_frameStart)) * kSecondsPerTick;
}

/** NetTimer::GetTime @ 0x8239C270 | size: 0x4C */
float NetTimer::GetTime() {
    return SecondsSinceFrameStart() + m_fraction + static_cast<float>(m_seconds);
}

/** NetTimer::GetClockTime @ 0x8239C2C0 | size: 0x58 */
netClockTime NetTimer::GetClockTime() {
    netClockTime time{m_seconds, m_fraction};
    time.Add(SecondsSinceFrameStart());
    return time;
}

// ── NetPeerTiming ───────────────────────────────────────────────────────────

/** NetPeerTiming::Reset @ 0x823CEB60 | size: 0x94 */
void NetPeerTiming::Reset() {
    m_isEnabled = false;
    sysThread_WaitTimeout(m_hEvent, kInfinite);
    m_framesAhead = 0;
    m_framesAheadFraction = 0.0f;
    m_lastDroppedFrame = kNoFrame;
    m_nextDroppedFrame = kNoFrame;
    m_frameRate = 60.0f;        // @ 0x825C4948
    m_otherFrameRate = 60.0f;
    m_sleptTime = 0.0f;
    m_sleepMs = 0;
    m_sleepMsFraction = 0.0f;
    m_sleepError = 0.0f;
    m_latency = 0.001f;
    sysIpcSetEvent(m_hEvent);
}

/** NetPeerTiming::Update @ 0x823CEBF8 | size: 0x1E4 */
void NetPeerTiming::Update(float frameLength) {
    constexpr int kManyFrames = 5;   // more than these are dropped one after another

    sysThread_WaitTimeout(m_hEvent, kInfinite);
    if (m_isEnabled) {
        const NetTuningData& tuning = *GetNetworkTuning();
        m_sleptTime = 0.0f;

        const float lead = m_frameRate - m_otherFrameRate;
        if (lead > tuning.m_frameRateStallThreshold) {
            m_framesAheadFraction += lead * frameLength;
            CarryFrames(m_framesAhead, m_framesAheadFraction);
        } else {
            m_framesAheadFraction = 0.0f;
            m_framesAhead = 0;
        }

        const float allowedFrames = tuning.m_latencyToStartFrameDrop;
        if (m_latency > allowedFrames) {
            const float excess = m_latency - g_cm_frameRate * allowedFrames;
            m_latencyFraction += excess * tuning.m_latencyToFrameDropFactor * g_cm_frameRate * frameLength;
            CarryFrames(m_latencyFrames, m_latencyFraction);
        } else {
            m_latencyFraction = 0.0f;
            m_latencyFrames = 0;
        }

        const int32_t frames = m_latencyFrames + m_framesAhead;
        if (frames <= 0) {
            m_lastDroppedFrame = kNoFrame;
            m_nextDroppedFrame = kNoFrame;
        } else if (m_nextDroppedFrame == kNoFrame) {
            const auto frame = static_cast<int32_t>(g_unk825CAEE0);
            const bool wait = frames <= kManyFrames && frame == m_lastDroppedFrame + 1;
            m_nextDroppedFrame = wait ? frame + 1 : frame;
        }
    }
    sysIpcSetEvent(m_hEvent);
}

/** NetPeerTiming::DropFrame @ 0x823CEDE0 | size: 0x150 */
void NetPeerTiming::DropFrame() {
    constexpr float kFrameTime = 1.0f / 60.0f;   // @ 0x825CAF0C
    constexpr int kShortestSleep = 2;

    sysThread_WaitTimeout(m_hEvent, kInfinite);
    if (m_isEnabled && m_nextDroppedFrame == static_cast<int32_t>(g_unk825CAEE0)) {
        m_lastDroppedFrame = m_nextDroppedFrame;
        m_nextDroppedFrame = kNoFrame;
        if (m_framesAhead > 0) {
            --m_framesAhead;
        } else if (m_latencyFrames != 0) {
            --m_latencyFrames;
        }

        const float sleep = kFrameTime * 1000.0f + m_sleepError + m_sleepMsFraction;
        m_sleepError = 0.0f;
        m_sleepMs = static_cast<int32_t>(sleep);
        m_sleepMsFraction = sleep - static_cast<float>(m_sleepMs);
        if (m_sleepMs < kShortestSleep) {
            m_sleepMs = kShortestSleep;
        }

        const uint64_t start = ReadTicks();
        pg_SleepYield(m_sleepMs);
        const auto ticks = static_cast<int64_t>(ReadTicks() - start);
        m_sleptTime = static_cast<float>(ticks) * kSecondsPerTick;
        m_sleepError += static_cast<float>(m_sleepMs) * 0.001f - m_sleptTime;   // seconds, unlike above
    }
    sysIpcSetEvent(m_hEvent);
}

// ── NetMatchTimer ───────────────────────────────────────────────────────────

/** NetMatchTimer::~NetMatchTimer @ 0x8239C360 | size: 0x70 */
NetMatchTimer::~NetMatchTimer() {
    if (m_pSource != nullptr) {
        m_pSource->Release();
    }
}

void NetMatchTimer::StartFrame() {
    if (m_isLocked || m_pSource == nullptr) {
        return;
    }
    Advance(m_pSource->m_frameLength);
    m_unk50 += m_pSource->m_frameLength;
}

/** NetMatchTimer::Reset @ 0x8239C3D0 | size: 0xA4 */
void NetMatchTimer::Reset() {
    NetTimerBase::Reset();
    m_unk50 = 0.0f;
    m_setTime = m_pSource->GetClockTime();
    m_isLocked = true;
    m_smallestDifference = 1000.0f;
}

/** NetMatchTimer::GetTime @ 0x8239C4E8 | size: 0x7C */
float NetMatchTimer::GetTime() {
    const float sinceFrameStart = m_pSource != nullptr ? m_pSource->SecondsSinceFrameStart() : 0.0f;
    return sinceFrameStart + m_fraction + static_cast<float>(m_seconds);
}

/** NetMatchTimer::GetClockTime @ 0x8239C568 | size: 0xA0 */
netClockTime NetMatchTimer::GetClockTime() {
    netClockTime time{m_seconds, m_fraction};
    if (m_pSource != nullptr) {
        time.Add(m_pSource->SecondsSinceFrameStart());
    }
    return time;
}

/** NetMatchTimer::SetTime @ 0x8239C478 | size: 0x6C */
void NetMatchTimer::SetTime(const netClockTime& time) {
    if (m_isLocked) {
        return;
    }
    m_seconds = time.m_seconds;
    m_fraction = time.m_fraction;
    m_setTime = m_pSource->GetClockTime();
}

} // namespace pongnet
