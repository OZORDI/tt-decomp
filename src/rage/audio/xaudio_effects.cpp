/**
 * xaudio_effects.cpp — XAudio library functions for effects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "xaudio_lock.hpp"
#include "xaudio_api.hpp"
#include "../../game/audio/pong_audio_effects.hpp"
#include "../../physics/ph_field_access.hpp"

alignas(16) xaudCriticalSection g_audioCriticalSection = {.m_pVtable = 0x82003DC4};  // @ 0x825B2320

alignas(16) xaudSpinLock g_audioLock = {};  // @ 0x825E7870

extern "C" {
void RtlEnterCriticalSection(void* criticalSection);
void RtlLeaveCriticalSection(void* criticalSection);
uint32_t RtlTryEnterCriticalSection(void* criticalSection);

}

static constexpr int32_t kErrorOutOfMemory = static_cast<int32_t>(0x8007000E);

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
        RtlEnterCriticalSection(g_audioCriticalSection.m_section);
        return 0;
    case kAudLockCriticalTry:
        return RtlTryEnterCriticalSection(g_audioCriticalSection.m_section) != 0 ? 0 : kBusy;
    case kAudLockCriticalLeave:
        RtlLeaveCriticalSection(g_audioCriticalSection.m_section);
        return 0;
    default:
        return kBadRequest;
    }
}

/** Part of an XAudio frame buffer; the block description starts at +0xC */
struct xaudFrameBuffer {
    uint32_t       m_reservedAtStart[3];
    audEffectBlock m_block;
};

/** xaudGetEffectBlock @ 0x82465DA8 | size: 0x34 */
int32_t xaudGetEffectBlock(const void* frameBuffer, audEffectBlock* block) {
    *block = static_cast<const xaudFrameBuffer*>(frameBuffer)->m_block;
    return 0;
}

/**
 * xaudEffect1_GetSize @ 0x82465938 | size: 0x48
 *
 * Reports the storage size for an object with N 12-byte entries and a 28-byte
 * header, where N is the larger of the byte at +8 and the count the pointer at
 * +0xC refers to.
 */
int32_t xaudEffect1_GetSize(const audEffectFormat* object, uint32_t* outSize) {
    uint8_t entryCount = FieldAt<uint8_t>(object, 8);
    if (const uint8_t* otherCount = static_cast<const uint8_t*>(PointerAt(object, 0xC))) {
        if (entryCount <= *otherCount) {
            entryCount = *otherCount;
        }
    }

    *outSize = entryCount * 12u + 28u;
    return 0;
}

/**
 * xaudEffect1_Create @ 0x82465980 | size: 0xD4
 *
 * Creates an instance of the class with vtable 0x82005918: allocates 28 bytes
 * from `allocator` (slot 5), constructs the object and runs its initializer
 * (slot 13). On failure the object is released through its second interface.
 */
int32_t xaudEffect1_Create(const audEffectFormat* params, audEffectAllocator* allocator, IXAudioEffect** outObject) {
    typedef void* (*AllocateMethod)(void*, uint32_t);
    void* object = VirtualSlot<AllocateMethod>(allocator, 5)(allocator, 28);
    if (object == nullptr) {
        return kErrorOutOfMemory;
    }

    void* interface4 = SubObject(object, 4);
    FieldAt<uint32_t>(object, 0x0) = 0x82005918;
    FieldAt<uint32_t>(object, 0x4) = 0x820058FC;
    FieldAt<uint32_t>(object, 0x8) = 1; // reference count
    FieldAt<uint32_t>(object, 0xC) = FieldAt<uint32_t>(params, 4);

    typedef int32_t (*InitializeMethod)(void*, const audEffectFormat*, audEffectAllocator*);
    const int32_t result = VirtualSlot<InitializeMethod>(object, 13)(object, params, allocator);
    if (result >= 0) {
        *outObject = static_cast<IXAudioEffect*>(object);
        return result;
    }

    typedef void (*ReleaseMethod)(void*);
    VirtualSlot<ReleaseMethod>(interface4, 3)(interface4);
    return result;
}
