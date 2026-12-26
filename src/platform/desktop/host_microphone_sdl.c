/**
 * host_microphone_sdl.c - the microphone with SDL2
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game.
 */
#include "platform/platform.h"

#if TT_PLATFORM_DESKTOP

#include "platform/host_microphone.h"

#include <SDL2/SDL.h>
#include <stdio.h>

static SDL_AudioDeviceID s_device;      /* 0 when it is closed */
static HostMicrophoneHandler s_handler;

static void SDLCALL Record(void* userData, Uint8* stream, int size)
{
    (void)userData;
    s_handler((const int16_t*)(const void*)stream, (uint32_t)size / (uint32_t)sizeof(int16_t));
}

bool hostMicrophone_Open(HostMicrophoneHandler handler)
{
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
        return false;
    }
    SDL_AudioSpec spec;
    SDL_zero(spec);
    spec.freq = kHostMicrophoneRate;
    spec.format = AUDIO_S16SYS;
    spec.channels = 1;
    spec.samples = 256;
    spec.callback = Record;
    s_handler = handler;
    s_device = SDL_OpenAudioDevice(NULL, 1, &spec, NULL, 0);
    if (s_device == 0) {
        fprintf(stderr, "[AUDIO] microphone: %s\n", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return false;
    }
    SDL_PauseAudioDevice(s_device, 0);
    return true;
}

void hostMicrophone_Close(void)
{
    if (s_device != 0) {
        SDL_CloseAudioDevice(s_device);     /* waits for the callback */
        s_device = 0;
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
}

#endif
