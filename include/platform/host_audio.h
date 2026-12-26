/**
 * host_audio.h - the sound output of the host
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Its users are src/xam/audio.c, which stands for the kernel's sound driver,
 * src/platform/movies.cpp, because the Bink library plays the sound of a movie itself, and src/xam/xhv.cpp for voices.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Each has an output of its own; the platform adds them. */
typedef enum HostAudioSource {
    HOST_AUDIO_GAME,
    HOST_AUDIO_MOVIE,
    HOST_AUDIO_VOICE,                   /* what the gamers on other consoles say */
    HOST_AUDIO_SOURCE_COUNT
} HostAudioSource;

/**
 * Fills `samples` with frameCount * channelCount floats, the channels of one moment side by side. Called in the thread of the
 * output, any number of frames at a time. Channel order: front left, front right, center, low frequency, back left, back right.
 */
typedef void (*HostAudioFill)(void* context, float* samples, uint32_t frameCount);

/** Starts the output. The implementation mixes the channels down to what the device has. False: there is no output. */
bool hostAudio_Open(HostAudioSource source, uint32_t sampleRate, uint32_t channelCount, HostAudioFill fill, void* context);
/** Returns when `fill` is not running and will not be called again. */
void hostAudio_Close(HostAudioSource source);
/** For the calling thread, which prepares sound ahead of the output and has a deadline every `periodMicroseconds`. */
void hostAudio_SetThreadPriority(uint32_t periodMicroseconds);

#ifdef __cplusplus
}
#endif
