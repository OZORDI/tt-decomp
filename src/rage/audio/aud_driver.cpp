/**
 * aud_driver.cpp — command interface of the software mixer
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "aud_driver.hpp"

#include <cstring>

/**
 * Entry point of the mixer @ 0x821AB4C0 | size: 0x1E8 — runs the commands and fills in the status block. Not decompiled.
 */
extern "C" void aud_B4C0(const uint32_t* pCommands, int32_t numWords, rage::audDriverStatus* pStatus, bool keepBuffer);

namespace rage {

audDriverStatus* g_audDriverStatus = nullptr;
int32_t          g_audNumStreams = 0;
audVoiceRef*     g_audStreamRefs = nullptr;
int32_t          g_audNumSfx = 0;
audVoiceRef*     g_audSfxRefs = nullptr;
bool             g_audDriverStarted = false;
audDriverSettings g_audDriverSettings;

// Parameters of audDriver_Start, read by the mixer.
int32_t g_audDriverNumBlocks = 0;      // @ 0x82606448  bufferSize / 2048
int32_t g_audDriverUnk50 = 0;          // @ 0x82606450
void*   g_audDriverUnkHeap = nullptr;  // @ 0x82606460
void*   g_audDriverHeap = nullptr;     // @ 0x82606440

static constexpr int32_t kCommandBufferWords = 1024;
static constexpr int32_t kNumStreams = 16;
static constexpr int32_t kNumSfx = 240;
static constexpr int16_t kErrorStarted = 23;
static constexpr int16_t kErrorNotStarted = 24;
static constexpr uint32_t kSilence = static_cast<uint32_t>(-5000);

// Two buffers and two status blocks: a flush switches to the other pair.
static uint32_t        s_aCommandBuffers[2][kCommandBufferWords];                // @ 0x825EBD30
static audDriverStatus s_aStatusBlocks[2];                                       // @ 0x825EDD40
static uint32_t        s_currentBuffer = 0;                                      // @ 0x825EDD34
static uint32_t*       s_pCommands = s_aCommandBuffers[0];                       // @ 0x825EBD2C
static uint32_t        s_numCommandWords = 0;                                    // @ 0x825EE220

struct CommandHeader {
    uint8_t  m_class;
    uint8_t  m_numWords;  // parameters + 1
    uint16_t m_id;
};

// ── Commands ─────────────────────────────────────────────────────────────────────────────────────────────────────────

/** audDriver_Send @ 0x821AAEE8 | size: 0x70 */
void audDriver_Send(uint8_t commandClass, uint16_t commandId, const uint32_t* pParams, uint8_t numParams) {
    const CommandHeader header = {commandClass, static_cast<uint8_t>(numParams + 1), commandId};
    std::memcpy(&s_pCommands[s_numCommandWords++], &header, sizeof(header));
    for (uint8_t i = 0; i < numParams; ++i) {
        s_pCommands[s_numCommandWords++] = pParams[i];
    }
}

/** audDriver_SendFlag @ 0x821AAF58 | size: 0x54 */
void audDriver_SendFlag(uint32_t id, bool flag) {
    const uint32_t aParams[] = {id, flag};
    audDriver_Send(kAudCommandSystem, 0x101C, aParams, 2);
}

/** audDriver_SendLevels @ 0x821AAFB0 | size: 0x6C */
void audDriver_SendLevels(uint32_t id, float level1, float level2) {
    const uint32_t aParams[] = {id, audLevelToDriver(level1), audLevelToDriver(level2)};
    audDriver_Send(kAudCommandSystem, 0x101D, aParams, 3);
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
        status.m_error = kErrorNotStarted;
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
 * The parameters are only used by the first call. The purpose of unk and pUnkHeap is not known; when pUnkHeap is null
 * the original stores the calling thread's current heap instead, which is left out here.
 */
void audDriver_Start(int32_t bufferSize, int32_t unk, void* pUnkHeap, void* pHeap) {
    static bool s_isFirstCall = true;  // @ 0x825D72A1
    if (s_isFirstCall) {
        s_isFirstCall = false;
        g_audDriverHeap = pHeap;
        g_audDriverSettings = {true, false, true, true, 1};
        g_audDriverNumBlocks = bufferSize / 2048;
        g_audDriverUnk50 = unk;
        g_audDriverUnkHeap = pUnkHeap;
    }

    SendSystem(0x1000, 0);
    audDriver_Flush(true);
    if (g_audDriverStatus->m_result == 1) {
        s_aStatusBlocks[1].m_result = 1;
        s_aStatusBlocks[1].m_error = kErrorStarted;
        g_audDriverStarted = true;
    }
}

/** audDriver_Shutdown, inlined in 0x821600F8 — waits until the mixer reports that it has stopped. */
void audDriver_Shutdown() {
    audDriver_StopAll();
    SendSystem(0x1001, 0);
    do {
        audDriver_Flush(true);
    } while (g_audDriverStatus->m_error != kErrorNotStarted);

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
    SendSystem(0x100E, 0);
    SendSystem(0x100D, kSilence);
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
    SendSystem(0x100D, kSilence);
    SendSystem(0x100E, 0);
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
 * The original also makes the mixer's heap (0x82606440) the current one during the call, when it has one.
 */
void audDriver_Flush(bool keepBuffer) {
    s_pCommands[s_numCommandWords++] = 0;
    aud_B4C0(s_pCommands, s_numCommandWords, &s_aStatusBlocks[s_currentBuffer], keepBuffer);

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
 * instead, because the status block may be older than the request. The original logs a message when m_result is -1.
 */
void audDriver_UpdateVoiceStates() {
    const audDriverStatus& status = *g_audDriverStatus;
    if (status.m_result != 1) {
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

/**
 * audStream_PlayFile @ 0x821AB020 | size: 0x124
 *
 * The third parameter is always 5. The name follows the parameters; the last word is padded with whatever the caller's
 * stack holds, here with zeros. The original logs a message when the stream is already playing, but goes on.
 */
void audStream_PlayFile(audVoiceRef* pRef, const char* pName, float volume, bool is3d) {
    const size_t length = std::strlen(pName);
    uint32_t aParams[4 + 64] = {pRef->m_handle, audLevelToDriver(volume), 5, is3d};
    std::memcpy(&aParams[4], pName, length + 1);
    audDriver_Send(kAudCommandStream, kAudStreamPlayFile, aParams, static_cast<uint8_t>(length / 4 + 5));
    pRef->m_state = kAudStreamRequested;
}

// Sends the "play a bank entry" command of a class.
static void SendPlay(uint8_t commandClass, uint16_t commandId, const audVoiceRef* pRef, int32_t bank, int32_t sound,
                     const audPlayParams& params) {
    const uint32_t aParams[] = {
        pRef->m_handle,
        static_cast<uint32_t>(bank),
        static_cast<uint32_t>(sound),
        audLevelToDriver(params.m_volume),
        audLevelToDriver(params.m_reverbVolume),
        audLevelToDriver(params.m_effectVolume),
        audOctavesToCents(params.m_pitch),
        params.m_is3d,
        params.m_unk,
        params.m_useGlobalEffects,
    };
    audDriver_Send(commandClass, commandId, aParams, 10);
}

/** audStream_Play @ 0x821AB148 | size: 0x14C — the original logs a message when it is already playing, but goes on. */
void audStream_Play(audVoiceRef* pRef, int32_t bank, int32_t sound, const audPlayParams& params) {
    SendPlay(kAudCommandStream, kAudStreamPlay, pRef, bank, sound, params);
    pRef->m_state = kAudStreamRequested;
}

/** audSfx_Play @ 0x821AB328 | size: 0x108 — does nothing unless the bank is loaded. */
void audSfx_Play(audVoiceRef* pRef, int32_t bank, int32_t sound, const audPlayParams& params) {
    if (g_audDriverStatus->m_aBankStates[bank] == kAudBankLoaded) {
        SendPlay(kAudCommandSfx, kAudSfxPlay, pRef, bank, sound, params);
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
