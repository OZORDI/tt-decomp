/**
 * ph_xaudio_effect_support.cpp — XAudio library functions called by the game's effects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "ph_audio_lock.hpp"
#include "../game/audio/pong_audio_effects.hpp"

extern "C" {
void RtlEnterCriticalSection(void* criticalSection);
void RtlLeaveCriticalSection(void* criticalSection);
uint32_t RtlTryEnterCriticalSection(void* criticalSection);

extern uint32_t g_audioCriticalSection[8];  // @ 0x825B2320  vtable, then the critical section
}

/**
 * xaudLock @ 0x82465B78 | size: 0x1C8
 *
 * Takes or releases one of the two locks of the audio library. The try requests
 * fail with 0x80004004 when another thread holds the lock.
 */
int32_t xaudLock(uint32_t request) {
    constexpr int32_t kBusy = static_cast<int32_t>(0x80004004);
    constexpr int32_t kBadRequest = static_cast<int32_t>(0x80070057);

    switch (request) {
    case kAudLockSpinEnter:
        g_audioLock.Lock();
        return 0;
    case kAudLockSpinTry:
        return g_audioLock.TryLock() ? 0 : kBusy;
    case kAudLockSpinLeave:
        g_audioLock.Unlock();
        return 0;
    case kAudLockCriticalEnter:
        RtlEnterCriticalSection(&g_audioCriticalSection[1]);
        return 0;
    case kAudLockCriticalTry:
        return RtlTryEnterCriticalSection(&g_audioCriticalSection[1]) != 0 ? 0 : kBusy;
    case kAudLockCriticalLeave:
        RtlLeaveCriticalSection(&g_audioCriticalSection[1]);
        return 0;
    default:
        return kBadRequest;
    }
}

/** Part of an XAudio frame buffer; the block description starts at +0xC */
struct xaudFrameBuffer {
    uint32_t       m_unk00[3];
    audEffectBlock m_block;
};

/** xaudGetEffectBlock @ 0x82465DA8 | size: 0x34 */
int32_t xaudGetEffectBlock(const void* frameBuffer, audEffectBlock* block) {
    *block = static_cast<const xaudFrameBuffer*>(frameBuffer)->m_block;
    return 0;
}
