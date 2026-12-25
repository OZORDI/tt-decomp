/**
 * host_xma.h - decodes XMA, the compressed sound of the console
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. Most waves of the sound banks are XMA, for which the console has a decoder in hardware.
 * The host's is src/platform/host_xma.c, on top of libavcodec; a build without that library is silent.
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum {
    HOST_XMA_PACKET_SIZE = 2048,    /* bytes */
    HOST_XMA_FRAME_SAMPLES = 512,   /* samples of each channel that one frame of the data holds */
    HOST_XMA_MAX_CHANNELS = 2       /* of one stream */
};

typedef struct HostXma HostXma;

/** False: this program was built without a decoder. */
bool     hostXma_IsAvailable(void);
/** Null: there is no decoder. */
HostXma* hostXma_Open(uint32_t channelCount, uint32_t sampleRate);
void     hostXma_Close(HostXma* decoder);

/** Gives the decoder the next packet, HOST_XMA_PACKET_SIZE bytes. A null packet: the data has ended. */
bool     hostXma_Feed(HostXma* decoder, const void* packet);
/**
 * Decodes what was fed. `samples` has room for frameCount * channelCount numbers, the channels of one moment side by side.
 * Returns how many moments it wrote; 0 when the decoder needs another packet.
 */
uint32_t hostXma_Read(HostXma* decoder, float* samples, uint32_t frameCount);
/** Before a packet that does not follow the last one. */
void     hostXma_Reset(HostXma* decoder);

#ifdef __cplusplus
}
#endif
