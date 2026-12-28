/**
 * host_stack.c - threads that run the game's code
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. See platform/host_stack.h.
 */

#include "platform/host_stack.h"

#include <pthread.h>

#include "platform/platform.h"

#if TT_PLATFORM_APPLE

bool hostStack_StartThread(size_t stackSize, void* (*run)(void*), void* argument)
{
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    pthread_attr_setdetachstate(&attributes, PTHREAD_CREATE_DETACHED);
    if (stackSize != 0) {
        pthread_attr_setstacksize(&attributes, stackSize);
    }
    pthread_t thread;
    const bool isStarted = pthread_create(&thread, &attributes, run, argument) == 0;
    pthread_attr_destroy(&attributes);
    return isStarted;
}

int hostStack_RunMain(int (*run)(int argc, char** argv), int argc, char** argv)
{
    return run(argc, argv);
}

#elif !TT_PLATFORM_XBOX360

#include <stdatomic.h>
#include <stdint.h>
#include <stdlib.h>
#include <sys/mman.h>

#include "platform/host_heap.h"

enum {
    kGuardSize = 0x4000,            /* at the low end: a stack that is too small ends the program */
    kUsualSize = 0x200000,
    kMainSize = 0x800000,
};

typedef struct Thread {
    struct Thread* m_pNext;
    void* (*m_pRun)(void*);
    void* m_pArgument;
    uint8_t* m_pStack;
    pthread_t m_thread;
    atomic_bool m_isFinished;       /* except for the system's own last steps, for which pthread_join waits */
} Thread;

static pthread_mutex_t s_mutex = PTHREAD_MUTEX_INITIALIZER;
static Thread* s_threads;
static pthread_once_t s_once = PTHREAD_ONCE_INIT;
static pthread_key_t s_key;

/** At the end of a thread, also after pthread_exit. */
static void MarkFinished(void* thread)
{
    atomic_store(&((Thread*)thread)->m_isFinished, true);
}

static void CreateKey(void)
{
    pthread_key_create(&s_key, MarkFinished);
}

static void* RunThread(void* argument)
{
    Thread* const thread = (Thread*)argument;
    pthread_setspecific(s_key, thread);
    return thread->m_pRun(thread->m_pArgument);
}

static void Delete(Thread* thread)
{
    if (thread->m_pStack != NULL) {
        mprotect(thread->m_pStack, kGuardSize, PROT_READ | PROT_WRITE);
        hostHeap_Free(thread->m_pStack);
    }
    free(thread);
}

/** Under the lock. A thread cannot free its own stack, so the next one that is started does it. */
static void DeleteFinished(void)
{
    for (Thread** link = &s_threads; *link != NULL;) {
        Thread* const thread = *link;
        if (atomic_load(&thread->m_isFinished)) {
            *link = thread->m_pNext;
            pthread_join(thread->m_thread, NULL);
            Delete(thread);
        } else {
            link = &thread->m_pNext;
        }
    }
}

/** Null if there is no memory. */
static Thread* Start(size_t size, void* (*run)(void*), void* argument)
{
    pthread_once(&s_once, CreateKey);
    Thread* const thread = (Thread*)calloc(1, sizeof(Thread));
    if (thread == NULL) {
        return NULL;
    }
    thread->m_pRun = run;
    thread->m_pArgument = argument;
    thread->m_pStack = (uint8_t*)hostHeap_Allocate(kGuardSize + size, kGuardSize);
    pthread_attr_t attributes;
    pthread_attr_init(&attributes);
    const bool isStarted = thread->m_pStack != NULL && mprotect(thread->m_pStack, kGuardSize, PROT_NONE) == 0 &&
                           pthread_attr_setstack(&attributes, thread->m_pStack + kGuardSize, size) == 0 &&
                           pthread_create(&thread->m_thread, &attributes, RunThread, thread) == 0;
    pthread_attr_destroy(&attributes);
    if (!isStarted) {
        Delete(thread);
        return NULL;
    }
    return thread;
}

bool hostStack_StartThread(size_t stackSize, void* (*run)(void*), void* argument)
{
    pthread_mutex_lock(&s_mutex);
    DeleteFinished();
    const size_t size = stackSize != 0 ? stackSize : kUsualSize;
    Thread* const thread = Start(size, run, argument);
    if (thread != NULL) {
        thread->m_pNext = s_threads;
        s_threads = thread;
    }
    pthread_mutex_unlock(&s_mutex);
    return thread != NULL;
}

typedef struct MainCall {
    int (*m_pRun)(int argc, char** argv);
    int m_argc;
    char** m_argv;
    int m_result;
} MainCall;

static void* RunMain(void* argument)
{
    MainCall* const call = (MainCall*)argument;
    call->m_result = call->m_pRun(call->m_argc, call->m_argv);
    return NULL;
}

int hostStack_RunMain(int (*run)(int argc, char** argv), int argc, char** argv)
{
    MainCall call = { run, argc, argv, EXIT_FAILURE };
    Thread* const thread = Start(kMainSize, RunMain, &call);
    if (thread != NULL) {
        pthread_join(thread->m_thread, NULL);
    }
    return call.m_result;
}

#endif
