/**
 * thread_pool.cpp — threads that wait for work
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The original's linker or compiler knew that there is a single pool: Init and AddWork use
 * g_rlThreadPool directly there.
 */

#include "rage/core/thread_pool.hpp"

#include <cstddef>

#include "rage/sys_thread.h"
#include "xam/xapi.h"

extern "C" {
void nop_8240E6D0(const char* format, ...);
char* rage_snprintf(char* buffer, size_t size, const char* format, ...);   // @ 0x820C0B40
}

namespace rage {
namespace {

constexpr uint32_t kForever = 0xFFFFFFFFu;
constexpr char kPoolName[] = "[rline] ThreadPool";

void* CreateSemaphore(int initialCount) { return CreateSemaphoreA(nullptr, initialCount, 1, nullptr); }
void Signal(void* semaphore) { sysIpcReleaseSema(semaphore, 1, nullptr); }
bool Wait(void* handle) { return sysThread_WaitTimeout(handle, kForever) == 0; }

} // namespace

sysThreadPool<2> g_rlThreadPool;   // @ 0x8262F668

// ── sysThreadWorker ─────────────────────────────────────────────────────────

/** sysThreadWorker::sysThreadWorker @ 0x823752F8 | size: 0x98 */
sysThreadWorker::sysThreadWorker()
    : m_mutex(nullptr), m_finishedEvent(nullptr), m_isQueued(0), m_isRunning(0) {
    m_mutex = CreateSemaphore(1);
    m_finishedEvent = xam_CreateEvent(nullptr, 1, 1, nullptr);
}

/** sysThreadWorker::~sysThreadWorker | inlined in 0x82371900 */
sysThreadWorker::~sysThreadWorker() {
    Wait(m_finishedEvent);
    sysIpcHandle_Close(m_mutex);
    sysIpcHandle_Close(m_finishedEvent);
}

// ── Threads ─────────────────────────────────────────────────────────────────

/** sysThreadPoolBase::Thread::Stop @ 0x82375390 | size: 0x88 */
void sysThreadPoolBase::Thread::Stop() {
    if (!m_isStopping) {
        m_isStopping = 1;
        Signal(m_wakeSemaphore);
        Wait(m_stoppedSemaphore);
        sysIpcHandle_Close(m_wakeSemaphore);
        sysIpcHandle_Close(m_stoppedSemaphore);
    }
    m_wakeSemaphore = nullptr;
    m_stoppedSemaphore = nullptr;
    m_threadId = kNoThread;
}

/** sysThreadPoolBase::ThreadMain @ 0x82375418 | size: 0xF8 */
void sysThreadPoolBase::ThreadMain(void* parameter) {
    Thread& thread = *static_cast<Thread*>(parameter);
    sysThreadPoolBase* pool = thread.m_pPool;
    nop_8240E6D0("Thread pool thread:%d starting...", thread.m_index);
    while (!thread.m_isStopping) {
        pool->AddIdleThread(&thread);
        Wait(thread.m_wakeSemaphore);
        if (thread.m_pWorker != nullptr) {
            thread.m_pWorker->Run();
            thread.m_pWorker->m_isQueued = 0;
            thread.m_pWorker->m_isRunning = 0;
            sysIpcSetEvent(thread.m_pWorker->m_finishedEvent);
            Signal(thread.m_pWorker->m_mutex);
            thread.m_pWorker = nullptr;
        }
    }
    nop_8240E6D0("Thread pool thread:%d stopping...", thread.m_index);
    Signal(thread.m_stoppedSemaphore);
}

/** sysThreadPoolBase::DispatcherMain @ 0x82375BD0 | size: 0x160 (taking an item from a list: 0x82375D30) */
void sysThreadPoolBase::DispatcherMain(void* parameter) {
    sysThreadPoolBase* pool = static_cast<sysThreadPoolBase*>(parameter);
    nop_8240E6D0("Thread pool dispatcher starting...");
    while (!pool->m_isStopping) {
        Thread* thread = pool->TakeIdleThread();
        if (thread == nullptr) {
            continue;
        }
        sysThreadWorker* worker = nullptr;
        if (Wait(pool->m_workSemaphore)) {
            Wait(pool->m_queueMutex);
            worker = pool->m_queue.First();
            if (worker != nullptr) {
                Wait(worker->m_mutex);   // released by the thread that does the work
                worker->m_isRunning = 1;
                pool->m_queue.Remove(worker);
            }
            if (pool->m_queue.GetCount() != 0) {
                Signal(pool->m_workSemaphore);
            }
            Signal(pool->m_queueMutex);
        }
        if (worker == nullptr) {
            pool->AddIdleThread(thread);
        } else {
            thread->m_pWorker = worker;
            Signal(thread->m_wakeSemaphore);
        }
    }
    for (int i = 0; i < pool->m_threadCount; ++i) {
        pool->TakeIdleThread()->Stop();
    }
    nop_8240E6D0("Thread pool dispatcher stopping...");
    Signal(pool->m_dispatcherStoppedSemaphore);
}

// ── sysThreadPoolBase ───────────────────────────────────────────────────────

/** sysThreadPoolBase::Init @ 0x82375570 | size: 0x200 */
void sysThreadPoolBase::Init(const ThreadConfig* configs) {
    if (m_isInitialized) {
        return;
    }
    m_isStopping = 0;
    m_queueMutex = CreateSemaphore(1);
    m_idleThreadsMutex = CreateSemaphore(1);
    m_workSemaphore = CreateSemaphore(0);
    m_idleThreadSemaphore = CreateSemaphore(0);
    m_dispatcherStoppedSemaphore = CreateSemaphore(0);

    char name[128];
    rage_snprintf(name, sizeof(name), "%s[Dispatcher]", kPoolName);
    m_dispatcherId = rage_RegisterThread(DispatcherMain, this, 0, 0, name, 1, 0);
    m_isInitialized = 1;

    const ThreadConfig defaultConfig = {};
    for (int i = 0; i < m_threadCount; ++i) {
        const ThreadConfig config = configs != nullptr ? configs[i] : defaultConfig;
        Thread& thread = m_threads[i];
        thread.m_index = i;
        thread.m_pPool = this;
        thread.m_isStopping = 0;
        thread.m_wakeSemaphore = CreateSemaphore(0);
        thread.m_stoppedSemaphore = CreateSemaphore(0);
        rage_snprintf(name, sizeof(name), "%s[Invoker]", kPoolName);
        thread.m_threadId = rage_RegisterThread(ThreadMain, &thread, config.m_stackSize, config.m_priority,
                                                name, 1, config.m_processor);
    }
}

/** sysThreadPoolBase::Shutdown @ 0x82375770 | size: 0x180 */
void sysThreadPoolBase::Shutdown() {
    if (!m_isInitialized) {
        return;
    }
    Wait(m_queueMutex);
    m_isStopping = 1;
    if (m_queue.First() == nullptr) {
        Signal(m_workSemaphore);
    }
    Signal(m_queueMutex);
    Wait(m_dispatcherStoppedSemaphore);

    while (sysThreadWorker* worker = m_queue.First()) {
        Wait(m_queueMutex);
        if (m_queue.GetCount() != 0) {
            Wait(worker->m_mutex);
            if (worker->m_isQueued) {
                m_queue.Remove(worker);
                worker->m_isQueued = 0;
                sysIpcSetEvent(worker->m_finishedEvent);
            }
            Signal(worker->m_mutex);
        }
        Signal(m_queueMutex);
    }
    sysIpcHandle_Close(m_queueMutex);
    sysIpcHandle_Close(m_idleThreadsMutex);
    sysIpcHandle_Close(m_workSemaphore);
    sysIpcHandle_Close(m_idleThreadSemaphore);
    sysIpcHandle_Close(m_dispatcherStoppedSemaphore);
    m_queueMutex = nullptr;
    m_idleThreadsMutex = nullptr;
    m_workSemaphore = nullptr;
    m_idleThreadSemaphore = nullptr;
    m_dispatcherStoppedSemaphore = nullptr;
    m_dispatcherId = kNoThread;
    m_isInitialized = 0;
}

/** sysThreadPoolBase::AddWork @ 0x823758F0 | size: 0xF0 */
bool sysThreadPoolBase::AddWork(sysThreadWorker* worker) {
    if (m_isStopping) {
        return false;
    }
    Wait(m_queueMutex);
    m_queue.PushBack(worker);
    worker->m_isQueued = 1;
    sysIpcResetEvent(worker->m_finishedEvent);
    if (m_queue.GetCount() == 1) {
        Signal(m_workSemaphore);
    }
    Signal(m_queueMutex);
    return true;
}

/** sysThreadPoolBase::AddIdleThread @ 0x823759E0 | size: 0xE0 */
void sysThreadPoolBase::AddIdleThread(Thread* thread) {
    Wait(m_idleThreadsMutex);
    m_idleThreads.PushBack(thread);
    if (m_idleThreads.GetCount() == 1) {
        Signal(m_idleThreadSemaphore);
    }
    Signal(m_idleThreadsMutex);
}

/** sysThreadPoolBase::TakeIdleThread @ 0x82375AC0 | size: 0x110 */
sysThreadPoolBase::Thread* sysThreadPoolBase::TakeIdleThread() {
    if (!Wait(m_idleThreadSemaphore)) {
        return nullptr;
    }
    Wait(m_idleThreadsMutex);
    Thread* thread = m_idleThreads.First();
    if (thread != nullptr) {
        m_idleThreads.Remove(thread);
    }
    if (m_idleThreads.GetCount() != 0) {
        Signal(m_idleThreadSemaphore);
    }
    Signal(m_idleThreadsMutex);
    return thread;
}

} // namespace rage
