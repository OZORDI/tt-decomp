/**
 * pong_misc.cpp — Small game functions without a file of their own
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Several work on structures that are only partly known. Those are declared
 * here with just the fields used, laid out as in the original (32-bit
 * pointers); see each function for what has been established.
 */

#include "game/match/render_thread.hpp"
#include "game/pong_draw_bucket.hpp"
#include "pong_misc.hpp"

#include <cstring>

extern void rage_debugLog(const char* fmt, ...);                      // @ 0x8240E6D0 - does nothing in the shipped game
extern "C" void rage_free(void* ptr);                                            // @ 0x820C00C0

// Kernel wrappers. Handles are thread, event and semaphore handles.
extern "C" {
// sysThread_WaitTimeout and sysIpcReleaseSema: see render_thread.hpp
uint32_t sysIpcThread_Suspend(void* threadHandle) __asm__("_SuspendThread");                         // @ 0x8242B850
void sysIpcHandle_Close(void* handle) __asm__("_sysIpcHandle_Close");                          // @ 0x82566F10
void* OpenThread(uint32_t access, int32_t inherit, int32_t threadId);         // @ 0x8242B760 - opens a thread
void sysIpcSetEvent(void* event) __asm__("_sysIpcSetEvent");                                   // @ 0x82566C40 (was pg_6C40_g) - sets an event
void sysIpcResetEvent(void* event) __asm__("_sysIpcResetEvent");                               // @ 0x82566ED8 (was pg_6ED8_g) - clears an event
}

static const uint32_t kWaitForever = 0xFFFFFFFF;

// ─────────────────────────────────────────────────────────────────────────────
// Worker threads
// ─────────────────────────────────────────────────────────────────────────────

namespace {

struct ThreadChannel {
    uint8_t m_bThreadRunning;                // +0x00
    uint8_t m_unk01;                         // +0x01
    uint8_t m_pad02;                         // +0x02
    uint8_t m_unk03;                         // +0x03
    uint8_t m_pad04;                         // +0x04
    uint8_t m_unk05;                         // +0x05  set to 1 here
    uint8_t m_pad06[26];                     // +0x06
    int32_t m_threadId;                      // +0x20
    void* m_hThreadSemaphore;                // +0x24
    uint8_t m_pad28[4];                      // +0x28
    void* m_hIdleObject;                     // +0x2C
    void* m_hLock;                           // +0x30  semaphore held throughout
};

}  // namespace

/**
 * pg_8058 @ 0x822E8058 | size: 0xF0
 *
 * Under the channel's lock: if neither flag at +0x01 and +0x03 is set, waits
 * for the channel to go idle, then suspends its thread if one is running.
 */
void pg_8058(void* channelContext) {
    ThreadChannel* const channel = static_cast<ThreadChannel*>(channelContext);

    sysThread_WaitTimeout(channel->m_hLock, kWaitForever);
    if (channel->m_unk01 == 0 && channel->m_unk03 == 0) {
        sysThread_WaitTimeout(channel->m_hIdleObject, kWaitForever);
        channel->m_unk05 = 1;

        if (channel->m_bThreadRunning != 0 && channel->m_unk01 == 0 && channel->m_threadId != -1) {
            sysThread_WaitTimeout(channel->m_hThreadSemaphore, kWaitForever);
            void* const thread = OpenThread(0x001F03FF, 0, channel->m_threadId);
            if (thread != nullptr) {
                sysIpcThread_Suspend(thread);
                sysIpcHandle_Close(thread);
            }
            sysIpcReleaseSema(channel->m_hThreadSemaphore, 1, nullptr);
            channel->m_bThreadRunning = 0;
        }
    }
    sysIpcReleaseSema(channel->m_hLock, 1, nullptr);
}

namespace {

struct AsyncReader {
    uint8_t m_pad00[28];                     // +0x00
    uint32_t m_unk1C;                        // +0x1C
    uint32_t m_unk20;                        // +0x20
    uint32_t m_unk24;                        // +0x24
    uint32_t m_unk28;                        // +0x28
    int32_t m_state;                         // +0x2C  0 = reset, 1 = read pending
    void* m_hReadDone;                       // +0x30
    void* m_hFile;                           // +0x34
};

}  // namespace

// @ 0x82373368 - told about the state change; its arguments are not understood
extern "C" void xam_3368_g(void* self, void* owner, int32_t arg2, int32_t arg3) __asm__("_xam_3368_g");

/**
 * pg_6708_g @ 0x82426708 | size: 0xB8
 *
 * Resets a reader: waits up to five seconds for a pending read, closes its
 * handle and clears its counters.
 */
void pg_6708_g(void* resetContext) {
    AsyncReader* const reader = static_cast<AsyncReader*>(resetContext);

    if (reader->m_state == 1) {
        rage_debugLog("Reset() called while read is pending");
        sysThread_WaitTimeout(reader->m_hReadDone, 5000);
    }
    if (reader->m_hFile != nullptr) {
        sysIpcHandle_Close(reader->m_hFile);
        reader->m_hFile = nullptr;
    }

    reader->m_unk24 = 0;
    reader->m_unk20 = 0;
    reader->m_unk28 = 0;
    reader->m_unk1C = 0;
    if (reader->m_state != 0) {
        reader->m_state = 0;
        xam_3368_g(reader, reader, 0, 0);
    }
}

extern "C" void* g_binkVideoPlayer;                                   // @ 0x825EB988 - in fact the graphics device
extern void* g_pDrawBucketManager;
extern void* lbl_82606600;                                            // event handle
extern uint8_t lbl_825C40FF;

/**
 * pg_0708_g @ 0x822C0708 | size: 0xD8
 *
 * Hands the graphics device over to the waiting render thread, gives it its job,
 * wakes it and waits for it to report that it started.
 */
void pg_0708_g(void* requestContext, const void* params, uint8_t flag) {
    renderThread* const starter = static_cast<renderThread*>(requestContext);

    if (starter->m_bRunning) {
        rage_debugLog("attempting to start thread when it is already running");
        return;
    }

    static_cast<pongDrawBucketManager*>(g_pDrawBucketManager)->Clear(true);
    sysIpcResetEvent(lbl_82606600);
    grcDevice_ReleaseThreadOwnership(g_binkVideoPlayer);

    starter->m_job = *static_cast<const renderThreadJob*>(params);
    starter->m_unk07 = flag;
    sysIpcSetEvent(starter->m_hEvent1C);
    sysIpcSetEvent(starter->m_hEvent14);
    sysThread_WaitTimeout(starter->m_hStarted, kWaitForever);
    if (starter->m_unk07 != 0) {
        sysIpcSetEvent(starter->m_hEvent14);
    }

    starter->m_bRunning = true;
    lbl_825C40FF = 1;
}
