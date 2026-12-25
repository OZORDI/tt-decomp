/**
 * thread_pool.hpp — threads that wait for work
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * A dispatcher thread gives each sysThreadWorker of the queue to a thread that has nothing to do.
 */
#pragma once

#include <cstdint>

#include "rage/intrusive_list.hpp"

namespace rage {

/** Work for a thread of a pool. vtable @ 0x82069FB0, 0x18 bytes */
class sysThreadWorker {
public:
    sysThreadWorker();                  // @ 0x823752F8
    sysThreadWorker(const sysThreadWorker&) = delete;
    sysThreadWorker& operator=(const sysThreadWorker&) = delete;
    virtual ~sysThreadWorker();         // [0]; waits for the end of the work
    virtual void Run() = 0;             // [1]; called on a thread of the pool

    bool IsQueued() const { return m_isQueued; }

private:
    friend class sysThreadPoolBase;

    void* m_mutex;                              // +0x04  semaphore; protects the flags
    void* m_finishedEvent;                      // +0x08  set unless the worker is queued or runs
public:
    ListLinks<sysThreadWorker> m_queueLinks;    // +0x0C
private:
    uint8_t m_isQueued : 1;                     // +0x14  0x80
    uint8_t m_isRunning : 1;                    //        0x40
};

class sysThreadPoolBase {
public:
    struct ThreadConfig {
        uint32_t m_stackSize;           // +0x00
        int32_t m_priority;             // +0x04
        uint32_t m_processor;           // +0x08
    };

    /** [0] sysThreadPoolBase::~sysThreadPoolBase, deleting destructor @ 0x82375510 | size: 0x5C */
    virtual ~sysThreadPoolBase() { Shutdown(); }

    /** Starts the threads. `configs` has one element per thread; it may be null. @ 0x82375570 */
    void Init(const ThreadConfig* configs);
    /** Drops the work that no thread has started yet. @ 0x82375770 */
    void Shutdown();
    /** False if the pool is being shut down. @ 0x823758F0 */
    bool AddWork(sysThreadWorker* worker);

protected:
    struct Thread {
        ~Thread() { Stop(); }
        void Stop();                    // @ 0x82375390

        sysThreadPoolBase* m_pPool = nullptr;   // +0x00
        sysThreadWorker* m_pWorker = nullptr;   // +0x04
        uint32_t m_threadId = kNoThread;        // +0x08
        void* m_wakeSemaphore = nullptr;        // +0x0C
        void* m_stoppedSemaphore = nullptr;     // +0x10
        ListLinks<Thread> m_idleLinks;          // +0x14
        int32_t m_index = kNoThread;            // +0x1C
        uint8_t m_isStopping : 1 = 0;           // +0x20
    };

    sysThreadPoolBase(Thread* threads, int threadCount) : m_threads(threads), m_threadCount(threadCount) {}

private:
    static constexpr int kNoThread = -1;

    static void ThreadMain(void* parameter);       // @ 0x82375418
    static void DispatcherMain(void* parameter);   // @ 0x82375BD0
    void AddIdleThread(Thread* thread);            // @ 0x823759E0
    /** Waits for a thread without work. @ 0x82375AC0 */
    Thread* TakeIdleThread();

    IntrusiveList<sysThreadWorker, &sysThreadWorker::m_queueLinks> m_queue;   // +0x04
    IntrusiveList<Thread, &Thread::m_idleLinks> m_idleThreads;                // +0x10
    // These are semaphores. The first two are used as locks.
    void* m_queueMutex = nullptr;                // +0x1C
    void* m_idleThreadsMutex = nullptr;          // +0x20
    uint32_t m_dispatcherId = kNoThread;         // +0x24
    void* m_workSemaphore = nullptr;             // +0x28  signalled if there is work
    void* m_idleThreadSemaphore = nullptr;       // +0x2C  signalled if there is an idle thread
    void* m_dispatcherStoppedSemaphore = nullptr;   // +0x30
    Thread* m_threads;                           // +0x34
    int32_t m_threadCount;                       // +0x38
    volatile uint8_t m_isStopping : 1 = 0;       // +0x3C  0x80
    volatile uint8_t m_isInitialized : 1 = 0;    //        0x40
};

/** The addresses are those of sysThreadPool<2>. vtable @ 0x82069EE0 */
template <int Count> class sysThreadPool final : public sysThreadPoolBase {
public:
    /** sysThreadPool::sysThreadPool @ 0x82375160 | size: 0xE8 */
    sysThreadPool() : sysThreadPoolBase(m_threadStorage, Count) {}
    /** sysThreadPool::~sysThreadPool @ 0x82375248 | size: 0x5C, deleting destructor @ 0x823752A8 | size: 0x50 */
    ~sysThreadPool() override { Shutdown(); }

private:
    Thread m_threadStorage[Count];               // +0x40
};

extern sysThreadPool<2> g_rlThreadPool;          // @ 0x8262F668, for the online library

} // namespace rage
