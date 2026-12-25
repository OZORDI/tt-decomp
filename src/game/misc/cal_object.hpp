/**
 * cal_object.hpp — Shared base of the CCal* movie-playback objects
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * CCalMoviePlayer and CCalChannel carry the same nine functions in vtable
 * slots 0-8 and the same constructor (@ 0x82488580), so they share a base.
 * The binary does not name that base; "CCalObject", "CCalSample" and
 * "CCalSampleQueue" are our names. "CCalMoviePlayer" and "CCalChannel" come
 * from debug strings.
 */
#pragma once

#include <stdint.h>
#include "xam/kernel.h"

// Reference-counted, lockable object that can sit in a circular list.
// The library declared it novtable: its constructor and destructor leave the vtable pointer alone.
struct CCalObject {
    CCalObject();                                         // @ 0x82488580

    virtual ~CCalObject();                                // [0] base part @ 0x824885C8
    virtual uint32_t AddRef();                            // [1] @ 0x824885D8
    virtual uint32_t Release();                           // [2] @ 0x82488600
    virtual int32_t Lock();                               // [3] @ 0x82488678
    virtual int32_t TryLock();                            // [4] @ 0x824886A0
    virtual int32_t Unlock();                             // [5] @ 0x824886E8
    virtual CCalObject* InsertIntoList(CCalObject** ppHead);   // [6] @ 0x82488710
    virtual CCalObject* RemoveFromList(CCalObject** ppHead);   // [7] @ 0x82488760
    virtual int32_t GetLastErrorAsResult();               // [8] @ 0x824887B0

    CCalObject* m_pNext;                                  // +0x04
    CCalObject* m_pPrev;                                  // +0x08
    int32_t m_refCount;                                   // +0x0C
    RTL_CRITICAL_SECTION m_lock;                          // +0x10
};

// One entry of a sample queue (0x3C bytes in the original). Only the slots the
// player calls are listed with a meaning; the rest are placeholders. The sample is
// a buffer with a position (functions around 0x82487600). It begins with the
// presentation time (int64_t), the payload follows.
struct CCalSample : CCalObject {
    static constexpr int32_t kSampleBegin = 1;            // origin of MoveTo
    static constexpr uint32_t kSampleHeaderSize = 8;      // the presentation time

    virtual int32_t GetReservedAtStart() = 0;             // [9]  returns 0
    virtual int32_t NotImplementedAtStart() = 0;          // [10] not implemented (E_NOTIMPL)
    virtual int32_t GetReservedBeforeShutdown() = 0;      // [11] returns 4
    virtual int32_t Shutdown() = 0;                       // [12] frees the buffer
    virtual int32_t MoveBy(int64_t bytes) = 0;            // [13]
    virtual void MoveTo(int32_t origin) = 0;              // [14] 1 = the beginning, 3 = the end
    virtual int32_t Read(void* dst, uint32_t bytes, uint32_t* outBytes) = 0;  // [15]
    virtual int32_t Write(const void* src, uint32_t bytes, uint32_t* outBytes) = 0;  // [16]
    virtual int32_t GetReservedAfterWrite() = 0;          // [17] returns 0
    virtual int32_t Skip(uint32_t bytes) = 0;             // [18] moves the position on
    virtual void* GetBuffer() = 0;                        // [19] its beginning
    virtual const void* GetData() = 0;                    // [20] at the position
    virtual uint32_t GetCapacity() = 0;                   // [21] bytes, including an 8-byte header
    virtual uint32_t GetSize() = 0;                       // [22] bytes, including an 8-byte header

    uint32_t m_bufferAddress;                             // +0x2C
    uint32_t m_capacity;                                  // +0x30
    uint32_t m_position;                                  // +0x34
    uint32_t m_ownsBuffer;                                // +0x38  the destructor frees the buffer
};

// Single-producer, single-consumer ring of samples, embedded in CCalChannel.
// The fill thread writes and the render thread reads; only the filled count is
// shared, so only it is updated atomically.
struct CCalSampleQueue : CCalObject {
    uint32_t GetFilledCount() const;                      // @ 0x8248DBC8
    uint32_t GetFreeCount() const;                        // @ 0x8248DBD0
    CCalSample* PeekReadSample();                         // @ 0x8248DBE0
    CCalSample* PeekWriteSample();                        // @ 0x8248DC30
    CCalSample* GetSample(uint32_t index);                // @ 0x8248DC80
    void AdvanceRead();                                   // @ 0x8248DCC8
    void AdvanceWrite();                                  // @ 0x8248DD30
    void Reset();                                         // @ 0x8248DD98

    void* m_pSampleBuffers;                               // +0x2C  one block with the buffers of all samples
    CCalSample* m_pSamples;                               // +0x30  contiguous array
    uint32_t m_capacity;                                  // +0x34
    uint32_t m_readIndex;                                 // +0x38
    uint32_t m_writeIndex;                                // +0x3C
    uint32_t m_reservedAfterWriteIndex;                                     // +0x40  only cleared, purpose unknown
    int32_t m_filledCount;                                // +0x44
};
