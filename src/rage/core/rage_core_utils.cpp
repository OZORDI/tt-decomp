/**
 * rage_core_utils.cpp — host entry point, debug output and small helpers
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#ifdef TT_DEBUG_LOG
#include <string>
#endif

#include "platform/host_files.h"
#include "platform/host_heap.h"
#include "rage/debug_log.h"

/** Zeroed memory from the host's heap. Not an original function. */
extern "C" void* rage_malloc(size_t size) {
    return size != 0 ? hostHeap_AllocateZeroed(size, 0) : nullptr;
}

/** rage_Alloc @ 0x820DEC88, for the files that declare it with C++ linkage. Unlike the original it clears the memory. */
void* rage_Alloc(unsigned int size) {
    return rage_malloc(size);
}

// ─────────────────────────────────────────────────────────────────────────────
// Debug output
// ─────────────────────────────────────────────────────────────────────────────

/**
 * rage_DebugLog @ 0x8240E6D0 | size: 0x4
 *
 * Empty in the shipped game. The CMake option TT_DEBUG_LOG makes it print.
 */
extern "C" void rage_DebugLog([[maybe_unused]] const char* format, ...) {
#ifdef TT_DEBUG_LOG
    if (reinterpret_cast<uintptr_t>(format) > 0xFFFF) {    // one caller passes a number
        // The console's length "I64" is "ll" here; left as it is, the arguments after it would be read from the wrong places.
        std::string hostFormat = format;
        for (size_t at = 0; (at = hostFormat.find("I64", at)) != std::string::npos;) {
            hostFormat.replace(at, 3, "ll");
        }
        va_list arguments;
        va_start(arguments, format);
        std::vfprintf(stderr, hostFormat.c_str(), arguments);
        va_end(arguments);
        std::fputc(0x0A, stderr);
    }
#endif
}

/** rage_FatalError @ 0x823DA138 | size: 0x54 — stops the game, with the message only in a local buffer. */
[[noreturn]] void rage_FatalError(const char* format, ...) {
    char message[256];
    message[sizeof(message) - 1] = '\0';
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(message, sizeof(message) - 1, format, arguments);
    va_end(arguments);
    for (;;) {
        __asm__ volatile("" : : "r"(message) : "memory");
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Entry point of the host build
// ─────────────────────────────────────────────────────────────────────────────

extern "C" int __crt_main_entry(int argc, char** argv);     // @ 0x820C0128, src/crt/entry.c

int main(int argc, char** argv) {
    argv[0] = const_cast<char*>(hostFiles_GetProgramName(argv[0]));
    return __crt_main_entry(argc, argv);
}

// ─────────────────────────────────────────────────────────────────────────────
// Globals of other modules
// ─────────────────────────────────────────────────────────────────────────────

namespace rage {

extern "C" void* g_pXAudioEngine = nullptr;     // @ 0x825E788C

} // namespace rage
