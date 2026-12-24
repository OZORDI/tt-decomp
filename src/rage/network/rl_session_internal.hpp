/**
 * rl_session_internal.hpp — what the files of rlSession share
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "xam/session.h"
#include "xam/xapi.h"

extern "C" {
extern "C" void rage_DebugLog(const char* format, ...);
const char* XOnlineGetErrorName(int error);   // @ 0x82373810
}

namespace rage {

/** Writes the error of a call to the debug output. Inlined in the original. */
inline void LogSessionError(const char* function, uint32_t result, const XOVERLAPPED* overlapped) {
    const char* name = XOnlineGetErrorName(static_cast<int>(XGetOverlappedExtendedError(overlapped)));
    rage_DebugLog("%s:%d/0x%x:%s", function, result, XGetOverlappedExtendedError(overlapped), name);
}

/** Checks a call that was not given an XOVERLAPPED. Inlined in the original. */
inline bool CheckSessionResult(const char* function, uint32_t result) {
    if (result != 0) {
        LogSessionError(function, result, nullptr);
        return false;
    }
    return true;
}

/** Checks a call that may go on in the background. Inlined in the original. */
inline bool CheckSessionStarted(const char* function, uint32_t result, const XOVERLAPPED* overlapped) {
    if (result != 0 && result != kErrorIoPending && result != kErrorIoIncomplete) {
        LogSessionError(function, result, overlapped);
        return false;
    }
    return true;
}

/** A call goes on in the background. Inlined in the original. */
inline bool IsPendingResult(uint32_t result) {
    return result == kErrorIoPending || result == kErrorIoIncomplete;
}

/** Clears the state of a call and gives it an event, which is made the first time. Inlined in the original. */
inline void PrepareOverlapped(XOVERLAPPED& overlapped, void*& event) {
    overlapped = {};
    if (event == nullptr) {
        event = xam_CreateEvent(nullptr, 0, 0, nullptr);
    }
    overlapped.hEvent = event;
}

/** Gives a call five seconds to end before its object is used for something else. Inlined in the original. */
inline void WaitForPendingCall(void* event) {
    constexpr uint32_t kTimeoutMs = 5000;
    sysThread_WaitTimeout(event, kTimeoutMs);
}

inline const char* GetLocationName(bool isLocal) { return isLocal ? "Local" : "Remote"; }

inline void CloseSessionHandle(uint32_t handle) {
    sysIpcHandle_Close(reinterpret_cast<void*>(static_cast<uintptr_t>(handle)));
}

} // namespace rage
