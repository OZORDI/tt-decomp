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
#include "platform/platform.h"

#if !TT_PLATFORM_XBOX360
#include <string>
#define TT_HAS_LOG 1
#endif

#include "platform/host_files.h"
#include "platform/host_installer.h"
#include "platform/host_stack.h"
#include "rage/debug_log.h"

// ─────────────────────────────────────────────────────────────────────────────
// Debug output
// ─────────────────────────────────────────────────────────────────────────────

#ifdef TT_HAS_LOG
/** A host always says which sounds it cannot load; the CMake option TT_DEBUG_LOG makes it print everything. */
static bool IsPrinted(const char* format) {
#ifdef TT_DEBUG_LOG
    return reinterpret_cast<uintptr_t>(format) > 0xFFFF;    // one caller passes a number
#else
    constexpr char kSoundBanks[] = "[xact2Bank]";
    return reinterpret_cast<uintptr_t>(format) > 0xFFFF && std::strncmp(format, kSoundBanks, sizeof(kSoundBanks) - 1) == 0;
#endif
}
#endif

/**
 * rage_DebugLog @ 0x8240E6D0 | size: 0x4
 *
 * Empty in the shipped game.
 */
extern "C" void rage_DebugLog([[maybe_unused]] const char* format, ...) {
#ifdef TT_HAS_LOG
    if (IsPrinted(format)) {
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
#if !TT_PLATFORM_XBOX360
    std::fprintf(stderr, "[host] the game has stopped itself: %s\n", message);
    std::abort();
#endif
    for (;;) {
        __asm__ volatile("" : : "r"(message) : "memory");
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Entry point of the host build
// ─────────────────────────────────────────────────────────────────────────────

extern "C" int __crt_main_entry(int argc, char** argv);     // @ 0x820C0128, src/crt/entry.c

int main(int argc, char** argv) {
    hostInstaller_Run();
    argv[0] = const_cast<char*>(hostFiles_GetProgramName(argv[0]));
#if TT_PLATFORM_XBOX360
    return __crt_main_entry(argc, argv);
#else
    return hostStack_RunMain(__crt_main_entry, argc, argv);
#endif
}

// ─────────────────────────────────────────────────────────────────────────────
// Globals of other modules
// ─────────────────────────────────────────────────────────────────────────────

namespace rage {

extern "C" void* g_pXAudioEngine = nullptr;     // @ 0x825E788C

} // namespace rage
