/**
 * audio.h - Xbox 360 audio imports, implemented for the host
 * Rockstar Presents Table Tennis
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define S_OK                     0x00000000
#define E_NOTIMPL                0x80004001
#define E_FAIL                   0x80004005
#define E_INVALIDARG             0x80070057

/* The mixer's output: 48 kHz, 6 channels of 256 floats one after the other, in
 * the order front left, front right, centre, low frequency, back left, back
 * right. */
enum {
    XAUDIO_SAMPLE_RATE   = 48000,
    XAUDIO_CHANNEL_COUNT = 6,
    XAUDIO_FRAME_SAMPLES = 256
};

/** Called for each frame. It has to submit one before it returns. */
typedef struct _XAUDIO_RENDER_DRIVER_CLIENT {
    void (*pfnCallback)(void* pContext);
    void* pContext;
} XAUDIO_RENDER_DRIVER_CLIENT;

/** Always stereo. The game tests only bit 16. @ 0x8258626C */
int32_t XAudioGetSpeakerConfig(uint32_t* pdwSpeakerConfig);

/** Starts the output. There can be one client. @ 0x8258655C */
int32_t XAudioRegisterRenderDriverClient(const XAUDIO_RENDER_DRIVER_CLIENT* pClient,
                                         void** ppDriver);
int32_t XAudioUnregisterRenderDriverClient(void* pDriver);                    /* @ 0x8258656C */
int32_t XAudioSubmitRenderDriverFrame(void* pDriver, const float* pSamples);  /* @ 0x8258657C */

/* Volumes that the user sets on the console: categories 0 and 1. Always 1 here. */
int32_t XAudioGetVoiceCategoryVolume(uint32_t dwCategory, float* pfVolume);   /* @ 0x825865AC */
/** Bit n: category n has changed since the last call. @ 0x825865BC */
int32_t XAudioGetVoiceCategoryVolumeChangeMask(void* pDriver, uint32_t* pdwMask);

/* Hardware decoder for XMA sound. Not implemented: no context can be made. */
typedef void* XMACONTEXT;
int32_t XMACreateContext(XMACONTEXT* pContext);                               /* @ 0x825865DC */
void XMAReleaseContext(XMACONTEXT pContext);                                  /* @ 0x825865CC */

#ifdef __cplusplus
}
#endif
