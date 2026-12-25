/**
 * host_audio_sdl.c - sound output with SDL2
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Also used on macOS until src/platform/apple has its own.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP || TT_PLATFORM_MACOS

#include "platform/host_audio.h"

#include <SDL2/SDL.h>
#include <stdio.h>

static struct {
    SDL_AudioDeviceID m_device;     /* 0 when it is closed */
    uint32_t m_channelCount;
    HostAudioFill m_fill;
    void* m_context;
} s_output;

static void SDLCALL FillOutput(void* userData, Uint8* stream, int size)
{
    (void)userData;
    s_output.m_fill(s_output.m_context, (float*)(void*)stream,
                    (uint32_t)size / (uint32_t)(s_output.m_channelCount * sizeof(float)));
}

bool hostAudio_Open(uint32_t sampleRate, uint32_t channelCount, HostAudioFill fill, void* context)
{
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
        fprintf(stderr, "[AUDIO] %s\n", SDL_GetError());
        return false;
    }
    SDL_AudioSpec spec;
    SDL_zero(spec);
    spec.freq = (int)sampleRate;
    spec.format = AUDIO_F32SYS;
    spec.channels = (Uint8)channelCount;
    spec.samples = 512;
    spec.callback = FillOutput;

    s_output.m_channelCount = channelCount;
    s_output.m_fill = fill;
    s_output.m_context = context;
    s_output.m_device = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
    if (s_output.m_device == 0) {
        fprintf(stderr, "[AUDIO] %s\n", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    SDL_PauseAudioDevice(s_output.m_device, 0);
    return true;
}

void hostAudio_Close(void)
{
    if (s_output.m_device == 0) {
        return;
    }
    SDL_CloseAudioDevice(s_output.m_device);    /* waits for the callback */
    s_output.m_device = 0;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
}

#endif
