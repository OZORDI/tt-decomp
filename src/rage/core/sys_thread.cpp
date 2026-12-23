/**
 * sys_thread.cpp — starting threads
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "rage/sys_thread.h"

#include "xam/xapi.h"

namespace {

/** What the new thread copies before the next thread can be started. */
struct ThreadStart {
    void (*m_function)(void*);      // +0x00
    void* m_parameter;              // +0x04
    void* m_allocator;              // +0x08  the starting thread's allocator
    void* m_isFree;                 // +0x0C  semaphore for this structure
};
ThreadStart s_start;                // @ 0x825EBCFC

/** The allocator words of the thread's data: current and alternate. The host has one heap. */
#if defined(__powerpc__)
void** GetThreadAllocators() {
    char** threadData;
    __asm__("mr %0,13" : "=r"(threadData));
    return reinterpret_cast<void**>(*threadData + 4);
}
void* GetAllocator() { return GetThreadAllocators()[0]; }
void SetAllocator(void* allocator) { GetThreadAllocators()[0] = GetThreadAllocators()[1] = allocator; }
#else
void* GetAllocator() { return nullptr; }
void SetAllocator(void*) {}
#endif

/** @ 0x82187F60 | size: 0x70 */
uint32_t RunThread(void* argument) {
    const ThreadStart* const start = static_cast<const ThreadStart*>(argument);
    void (*const function)(void*) = start->m_function;
    void* const parameter = start->m_parameter;
    SetAllocator(start->m_allocator);
    sysIpcReleaseSema(s_start.m_isFree, 1, nullptr);
    function(parameter);
    return 0;
}

} // namespace

/** rage_RegisterThread @ 0x82187FD0 | size: 0xFC */
uint32_t rage_RegisterThread(void (*function)(void*), void* parameter, uint32_t stackSize,
                             int32_t priority, const char* /*name*/, int /*unused*/,
                             uint32_t processor) {
    constexpr uint32_t kMinStackSize = 0x10000;

    if (s_start.m_isFree == nullptr) {
        s_start.m_isFree = CreateSemaphoreA(nullptr, 1, 1, nullptr);
    }
    sysThread_WaitTimeout(s_start.m_isFree, 0xFFFFFFFF);

    uint32_t threadId = 0;
    if (stackSize < kMinStackSize) {
        stackSize = kMinStackSize;
    }
    s_start.m_function = function;
    s_start.m_parameter = parameter;
    s_start.m_allocator = GetAllocator();
    void* const thread = CreateThread(nullptr, stackSize, reinterpret_cast<void*>(RunThread),
                                      &s_start, kCreateSuspended, &threadId);
    if (thread == nullptr) {
        sysIpcReleaseSema(s_start.m_isFree, 1, nullptr);
        return 0xFFFFFFFF;
    }
    SetThreadPriority(thread, 8 - priority);
    XSetThreadProcessor(thread, processor);
    ResumeThread(thread);
    sysIpcHandle_Close(thread);
    return threadId;
}
