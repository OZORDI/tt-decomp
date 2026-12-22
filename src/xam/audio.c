/**
 * audio.c - Xbox 360 audio imports on SDL2
 * Rockstar Presents Table Tennis
 *
 * See include/xam/audio.h. Not yet heard in the game: the caller of
 * XAudioRegisterRenderDriverClient (0x82461350) is not translated.
 */

#include "xam/audio.h"

#include <SDL2/SDL.h>
#include <stdio.h>
#include <string.h>

static struct {
    XAUDIO_RENDER_DRIVER_CLIENT m_client;
    SDL_AudioDeviceID m_device;     /* 0 when no client is registered */
    float m_frame[XAUDIO_FRAME_SAMPLES][XAUDIO_CHANNEL_COUNT];
    uint32_t m_changedVolumes;
} s_audio;

/** Runs in SDL's audio thread. */
static void SDLCALL FillOutput(void* userData, Uint8* stream, int size)
{
    (void)userData;

    while (size > 0) {
        const int chunk = size < (int)sizeof(s_audio.m_frame) ? size : (int)sizeof(s_audio.m_frame);
        memset(s_audio.m_frame, 0, sizeof(s_audio.m_frame));    /* silence if nothing comes */
        s_audio.m_client.pfnCallback(s_audio.m_client.pContext);
        memcpy(stream, s_audio.m_frame, (size_t)chunk);
        stream += chunk;
        size -= chunk;
    }
}

int32_t XAudioGetSpeakerConfig(uint32_t* pdwSpeakerConfig)
{
    *pdwSpeakerConfig = 1;
    return S_OK;
}

int32_t XAudioRegisterRenderDriverClient(const XAUDIO_RENDER_DRIVER_CLIENT* pClient,
                                         void** ppDriver)
{
    if (s_audio.m_device != 0) {
        return (int32_t)E_FAIL;
    }
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0) {
        fprintf(stderr, "[AUDIO] %s\n", SDL_GetError());
        return (int32_t)E_FAIL;
    }

    SDL_AudioSpec spec;
    SDL_zero(spec);
    spec.freq = XAUDIO_SAMPLE_RATE;
    spec.format = AUDIO_F32SYS;
    spec.channels = XAUDIO_CHANNEL_COUNT;
    spec.samples = XAUDIO_FRAME_SAMPLES * 2;
    spec.callback = FillOutput;

    s_audio.m_client = *pClient;
    s_audio.m_changedVolumes = 3;       /* so that the client reads them once */
    s_audio.m_device = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
    if (s_audio.m_device == 0) {
        fprintf(stderr, "[AUDIO] %s\n", SDL_GetError());
        SDL_QuitSubSystem(SDL_INIT_AUDIO);
        return (int32_t)E_FAIL;
    }
    *ppDriver = &s_audio;
    SDL_PauseAudioDevice(s_audio.m_device, 0);
    return S_OK;
}

int32_t XAudioUnregisterRenderDriverClient(void* pDriver)
{
    if (pDriver != &s_audio || s_audio.m_device == 0) {
        return (int32_t)E_INVALIDARG;
    }
    SDL_CloseAudioDevice(s_audio.m_device);     /* waits for the callback */
    s_audio.m_device = 0;
    SDL_QuitSubSystem(SDL_INIT_AUDIO);
    return S_OK;
}

int32_t XAudioSubmitRenderDriverFrame(void* pDriver, const float* pSamples)
{
    if (pDriver != &s_audio || pSamples == NULL) {
        return (int32_t)E_INVALIDARG;
    }
    for (int channel = 0; channel < XAUDIO_CHANNEL_COUNT; ++channel) {
        for (int i = 0; i < XAUDIO_FRAME_SAMPLES; ++i) {
            s_audio.m_frame[i][channel] = *pSamples++;
        }
    }
    return S_OK;
}

int32_t XAudioGetVoiceCategoryVolume(uint32_t dwCategory, float* pfVolume)
{
    (void)dwCategory;
    *pfVolume = 1.0f;
    return S_OK;
}

int32_t XAudioGetVoiceCategoryVolumeChangeMask(void* pDriver, uint32_t* pdwMask)
{
    (void)pDriver;
    *pdwMask = s_audio.m_changedVolumes;
    s_audio.m_changedVolumes = 0;
    return S_OK;
}

int32_t XMACreateContext(XMACONTEXT* pContext)
{
    *pContext = NULL;
    return (int32_t)E_NOTIMPL;
}

void XMAReleaseContext(XMACONTEXT pContext)
{
    (void)pContext;
}
