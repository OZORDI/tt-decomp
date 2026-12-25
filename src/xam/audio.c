/**
 * audio.c - Xbox 360 audio imports
 * Rockstar Presents Table Tennis
 *
 * See include/xam/audio.h. The output is platform/host_audio.h. Not yet heard in the game: the caller of
 * XAudioRegisterRenderDriverClient (0x82461350) is not translated.
 */

#include "xam/audio.h"

#include "platform/host_audio.h"

#include <stdbool.h>
#include <string.h>

static struct {
    XAUDIO_RENDER_DRIVER_CLIENT m_client;
    bool m_isRegistered;
    float m_frame[XAUDIO_FRAME_SAMPLES][XAUDIO_CHANNEL_COUNT];
    uint32_t m_position;            /* samples of m_frame that the output has taken */
    uint32_t m_changedVolumes;
} s_audio;

/** Runs in the thread of the output, which asks for any number of samples; the client makes 256 at a time. */
static void FillOutput(void* context, float* samples, uint32_t frameCount)
{
    (void)context;

    while (frameCount > 0) {
        if (s_audio.m_position == XAUDIO_FRAME_SAMPLES) {
            memset(s_audio.m_frame, 0, sizeof(s_audio.m_frame));    /* silence if nothing comes */
            s_audio.m_client.pfnCallback(s_audio.m_client.pContext);
            s_audio.m_position = 0;
        }
        const uint32_t rest = XAUDIO_FRAME_SAMPLES - s_audio.m_position;
        const uint32_t count = frameCount < rest ? frameCount : rest;
        memcpy(samples, s_audio.m_frame[s_audio.m_position], count * sizeof(s_audio.m_frame[0]));
        samples += count * XAUDIO_CHANNEL_COUNT;
        s_audio.m_position += count;
        frameCount -= count;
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
    if (s_audio.m_isRegistered) {
        return (int32_t)E_FAIL;
    }
    s_audio.m_client = *pClient;
    s_audio.m_position = XAUDIO_FRAME_SAMPLES;
    s_audio.m_changedVolumes = 3;       /* so that the client reads them once */
    if (!hostAudio_Open(HOST_AUDIO_GAME, XAUDIO_SAMPLE_RATE, XAUDIO_CHANNEL_COUNT, FillOutput, NULL)) {
        return (int32_t)E_FAIL;
    }
    s_audio.m_isRegistered = true;
    *ppDriver = &s_audio;
    return S_OK;
}

int32_t XAudioUnregisterRenderDriverClient(void* pDriver)
{
    if (pDriver != &s_audio || !s_audio.m_isRegistered) {
        return (int32_t)E_INVALIDARG;
    }
    hostAudio_Close(HOST_AUDIO_GAME);
    s_audio.m_isRegistered = false;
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
