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

/** Zeroed memory from the host's heap. Not an original function. */
extern "C" void* rage_malloc(size_t size) {
    return size != 0 ? std::calloc(1, size) : nullptr;
}

/** rage_Alloc @ 0x820DEC88, for the files that declare it with C++ linkage. */
void* rage_Alloc(unsigned int size) {
    return rage_malloc(size);
}

// ─────────────────────────────────────────────────────────────────────────────
// Debug output. All of these are the empty function 0x8240E6D0 in the shipped
// game; the host build prints what goes through the first and the third.
// ─────────────────────────────────────────────────────────────────────────────

static void PrintLine(const char* format, va_list arguments) {
    if (format != nullptr) {
        std::vprintf(format, arguments);
        std::printf("\n");
    }
}

extern "C" void rage_DebugLog(const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    PrintLine(format, arguments);
    va_end(arguments);
}

extern "C" void nop_8240E6D0(const char* /*format*/, ...) {}

/** rage_FatalError @ 0x823DA138 | size: 0x54 (was aud_A138) — stops the game, with the message only in a local buffer. */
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

void rage_debugLog(const char* format, ...) {
    va_list arguments;
    va_start(arguments, format);
    PrintLine(format, arguments);
    va_end(arguments);
}

void rage_debugLog(const void* /*format*/, ...) {}

// ─────────────────────────────────────────────────────────────────────────────
// Strings and callbacks
// ─────────────────────────────────────────────────────────────────────────────

/** Copies a string and always ends it. TODO: 0x82228990, whose name this was, looks up a localized text. */
extern "C" void rage_atStringCopy(const char* src, char* dest, int maxSize) {
    if (dest == nullptr || maxSize <= 0) {
        return;
    }
    std::snprintf(dest, static_cast<size_t>(maxSize), "%s", src != nullptr ? src : "");
}

// ─────────────────────────────────────────────────────────────────────────────
// Entry point of the host build
// ─────────────────────────────────────────────────────────────────────────────

extern "C" int __crt_main_entry(int argc, char** argv);     // @ 0x820C0128, src/crt/entry.c

int main(int argc, char** argv) {
    return __crt_main_entry(argc, argv);
}

// ─────────────────────────────────────────────────────────────────────────────
// Virtual tables that C code writes into its objects. TODO: they are empty; the
// objects have to become C++ classes.
// ─────────────────────────────────────────────────────────────────────────────

extern "C" {
void* gameLoop_vtable_derived[16] = {nullptr};
void* gameLoop_vtable_parent[16] = {nullptr};
void* grcDisplay_vtable[16] = {nullptr};
void* grcDisplay_vtable2[16] = {nullptr};
void* hsmContext_vtable_init[16] = {nullptr};
void* physicsWorld_vtable[16] = {nullptr};
}

// ─────────────────────────────────────────────────────────────────────────────
// Globals of other modules
// ─────────────────────────────────────────────────────────────────────────────

namespace rage {

uint8_t g_contextStack[128] = {};               // @ 0x82604C68
extern "C" uint32_t g_mmioStoredValue = 0;      // @ 0x825E7890
extern "C" uint16_t g_phDefaultStatusId = 10;
extern "C" void* g_phGlobalState = nullptr;     // @ 0x825E788C

} // namespace rage
