/**
 * aud_driver.cpp — command interface of the software mixer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_driver.hpp"

#include <cstring>

#include "platform/host_address.h"
#include "xact2_system.hpp"

extern "C" uint32_t* g_sda_base;  // thread-local storage block (r13)
extern "C" void rage_DebugLog(const char* format, ...);  // @ 0x8240E6D0, empty in this build

namespace rage {

audDriverStatus* g_audDriverStatus = nullptr;
int32_t          g_audNumStreams = 0;
audVoiceRef*     g_audStreamRefs = nullptr;
int32_t          g_audNumSfx = 0;
audVoiceRef*     g_audSfxRefs = nullptr;
bool             g_audDriverStarted = false;
audDriverSettings g_audDriverSettings;

int32_t     g_audDriverNumBlocks = 0;
const char* g_audDriverSettingsName = nullptr;
static audHeap* s_pDriverHeap = nullptr;  // @ 0x82606440

static constexpr int32_t kCommandBufferWords = 1024;
static constexpr int32_t kNumStreams = 16;
static constexpr int32_t kNumSfx = 240;
static constexpr uint32_t kSilence = static_cast<uint32_t>(-5000);

// Two buffers and two status blocks: a flush switches to the other pair.
static uint32_t        s_aCommandBuffers[2][kCommandBufferWords];                // @ 0x825EBD30
static audDriverStatus s_aStatusBlocks[2];                                       // @ 0x825EDD40
static uint32_t        s_currentBuffer = 0;                                      // @ 0x825EDD34
static uint32_t*       s_pCommands = s_aCommandBuffers[0];                       // @ 0x825EBD2C
static uint32_t        s_numCommandWords = 0;                                    // @ 0x825EE220

/** The heap that new and delete use in this thread, as a 32-bit address in the thread-local block. */
static uint32_t& CurrentHeap() {
    return static_cast<uint32_t*>(HostPointer(g_sda_base[0]))[1];
}

// ── Commands ─────────────────────────────────────────────────────────────────────────────────────────────────────────

/** audDriver_Send @ 0x821AAEE8 | size: 0x70 */
void audDriver_Send(uint8_t commandClass, uint16_t commandId, const uint32_t* pParams, uint8_t numParams) {
    const audCommandHeader header = {commandClass, static_cast<uint8_t>(numParams + 1), commandId};
    std::memcpy(&s_pCommands[s_numCommandWords++], &header, sizeof(header));
    for (uint8_t i = 0; i < numParams; ++i) {
        s_pCommands[s_numCommandWords++] = pParams[i];
    }
}

/** audDriver_EnableEffect @ 0x821AAF58 | size: 0x54 */
void audDriver_EnableEffect(uint32_t effect, bool enable) {
    const uint32_t aParams[] = {effect, enable};
    audDriver_Send(kAudCommandSystem, kAudSystemEnableEffect, aParams, 2);
}

/** audDriver_SetEffectLevels @ 0x821AAFB0 | size: 0x6C */
void audDriver_SetEffectLevels(uint32_t effect, float level, float reverbLevel) {
    const uint32_t aParams[] = {effect, audLevelToDriver(level), audLevelToDriver(reverbLevel)};
    audDriver_Send(kAudCommandSystem, kAudSystemSetEffectLevels, aParams, 3);
}

// Sends a system command with one parameter.
static void SendSystem(uint16_t commandId, uint32_t value) {
    audDriver_Send(kAudCommandSystem, commandId, &value, 1);
}

// ── Life cycle ───────────────────────────────────────────────────────────────────────────────────────────────────────

/**
 * audDriver_Init @ 0x821AA750 | size: 0x14C
 *
 * The caller (0x82160048) passes 240 and 16, but the compiler propagated them into this function.
 */
void audDriver_Init() {
    g_audDriverStarted = false;
    s_currentBuffer = 0;
    s_numCommandWords = 0;
    s_pCommands = s_aCommandBuffers[0];

    for (audDriverStatus& status : s_aStatusBlocks) {
        status.m_result = -1;
        status.m_error = kAudDriverStopped;
        std::memset(status.m_aSfxStates, kAudSfxIdle, sizeof(status.m_aSfxStates));
        std::memset(status.m_aStreamStates, kAudStreamIdle, sizeof(status.m_aStreamStates));
    }

    g_audDriverSettings = {};
    g_audStreamRefs = new audVoiceRef[kNumStreams];
    g_audNumStreams = kNumStreams;
    g_audNumSfx = kNumSfx;
    g_audSfxRefs = new audVoiceRef[kNumSfx];
}

/**
 * audDriver_Start @ 0x821AA8A0 | size: 0x138
 *
 * The parameters are only used by the first call. pSampleHeap holds the banks and may be null for the current heap;
 * pDriverHeap becomes the current heap while the driver runs, unless it is null.
 */
void audDriver_Start(int32_t packetSize, const char* pSettingsName, audHeap* pSampleHeap, audHeap* pDriverHeap) {
    static bool s_isFirstCall = true;  // @ 0x825D72A1
    if (s_isFirstCall) {
        s_isFirstCall = false;
        s_pDriverHeap = pDriverHeap;
        g_audDriverSettings = {true, false, true, true, 1};
        g_audDriverNumBlocks = packetSize / 2048;
        g_audDriverSettingsName = pSettingsName;
        g_pAudSampleHeap = pSampleHeap != nullptr
                               ? pSampleHeap
                               : static_cast<audHeap*>(HostPointer(CurrentHeap()));
        g_xact2IsInitialized = false;
    }

    SendSystem(kAudSystemInit, 0);
    audDriver_Flush(true);
    if (g_audDriverStatus->m_result == 1) {
        s_aStatusBlocks[1].m_result = 1;
        s_aStatusBlocks[1].m_error = kAudDriverStarted;
        g_audDriverStarted = true;
    }
}

/** audDriver_Shutdown, inlined in 0x821600F8 — waits until the mixer reports that it has stopped. */
void audDriver_Shutdown() {
    audDriver_StopAll();
    SendSystem(kAudSystemShutdown, 0);
    do {
        audDriver_Flush(true);
    } while (g_audDriverStatus->m_error != kAudDriverStopped);

    delete[] g_audStreamRefs;
    delete[] g_audSfxRefs;
    g_audDriverStarted = false;
}

/** audDriver_Reset @ 0x821AA9D8 | size: 0x168 — sets the global levels and marks every sound and stream idle. */
void audDriver_Reset() {
    if (!g_audDriverStarted) {
        return;
    }

    SendSystem(0x100C, 0);
    SendSystem(0x1010, 0);
    SendSystem(kAudSystemSetReverbPreset, 0);
    SendSystem(kAudSystemSetReverbVolume, kSilence);
    audDriver_Flush(false);
    audDriver_UpdateVoiceStates();

    for (int32_t i = 0; i < g_audNumStreams; ++i) {
        g_audStreamRefs[i].m_state = kAudStreamIdle;
        g_audStreamRefs[i].m_handle = i;
    }
    for (int32_t i = 0; i < g_audNumSfx; ++i) {
        g_audSfxRefs[i].m_state = kAudSfxIdle;
        g_audSfxRefs[i].m_handle = i;
    }
}

/** audDriver_StopAll @ 0x821AAB40 | size: 0x1D4 — silences the mixer and stops every stream and sound. */
void audDriver_StopAll() {
    if (!g_audDriverStarted) {
        return;
    }

    SendSystem(0x100C, kSilence);
    SendSystem(kAudSystemSetReverbVolume, kSilence);
    SendSystem(kAudSystemSetReverbPreset, 0);
    audDriver_Flush(false);
    audDriver_UpdateVoiceStates();

    for (int32_t i = 0; i < g_audNumStreams; ++i) {
        audDriver_Send(kAudCommandStream, kAudStreamStop, &g_audStreamRefs[i].m_handle, 1);
    }
    for (int32_t i = 0; i < g_audNumSfx; ++i) {
        audDriver_Send(kAudCommandSfx, kAudSfxStop, &g_audSfxRefs[i].m_handle, 1);
        if (g_audDriverStarted) {
            audDriver_Flush(false);
            audDriver_UpdateVoiceStates();
        }
    }
    if (g_audDriverStarted) {
        audDriver_Flush(false);
        audDriver_UpdateVoiceStates();
    }
}

/**
 * audDriver_Flush @ 0x821AAD18 | size: 0xD0
 *
 * Runs the pending commands and starts an empty buffer. keepBuffer stays on the current pair instead of switching.
 */
void audDriver_Flush(bool keepBuffer) {
    const uint32_t previousHeap = CurrentHeap();
    s_pCommands[s_numCommandWords++] = 0;
    if (s_pDriverHeap != nullptr) {
        CurrentHeap() = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(s_pDriverHeap));
    }
    xact2Execute(s_pCommands, s_numCommandWords, &s_aStatusBlocks[s_currentBuffer], keepBuffer);
    if (s_pDriverHeap != nullptr) {
        CurrentHeap() = previousHeap;
    }

    if (!keepBuffer) {
        s_currentBuffer ^= 1;
    }
    g_audDriverStatus = &s_aStatusBlocks[s_currentBuffer];
    s_pCommands = s_aCommandBuffers[s_currentBuffer];
    s_numCommandWords = 0;
}

/**
 * audDriver_UpdateVoiceStates @ 0x821AADE8 | size: 0xFC
 *
 * Copies the reported states to the voices. A voice with a request that was only just flushed is marked as submitted
 * instead, because the status block may be older than the request.
 */
void audDriver_UpdateVoiceStates() {
    const audDriverStatus& status = *g_audDriverStatus;
    if (status.m_result != 1) {
        if (status.m_result == -1) {
            if (status.m_error == kAudDriverStopped) {
                rage_DebugLog("audio: Driver Stopped");
            } else {
                rage_DebugLog("audio: Error: Something broke in the audio system.\nSystemError = %d\n", status.m_error);
            }
        }
        return;
    }
    for (int32_t i = 0; i < g_audNumSfx; ++i) {
        int32_t& state = g_audSfxRefs[i].m_state;
        state = state == kAudSfxRequested ? static_cast<int32_t>(kAudSfxSubmitted) : status.m_aSfxStates[i];
    }
    for (int32_t i = 0; i < g_audNumStreams; ++i) {
        int32_t& state = g_audStreamRefs[i].m_state;
        state = state == kAudStreamRequested ? static_cast<int32_t>(kAudStreamSubmitted) : status.m_aStreamStates[i];
    }
}

// ── Sounds and streams ───────────────────────────────────────────────────────────────────────────────────────────────

static void WarnIfPlaying(const audVoiceRef& ref) {
    switch (ref.m_state) {
        case kAudStreamSubmitted:
        case 6:
        case 12:
        case 13:
        case kAudStreamRequested:
        case 16:
            rage_DebugLog("audStream: already playing or paused, this is bad but I'll do it anyway");
            break;
        default:
            break;
    }
}

/**
 * audStream_PlayFile @ 0x821AB020 | size: 0x124
 *
 * The unnamed parameter is always 5, and that is also what the command holds. The name follows the parameters; the last
 * word is padded with whatever the caller's stack holds, here with zeros.
 */
void audStream_PlayFile(audVoiceRef* pRef, const char* pName, float volume, int32_t, bool is3d) {
    WarnIfPlaying(*pRef);
    const size_t length = std::strlen(pName);
    uint32_t aParams[4 + 64] = {pRef->m_handle, audLevelToDriver(volume), 5, is3d};
    std::memcpy(&aParams[4], pName, length + 1);
    audDriver_Send(kAudCommandStream, kAudStreamPlayFile, aParams, static_cast<uint8_t>(length / 4 + 5));
    pRef->m_state = kAudStreamRequested;
}

// Sends the "play a bank entry" command of a class.
static void SendPlay(uint8_t commandClass, uint16_t commandId, const audVoiceRef* pRef, int32_t bank, int32_t sound,
                     float volume, float reverbVolume,
                     float effectVolume, float pitch, bool is3d, uint32_t unk, bool useGlobalEffects) {
    const uint32_t aParams[] = {
        pRef->m_handle,
        static_cast<uint32_t>(bank),
        static_cast<uint32_t>(sound),
        audLevelToDriver(volume),
        audLevelToDriver(reverbVolume),
        audLevelToDriver(effectVolume),
        audOctavesToCents(pitch),
        is3d,
        unk,
        useGlobalEffects,
    };
    audDriver_Send(commandClass, commandId, aParams, 10);
}

/** audStream_Play @ 0x821AB148 | size: 0x14C */
void audStream_Play(audVoiceRef* pRef, int32_t bank, int32_t sound, float volume, float reverbVolume,
                    float effectVolume, float pitch, bool is3d, uint32_t unk, bool useGlobalEffects) {
    WarnIfPlaying(*pRef);
    SendPlay(kAudCommandStream, kAudStreamPlay, pRef, bank, sound, volume, reverbVolume, effectVolume, pitch, is3d, unk,
             useGlobalEffects);
    pRef->m_state = kAudStreamRequested;
}

/** audSfx_Play @ 0x821AB328 | size: 0x108 — does nothing unless the bank is loaded. */
void audSfx_Play(audVoiceRef* pRef, int32_t bank, int32_t sound, float volume, float reverbVolume,
                 float effectVolume, float pitch, bool is3d, uint32_t unk, bool useGlobalEffects) {
    if (g_audDriverStatus->m_aBankStates[bank] == kAudBankLoaded) {
        SendPlay(kAudCommandSfx, kAudSfxPlay, pRef, bank, sound, volume, reverbVolume, effectVolume, pitch, is3d, unk,
                 useGlobalEffects);
        pRef->m_state = kAudSfxRequested;
    }
}

static void SendPosition(uint8_t commandClass, uint16_t commandId, const audVoiceRef* pRef, float x, float y, float z,
                         bool isRelative) {
    const uint32_t aParams[] = {pRef->m_handle, audToThousandths(x), audToThousandths(y), audToThousandths(z),
                                isRelative};
    audDriver_Send(commandClass, commandId, aParams, 5);
}

/** audStream_SetPosition @ 0x821AB298 | size: 0x90 */
void audStream_SetPosition(const audVoiceRef* pRef, float x, float y, float z, bool isRelative) {
    SendPosition(kAudCommandStream, kAudStreamSetPosition, pRef, x, y, z, isRelative);
}

/** audSfx_SetPosition @ 0x821AB430 | size: 0x90 */
void audSfx_SetPosition(const audVoiceRef* pRef, float x, float y, float z, bool isRelative) {
    SendPosition(kAudCommandSfx, kAudSfxSetPosition, pRef, x, y, z, isRelative);
}

}  // namespace rage
