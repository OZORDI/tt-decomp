/**
 * host_audio_sdl.c - sound output with SDL2
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_audio.h"

#include <SDL2/SDL.h>
#include <stdio.h>

#include "../limit_peak.h"

static struct Output {
    SDL_AudioDeviceID m_device;     /* 0 when it is closed */
    uint32_t m_channelCount;
    HostAudioFill m_fill;
    void* m_context;
} s_outputs[HOST_AUDIO_SOURCE_COUNT];    /* the system adds them */

static void SDLCALL FillOutput(void* userData, Uint8* stream, int size)
{
    const struct Output* const output = (const struct Output*)userData;
    float* const samples = (float*)(void*)stream;
    const uint32_t count = (uint32_t)size / (uint32_t)sizeof(float);
    output->m_fill(output->m_context, samples, count / output->m_channelCount);
    for (uint32_t i = 0; i < count; ++i) {
        samples[i] = LimitPeak(samples[i]);
    }
}

bool hostAudio_Open(HostAudioSource source, uint32_t sampleRate, uint32_t channelCount, HostAudioFill fill, void* context)
{
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
        fprintf(stderr, "[AUDIO] %s\n", SDL_GetError());
        return false;
    }
    struct Output* const output = &s_outputs[source];
    SDL_AudioSpec spec;
    SDL_zero(spec);
    spec.freq = (int)sampleRate;
    spec.format = AUDIO_F32SYS;
    spec.channels = (Uint8)channelCount;
    spec.samples = 512;
    spec.callback = FillOutput;
    spec.userdata = output;

    output->m_channelCount = channelCount;
    output->m_fill = fill;
    output->m_context = context;
    output->m_device = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
    if (output->m_device == 0) {
        fprintf(stderr, "[AUDIO] %s\n", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    SDL_PauseAudioDevice(output->m_device, 0);
    return true;
}

void hostAudio_Close(HostAudioSource source)
{
    struct Output* const output = &s_outputs[source];
    if (output->m_device == 0) {
        return;
    }
    SDL_CloseAudioDevice(output->m_device);    /* waits for the callback */
    output->m_device = 0;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

void hostAudio_SetThreadPriority(uint32_t periodMicroseconds)
{
    (void)periodMicroseconds;
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_TIME_CRITICAL);
}

#endif
