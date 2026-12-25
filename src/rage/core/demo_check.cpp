/**
 * demo_check.cpp — demos that only run with a certain file on a memory card
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The shell uses it if the program gives it a text, which the finished game does not.
 */

#include "demo_check.hpp"

#include <cstddef>
#include <cstdint>
#include <cstring>

#include "rage/rage_string.h"
#include "xam/content.h"
#include "xam/xapi.h"

extern "C" void rage_DebugLog(const char* format, ...);      // @ 0x8240E6D0, prints in a debug build

/** PrintUnauthorizedDemo @ 0x82410820 | size: 0x4 — the function until the shell sets its own. */
static void PrintUnauthorizedDemo(const char* message) {
    rage_DebugLog(message);
}

void (*g_onUnauthorizedDemo)(const char* message) = PrintUnauthorizedDemo;      // @ 0x825C2AD8

namespace {

constexpr uint32_t kAnyUser = 0xFE;
constexpr uint32_t kSuccess = 0;
constexpr uint32_t kAccessDenied = 5;
constexpr uint32_t kInvalidName = 0x7B;
constexpr uint32_t kMaxPackages = 16;
const char kRoot[] = "save";

/** Scramble @ 0x82410828 | size: 0xD8 — every byte depends on its place and on the two next to it. */
void Scramble(int8_t* data, int length) {
    for (int i = 0; i < length; ++i) {
        int value = i / 5 - i * 77 % 13 + data[i] + 61;
        if (i > 0) {
            value += data[i - 1];
        }
        if (i < length - 1) {
            value -= data[i + 1] / 2;
        }
        data[i] = static_cast<int8_t>(value + value / 255);
    }
}

/** Copies as much of the text as fits. */
template <size_t Size> void CopyText(char (&destination)[Size], const char* text) {
    size_t length = 0;
    for (; length < Size - 1 && text[length] != '\0'; ++length) {
        destination[length] = text[length];
    }
    destination[length] = '\0';
}

/** Appends as much of the text as fits. */
template <size_t Size> void AppendText(char (&destination)[Size], const char* text) {
    size_t length = std::strlen(destination);
    for (; length < Size - 1 && *text != '\0'; ++length) {
        destination[length] = *text++;
    }
    destination[length] = '\0';
}

bool HasScrambledText(void* file, const char* path, const char* text) {
    const uint32_t size = static_cast<uint32_t>(std::strlen(text) + 1);
    char* const content = static_cast<char*>(__builtin_alloca(size));
    char* const expected = static_cast<char*>(__builtin_alloca(size));
    uint32_t bytesRead = 0;
    if (ReadFile(file, content, size, &bytesRead, nullptr) == 0 || bytesRead != size) {
        rage_DebugLog("Could not read the file[%s]", path);
        return false;
    }
    rage_snprintf(expected, size, text);
    Scramble(reinterpret_cast<int8_t*>(expected), static_cast<int>(size));
    return std::memcmp(content, expected, size) == 0;
}

bool IsAuthorized(const XCONTENT_DATA& package, const char* text) {
    const uint32_t error = XContentCreate(kAnyUser, kRoot, &package, 3, nullptr, nullptr, nullptr);
    if (error != kSuccess) {
        rage_DebugLog(error == kAccessDenied  ? "User must be signed in."
                      : error == kInvalidName ? "Invalid root save name."
                                              : "Could not create the content package.");
        return false;
    }
    char path[0x2A];
    CopyText(path, kRoot);
    AppendText(path, ":\\");
    AppendText(path, package.szFileName);
    bool isAuthorized = false;
    void* const file = CreateFile(path, kGenericRead, kFileShareRead, nullptr, kOpenExisting, kFileAttributeNormal,
                                  nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        rage_DebugLog("Could not create the file[%s]", path);
    } else {
        isAuthorized = HasScrambledText(file, path, text);
        if (isAuthorized) {
            rage_DebugLog("Authorization code OK");
        }
        sysIpcHandle_Close(file);
    }
    XContentClose(kRoot, nullptr);
    return isAuthorized;
}

}  // namespace

/** CheckDemoAuthorization @ 0x82410420 | size: 0x400 */
void CheckDemoAuthorization(const char* text, const char* packageName) {
    bool isAuthorized = false;
    uint32_t bufferSize;
    void* enumerator;
    if (XContentCreateEnumerator(kAnyUser, 0, 3, 0, kMaxPackages, &bufferSize, &enumerator) == kSuccess) {
        XCONTENT_DATA packages[kMaxPackages];
        uint32_t count = 0;
        if (XEnumerate(enumerator, packages, bufferSize, &count, nullptr) == kSuccess) {
            for (uint32_t i = 0; i < count && !isAuthorized; ++i) {
                if (std::strcmp(packageName, packages[i].szFileName) == 0) {
                    isAuthorized = IsAuthorized(packages[i], text);
                }
            }
        }
        sysIpcHandle_Close(enumerator);
    }
    if (!isAuthorized) {
        g_onUnauthorizedDemo(
            "UNAUTHORIZED demo copy.\n\nPlease insert an authorized memory card into Slot 1\nand reboot.");
        for (volatile bool isStopped = true; isStopped;) {
            // The program ends here.
        }
    }
}
