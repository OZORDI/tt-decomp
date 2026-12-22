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
    m_unk9C = m_frameLength;
    m_unkA0 = m_frameRate;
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

// ── NetMatchTimer ───────────────────────────────────────────────────────────

/** NetMatchTimer::~NetMatchTimer @ 0x8239C360 | size: 0x70 */
NetMatchTimer::~NetMatchTimer() {
    if (m_pSource != nullptr) {
        m_pSource->Release();
    }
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
