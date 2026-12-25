/**
 * cal_object.cpp — CCalObject base and CCalSampleQueue
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "cal_object.hpp"

extern "C" void RtlInitializeCriticalSection(RTL_CRITICAL_SECTION* criticalSection);  // @ 0x82585ECC
extern "C" int32_t GetLastError(void);       // @ 0x8242C3B0 (was thunk_fn_8242C368) - returns the calling thread's last error

static const int32_t kResultFail = static_cast<int32_t>(0x80004005);  // E_FAIL

// ─────────────────────────────────────────────────────────────────────────────
// CCalObject
// ─────────────────────────────────────────────────────────────────────────────

/**
 * CCalObject::CCalObject @ 0x82488580 | size: 0x48
 *
 * Starts with one reference and as the only member of its own list.
 */
CCalObject::CCalObject() {
    m_pNext = this;
    m_pPrev = this;
    m_refCount = 1;
    RtlInitializeCriticalSection(&m_lock);
}

/**
 * CCalObject::~CCalObject @ 0x824885C8 | size: 0xC
 *
 * Only clears the reference count; the critical section is not deleted.
 */
CCalObject::~CCalObject() {
    m_refCount = 0;
}

/** CCalObject::AddRef @ 0x824885D8 | size: 0x28 — returns the new count. */
uint32_t CCalObject::AddRef() {
    return static_cast<uint32_t>(__atomic_add_fetch(&m_refCount, 1, __ATOMIC_SEQ_CST));
}

/**
 * CCalObject::Release @ 0x82488600 | size: 0x74
 *
 * Deletes the object when the caller holds the last reference. That test is a
 * plain read made before the decrement, as in the original.
 */
uint32_t CCalObject::Release() {
    if (m_refCount == 1) {
        delete this;
        return 0;
    }
    return static_cast<uint32_t>(__atomic_sub_fetch(&m_refCount, 1, __ATOMIC_SEQ_CST));
}

/** CCalObject::Lock @ 0x82488678 | size: 0x28 */
int32_t CCalObject::Lock() {
    RtlEnterCriticalSection(&m_lock);
    return 0;
}

/** CCalObject::TryLock @ 0x824886A0 | size: 0x48 — E_FAIL if the lock is held elsewhere. */
int32_t CCalObject::TryLock() {
    return RtlTryEnterCriticalSection(&m_lock) != 0 ? 0 : kResultFail;
}

/** CCalObject::Unlock @ 0x824886E8 | size: 0x28 */
int32_t CCalObject::Unlock() {
    RtlLeaveCriticalSection(&m_lock);
    return 0;
}

/**
 * CCalObject::InsertIntoList @ 0x82488710 | size: 0x4C
 *
 * Links this object in directly after the list head, or makes it the head of
 * an empty list. Returns the head.
 */
CCalObject* CCalObject::InsertIntoList(CCalObject** ppHead) {
    CCalObject* head = *ppHead;
    if (head == nullptr) {
        m_pNext = this;
        m_pPrev = this;
        *ppHead = this;
        return this;
    }

    m_pNext = head->m_pNext;
    m_pPrev = head;
    head->m_pNext->m_pPrev = this;
    head->m_pNext = this;
    return head;
}

/**
 * CCalObject::RemoveFromList @ 0x82488760 | size: 0x50
 *
 * Unlinks this object. If it was the head, its predecessor becomes the head,
 * or the list becomes empty. Returns the head.
 */
CCalObject* CCalObject::RemoveFromList(CCalObject** ppHead) {
    if (*ppHead != nullptr) {
        if (*ppHead == this) {
            *ppHead = (m_pPrev == this) ? nullptr : m_pPrev;
        }
        m_pNext->m_pPrev = m_pPrev;
        m_pPrev->m_pNext = m_pNext;
    }
    m_pNext = this;
    m_pPrev = this;
    return *ppHead;
}

/**
 * CCalObject::GetLastErrorAsResult @ 0x824887B0 | size: 0x30
 *
 * Converts the thread's last error to an HRESULT (facility 7, Win32). Zero and
 * negative values are returned unchanged.
 */
int32_t CCalObject::GetLastErrorAsResult() {
    const int32_t error = GetLastError();
    if (error <= 0) {
        return error;
    }
    return static_cast<int32_t>((static_cast<uint32_t>(error) & 0xFFFF) | 0x80070000);
}

// ─────────────────────────────────────────────────────────────────────────────
// CCalSampleQueue
// ─────────────────────────────────────────────────────────────────────────────

/** CCalSampleQueue::GetFilledCount @ 0x8248DBC8 | size: 0x8 */
uint32_t CCalSampleQueue::GetFilledCount() const {
    return static_cast<uint32_t>(m_filledCount);
}

/** CCalSampleQueue::GetFreeCount @ 0x8248DBD0 | size: 0x10 */
uint32_t CCalSampleQueue::GetFreeCount() const {
    return m_capacity - static_cast<uint32_t>(m_filledCount);
}

/** CCalSampleQueue::PeekReadSample @ 0x8248DBE0 | size: 0x4C — the caller must release the sample. */
CCalSample* CCalSampleQueue::PeekReadSample() {
    CCalSample* sample = m_pSamples + m_readIndex;
    sample->AddRef();
    return sample;
}

/** CCalSampleQueue::PeekWriteSample @ 0x8248DC30 | size: 0x4C — the caller must release the sample. */
CCalSample* CCalSampleQueue::PeekWriteSample() {
    CCalSample* sample = m_pSamples + m_writeIndex;
    sample->AddRef();
    return sample;
}

/** CCalSampleQueue::GetSample @ 0x8248DC80 | size: 0x48 — the caller must release the sample. */
CCalSample* CCalSampleQueue::GetSample(uint32_t index) {
    CCalSample* sample = m_pSamples + index;
    sample->AddRef();
    return sample;
}

/** CCalSampleQueue::AdvanceRead @ 0x8248DCC8 | size: 0x68 — consumes one sample. */
void CCalSampleQueue::AdvanceRead() {
    if (++m_readIndex >= m_capacity) {
        m_readIndex = 0;
    }
    __atomic_sub_fetch(&m_filledCount, 1, __ATOMIC_SEQ_CST);
}

/** CCalSampleQueue::AdvanceWrite @ 0x8248DD30 | size: 0x68 — publishes one sample. */
void CCalSampleQueue::AdvanceWrite() {
    if (++m_writeIndex >= m_capacity) {
        m_writeIndex = 0;
    }
    __atomic_add_fetch(&m_filledCount, 1, __ATOMIC_SEQ_CST);
}

/** CCalSampleQueue::Reset @ 0x8248DD98 | size: 0x18 — empties the queue. */
void CCalSampleQueue::Reset() {
    m_readIndex = 0;
    m_writeIndex = 0;
    m_reservedAfterWriteIndex = 0;
    m_filledCount = 0;
}
