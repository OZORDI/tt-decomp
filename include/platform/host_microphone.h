/**
 * host_microphone.h - the microphone of the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The voice chat (src/xam/xhv.cpp) is the only user.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { kHostMicrophoneRate = 16000 };   /* samples per second, one channel */

/** Gets the samples in a thread of the system. */
typedef void (*HostMicrophoneHandler)(const int16_t* samples, uint32_t count);

/** Starts to record. The system may ask the player first; nothing arrives until he agrees. False: there is no microphone. */
bool hostMicrophone_Open(HostMicrophoneHandler handler);
/** The handler is not called any more afterwards. */
void hostMicrophone_Close(void);

#ifdef __cplusplus
}
#endif
