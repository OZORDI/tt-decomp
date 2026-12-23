/**
 * host_crash.c - says where the host build has crashed
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. After a wrong memory access or an abort() the chain of callers goes to the error
 * output. Then the program ends with the same signal as without this file.
 */

#if !defined(_WIN32)

#include <execinfo.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

static void Report(int signalNumber, siginfo_t* info, void* context)
{
    (void)context;
    char text[96];
    const int length = snprintf(text, sizeof(text), "[host] crash: signal %d, address %p\n", signalNumber, info->si_addr);
    (void)!write(STDERR_FILENO, text, (size_t)length);
    void* callers[48];
    backtrace_symbols_fd(callers, backtrace(callers, 48), STDERR_FILENO);
    raise(signalNumber);        /* the default action is active again, see SA_RESETHAND */
}

__attribute__((constructor)) static void InstallReport(void)
{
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
