/**
 * xact2_bank.cpp — loading of wave banks and sound banks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "xact2_bank.hpp"

#include <cstddef>

extern "C" void rage_DebugLog(const char* format, ...);                       // @ 0x8240E6D0, empty in this build
extern "C" char* rage_snprintf(char* text, std::size_t size, const char* format, ...);  // @ 0x820C0B40
extern "C" void SetLastError(uint32_t error);                                 // @ 0x8242C388

using pgStreamerCallback = void (*)(rage::xactOverlapped* context, void* buffer, uint32_t offset, uint32_t size);

/** Opens a file for asynchronous reads and stores its size. Returns -1 when there is no such file. @ 0x820F8520 */
int32_t pgStreamer_Open(const char* name, uint32_t* size, bool flag);
/** Queues a read. The callback runs when it is done. @ 0x820F8318 */
uint32_t pgStreamer_Read(int32_t file, void* buffer, uint32_t offset, uint32_t size, pgStreamerCallback callback,
                         rage::xactOverlapped* context);
void pgStreamer_Close(int32_t file);  // @ 0x820F88F8

namespace rage {

uint32_t          g_audSampleMemoryUsed = 0;
audHeap*          g_pAudSampleHeap = nullptr;
xact2StreamBuffer g_aXact2StreamBuffers[kXact2NumStreamBuffers];
xact2Bank         g_aXact2Banks[kXact2NumBanks];

static constexpr uint32_t kSoundBankMagic = 0x4B424453;  // "KBDS": the big-endian form of the file
static constexpr int32_t  kPacketGranularity = 16;
static constexpr int32_t  kSectorSize = 2048;
static constexpr uint32_t kErrorIoIncomplete = 996;

// ── Memory ───────────────────────────────────────────────────────────────────────────────────────────────────────────

/**
 * audSampleAlloc @ 0x821ACEB0 | size: 0xB8
 *
 * Returns an aligned address and stores the one to free. With kNoAlignment nothing is stored.
 */
void* audSampleAlloc(int32_t size, int32_t alignment, void** ppMemory) {
    void* pMemory;
    void* pAligned;
    if (alignment != kNoAlignment) {
        pMemory = g_pAudSampleHeap->Allocate(size + alignment, 16);
        *ppMemory = pMemory;
        pAligned = reinterpret_cast<void*>((reinterpret_cast<uintptr_t>(pMemory) + alignment) &
                                           ~static_cast<uintptr_t>(alignment - 1));
    } else {
        pMemory = g_pAudSampleHeap->Allocate(size, 16);
        pAligned = pMemory;
    }
    g_audSampleMemoryUsed += g_pAudSampleHeap->GetSize(pMemory);
    return pAligned;
}

/** audSampleFree @ 0x821ACF68 | size: 0x78 */
void audSampleFree(void* memory) {
    g_audSampleMemoryUsed -= g_pAudSampleHeap->GetSize(memory);
    g_pAudSampleHeap->Free(memory);
}

static xactOverlapped* NewOverlapped() {
    auto* pOverlapped = static_cast<xactOverlapped*>(audSampleAlloc(sizeof(xactOverlapped), kNoAlignment, nullptr));
    *pOverlapped = {};
    return pOverlapped;
}

// ── Files ────────────────────────────────────────────────────────────────────────────────────────────────────────────

/** xact2OnReadDone @ 0x821ACFE0 | size: 0x10 */
void xact2OnReadDone(xactOverlapped* context, void*, uint32_t, uint32_t size) {
    context->m_bytesRead = size;
    context->m_status = 0;
}

static uint32_t StartRead(int32_t file, void* buffer, uint32_t size, xactOverlapped* overlapped) {
    overlapped->m_status = kXactIoPending;
    return pgStreamer_Read(file, buffer, overlapped->m_offset, size, xact2OnReadDone, overlapped);
}

/** xact2ReadFile @ 0x821ACFF0 | size: 0x50 — replaces the system's ReadFile inside XACT. */
int32_t xact2ReadFile(int32_t file, void* buffer, uint32_t size, uint32_t*, xactOverlapped* overlapped) {
    return StartRead(file, buffer, size, overlapped) != 0;
}

/** xact2GetOverlappedResult @ 0x821AD040 | size: 0x58 — replaces the system's GetOverlappedResult inside XACT. */
int32_t xact2GetOverlappedResult(int32_t, xactOverlapped* overlapped, uint32_t* bytesRead, bool) {
    if (overlapped->m_status == kXactIoPending) {
        SetLastError(kErrorIoIncomplete);
        return 0;
    }
    if (bytesRead != nullptr) {
        *bytesRead = overlapped->m_bytesRead;
    }
    return 1;
}

// ── Banks ────────────────────────────────────────────────────────────────────────────────────────────────────────────

/**
 * xact2Bank::Load @ 0x821AD098 | size: 0x338
 *
 * Starts to read both files, or for a streaming bank creates the wave bank and reads the cues only. streamBuffer is the
 * index of the stream buffer for the samples, or -1 to allocate memory. When something is missing the bank goes to the
 * unloading state, which releases what it has.
 */
void xact2Bank::Load(const char* pName, bool openFlag, int32_t streamBuffer) {
    m_state = kAudBankLoading;
    bool isOk = true;

    char aSoundFileName[256];
    rage_snprintf(aSoundFileName, sizeof(aSoundFileName), "%s.xsb", pName);
    m_soundFile = pgStreamer_Open(aSoundFileName, &m_soundDataSize, openFlag);
    if (m_soundFile != kNoFile) {
        m_pSoundData = audSampleAlloc(m_soundDataSize, kNoAlignment, nullptr);
        m_pSoundRead = NewOverlapped();

        char aWaveFileName[256];
        rage_snprintf(aWaveFileName, sizeof(aWaveFileName), "%s.xwb", pName);
        m_waveFile = pgStreamer_Open(aWaveFileName, &m_waveDataSize, openFlag);
        if (m_waveFile == kNoFile) {
            rage_DebugLog("[xact2Bank] %s file not found", aWaveFileName);
            isOk = false;
        } else if (m_isStreaming) {
            xactStreamingWaveBankParams params = {};
            params.m_file = m_waveFile;
            uint16_t numBlocks = m_packetBlocks != 0 ? m_packetBlocks : static_cast<uint16_t>(g_audDriverNumBlocks);
            if (numBlocks % kPacketGranularity != 0) {
                numBlocks = static_cast<uint16_t>((numBlocks + kPacketGranularity) & ~(kPacketGranularity - 1));
            }
            params.m_packetBlocks = numBlocks;
            if (xactCreateStreamingWaveBank(&params, &m_pWaveBank) < 0) {
                rage_DebugLog("Unable to create streaming wave bank for %s", aWaveFileName);
                isOk = false;
            }
        } else {
            if (streamBuffer == -1) {
                m_pWaveData = audSampleAlloc(m_waveDataSize, kSectorSize, &m_pWaveMemory);
            } else {
                xact2StreamBuffer* pBuffer = &g_aXact2StreamBuffers[streamBuffer];
                m_pStreamBuffer = pBuffer;
                m_pWaveData = pBuffer->m_pData;
                pBuffer->m_isUsed = true;
            }
            m_pWaveRead = NewOverlapped();
        }
    } else {
        rage_DebugLog("[xact2Bank] %s file not found", aSoundFileName);
        isOk = false;
    }

    if (isOk) {
        if (!m_isStreaming) {
            StartRead(m_waveFile, m_pWaveData, m_waveDataSize, m_pWaveRead);
        }
        StartRead(m_soundFile, m_pSoundData, m_soundDataSize, m_pSoundRead);
    } else {
        m_state = kAudBankUnloading;
    }
}

/**
 * xact2Bank::FinishLoading @ 0x821AD3D0 | size: 0x148
 *
 * Creates the XACT banks once the files are in memory; called on every update of a bank that is loading.
 */
void xact2Bank::FinishLoading() {
    if (m_pSoundRead->m_status == kXactIoPending) {
        return;
    }
    if (!m_isStreaming && m_pWaveRead->m_status == kXactIoPending) {
        return;
    }

    if (m_soundFile != kNoFile) {
        pgStreamer_Close(m_soundFile);
        m_soundFile = kNoFile;
    }
    audSampleFree(m_pSoundRead);
    m_pSoundRead = nullptr;

    bool isOk = true;
    if (*static_cast<const uint32_t*>(m_pSoundData) != kSoundBankMagic) {
        rage_DebugLog("[xact2Bank] Sound bank is for wrong architecture.");
        isOk = false;
    } else if (xactCreateSoundBank(m_pSoundData, m_soundDataSize, 0, 0, &m_pSoundBank) < 0) {
        rage_DebugLog("[xact2Bank] Unable to create sound bank.");
        isOk = false;
    } else if (!m_isStreaming) {
        if (m_waveFile != kNoFile) {
            pgStreamer_Close(m_waveFile);
            m_waveFile = kNoFile;
        }
        if (m_pWaveRead != nullptr) {
            audSampleFree(m_pWaveRead);
            m_pWaveRead = nullptr;
        }
        if (xactCreateInMemoryWaveBank(m_pWaveData, m_waveDataSize, 0, 0, &m_pWaveBank) < 0) {
            rage_DebugLog("[xact2Bank] Unable to create memory wave bank.");
            isOk = false;
        }
    }
    m_state = isOk ? kAudBankLoaded : kAudBankUnloading;
}

/**
 * xact2Bank::UpdateUnloading @ 0x821AD518 | size: 0x198
 *
 * Releases each half of the bank as soon as no cue uses it. Called until the state is kAudBankUnloaded.
 */
void xact2Bank::UpdateUnloading() {
    uint32_t state;

    if (m_pSoundBank != nullptr) {
        state = 0;
        m_pSoundBank->GetState(&state);
        if (!(state & kXactInUse)) {
            if (m_pSoundBank != nullptr) {
                m_pSoundBank->Destroy();
                m_pSoundBank = nullptr;
            }
            if (m_soundFile != kNoFile) {
                pgStreamer_Close(m_soundFile);
                m_soundFile = kNoFile;
            }
            if (m_pSoundData != nullptr) {
                audSampleFree(m_pSoundData);
                m_pSoundData = nullptr;
            }
            if (m_pSoundRead != nullptr) {
                audSampleFree(m_pSoundRead);
                m_pSoundRead = nullptr;
            }
        }
    }

    if (m_pWaveBank != nullptr) {
        state = 0;
        m_pWaveBank->GetState(&state);
        if (!(state & kXactInUse)) {
            if (m_pWaveBank != nullptr) {
                m_pWaveBank->Destroy();
                m_pWaveBank = nullptr;
            }
            if (m_isStreaming) {
                if (m_waveFile != kNoFile) {
                    pgStreamer_Close(m_waveFile);
                    m_waveFile = kNoFile;
                }
                if (m_pWaveRead != nullptr) {
                    audSampleFree(m_pWaveRead);
                    m_pWaveRead = nullptr;
                }
            }
            if (m_pWaveData != nullptr) {
                if (m_pStreamBuffer != nullptr) {
                    m_pStreamBuffer->m_isUsed = false;
                } else {
                    audSampleFree(m_pWaveMemory != nullptr ? m_pWaveMemory : m_pWaveData);
                }
                m_pStreamBuffer = nullptr;
                m_pWaveData = nullptr;
                m_pWaveMemory = nullptr;
            }
        }
    }

    if (m_pSoundData == nullptr && m_pWaveData == nullptr) {
        m_state = kAudBankUnloaded;
    }
}

}  // namespace rage
