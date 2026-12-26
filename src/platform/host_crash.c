/**
 * host_crash.c - says where the host build has crashed
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. After a wrong memory access or an abort() the chain of callers goes to the error
 * output. Then the program ends with the same signal as without this file.
 */

#include "platform/platform.h"

#if !TT_PLATFORM_XBOX360 && !defined(_WIN32)

#include <execinfo.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <sys/ucontext.h>
#include <unistd.h>

static void Report(int signalNumber, siginfo_t* info, void* context)
{
    const void* instruction = NULL;
#if TT_PLATFORM_APPLE && defined(__arm64__)
    instruction = (const void*)(uintptr_t)((const ucontext_t*)context)->uc_mcontext->__ss.__pc;
#else
    (void)context;
#endif
    char text[96];
    const int length = snprintf(text, sizeof(text), "[host] crash: signal %d, address %p\n", signalNumber, info->si_addr);
    (void)!write(STDERR_FILENO, text, (size_t)length);
    /* A function that calls no other is not among the callers. */
    if (instruction != NULL) {
        backtrace_symbols_fd((void* const*)&instruction, 1, STDERR_FILENO);
    }
    void* callers[48];
    backtrace_symbols_fd(callers, backtrace(callers, 48), STDERR_FILENO);
    signal(signalNumber, SIG_DFL);      /* SA_RESETHAND does nothing for SIGILL and SIGTRAP */
    raise(signalNumber);
}

__attribute__((constructor)) static void InstallReport(void)
{
    setvbuf(stdout, NULL, _IOLBF, 0);   /* else the last lines before a crash are lost */

    static uint8_t stack[0x10000];      /* the normal one may be full */
    const stack_t alternate = { .ss_sp = stack, .ss_size = sizeof(stack) };
    sigaltstack(&alternate, NULL);

    struct sigaction action;
    memset(&action, 0, sizeof(action));
    action.sa_sigaction = Report;
    action.sa_flags = SA_SIGINFO | SA_RESETHAND | SA_ONSTACK;
    const int signals[] = { SIGSEGV, SIGBUS, SIGILL, SIGTRAP, SIGABRT, SIGFPE };
    for (size_t i = 0; i < sizeof(signals) / sizeof(signals[0]); ++i) {
        sigaction(signals[i], &action, NULL);
    }
}

#endif
