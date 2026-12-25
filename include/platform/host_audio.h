/**
 * host_audio.h - the sound output of the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. src/xam/audio.c, which stands for the kernel's sound driver, is the only user.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Fills `samples` with frameCount * channelCount floats, the channels of one moment side by side. Called in the thread of the
 * output, any number of frames at a time. Channel order: front left, front right, center, low frequency, back left, back right.
 */
typedef void (*HostAudioFill)(void* context, float* samples, uint32_t frameCount);

/** Starts the output. The implementation mixes the channels down to what the device has. False: there is no output. */
bool hostAudio_Open(uint32_t sampleRate, uint32_t channelCount, HostAudioFill fill, void* context);
/** Returns when `fill` is not running and will not be called again. */
void hostAudio_Close(void);

#ifdef __cplusplus
}
#endif
