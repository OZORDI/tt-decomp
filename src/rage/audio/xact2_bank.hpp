/**
 * xact2_bank.hpp — loading of wave banks and sound banks
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A bank is a pair of files, NAME.xsb with the cues and NAME.xwb with the samples. The name xact2Bank comes from the
 * messages of the original; the method and field names are descriptive.
 */
#pragma once

#include "aud_driver.hpp"
#include "xact2_types.hpp"

namespace rage {

/** The virtual functions of a rage::sysMemAllocator that are used here. */
struct audHeap {
    virtual void     DeletingDestructor() = 0;                         // [0] not called here
    virtual void*    Allocate(uint32_t size, uint32_t alignment) = 0;  // [1]
    virtual void     Free(void* memory) = 0;                           // [2]
    virtual uint32_t GetSize(const void* memory) = 0;                  // [3]
    virtual uint32_t GetMemoryUsed(uint32_t bucket) = 0;               // [4]
    virtual uint32_t GetMemoryAvailable() = 0;                         // [5]
};

extern uint32_t g_audSampleMemoryUsed;  // @ 0x82606458  bytes taken from g_pAudSampleHeap by the functions below
extern audHeap* g_pAudSampleHeap;       // @ 0x82606460

constexpr int32_t kNoAlignment = -1;

void* audSampleAlloc(int32_t size, int32_t alignment, void** ppMemory);
void  audSampleFree(void* memory);

/** Memory for the samples of one bank, allocated once and used again for every bank that asks for it. */
struct xact2StreamBuffer {
    int32_t m_size;     // +0x00
    void*   m_pData;    // +0x04  aligned to 2048 bytes
    void*   m_pMemory;  // +0x08  address to free
    bool    m_isUsed;   // +0x0C
};
constexpr int32_t kXact2NumStreamBuffers = 8;
extern xact2StreamBuffer g_aXact2StreamBuffers[kXact2NumStreamBuffers];  // @ 0x82618558

struct xact2Bank {
    static constexpr int32_t kNoFile = -1;

    int8_t             m_state;            // +0x00  audBankState
    bool               m_isStreaming;      // +0x01  the samples stay in the file
    uint16_t           m_packetBlocks;     // +0x02  packet size of a streaming bank; 0: g_audDriverNumBlocks
    uint32_t           m_waveDataSize;     // +0x04
    uint32_t           m_soundDataSize;    // +0x08
    xactWaveBank*      m_pWaveBank;        // +0x0C
    xactSoundBank*     m_pSoundBank;       // +0x10
    void*              m_pWaveData;        // +0x14
    void*              m_pWaveMemory;      // +0x18  address to free; when null, m_pWaveData is freed
    void*              m_pSoundData;       // +0x1C
    xactOverlapped*    m_pWaveRead;        // +0x20
    xactOverlapped*    m_pSoundRead;       // +0x24
    int32_t            m_waveFile;         // +0x28
    int32_t            m_soundFile;        // +0x2C
    xact2StreamBuffer* m_pStreamBuffer;    // +0x30

    void Load(const char* pName, bool openFlag, int32_t streamBuffer);
    void FinishLoading();
    void UpdateUnloading();
};
constexpr int32_t kXact2NumBanks = 64;
extern xact2Bank g_aXact2Banks[kXact2NumBanks];  // @ 0x82618AF8

int32_t xact2ReadFile(int32_t file, void* buffer, uint32_t size, uint32_t* bytesRead, xactOverlapped* overlapped);
int32_t xact2GetOverlappedResult(int32_t file, xactOverlapped* overlapped, uint32_t* bytesRead, bool wait);

}  // namespace rage
