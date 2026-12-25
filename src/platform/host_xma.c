/**
 * host_xma.c - decodes XMA with libavcodec
 * Rockstar Presents Table Tennis
 *
 * Not part of the original game. The only file that uses libavcodec; CMakeLists.txt looks for it and defines
 * TT_HAS_LIBAVCODEC. See docs/PLATFORMS.md about its license.
 */
#include "platform/host_xma.h"

#include "platform/host_log.h"

#if TT_HAS_LIBAVCODEC

#include <stdlib.h>
#include <string.h>

#include <libavcodec/avcodec.h>
#include <libavutil/channel_layout.h>

struct HostXma {
    AVCodecContext* context;
    AVPacket* packet;
    AVFrame* frame;
    uint32_t position;  /* what was read of the frame */
    uint32_t channelCount;
};

/* The XMAWAVEFORMAT of the console for one stream. libavcodec reads the number of streams and the channels of each. */
enum { kExtraDataSize = 28, kStreamCountAt = 4, kChannelCountAt = 8 + 17 };

HostXma* hostXma_Open(uint32_t channelCount, uint32_t sampleRate)
{
    const AVCodec* codec = avcodec_find_decoder(AV_CODEC_ID_XMA1);
    if (codec == NULL) {
        HOST_NOT_IMPLEMENTED("XMA, this libavcodec has no decoder for it");
        return NULL;
    }
    HostXma* decoder = calloc(1, sizeof(*decoder));
    if (decoder == NULL) {
        return NULL;
    }
    decoder->channelCount = channelCount;
    decoder->packet = av_packet_alloc();
    decoder->frame = av_frame_alloc();
    decoder->context = avcodec_alloc_context3(codec);
    if (decoder->packet == NULL || decoder->frame == NULL || decoder->context == NULL) {
        hostXma_Close(decoder);
        return NULL;
    }
    AVCodecContext* context = decoder->context;
    av_channel_layout_default(&context->ch_layout, (int)channelCount);
    context->sample_rate = (int)sampleRate;
    context->pkt_timebase = (AVRational){1, (int)sampleRate};
    context->block_align = HOST_XMA_PACKET_SIZE;
    context->thread_count = 1;
    context->extradata = av_mallocz(kExtraDataSize + AV_INPUT_BUFFER_PADDING_SIZE);
    if (context->extradata == NULL) {
        hostXma_Close(decoder);
        return NULL;
    }
    context->extradata_size = kExtraDataSize;
    context->extradata[kStreamCountAt] = 1;
    context->extradata[kChannelCountAt] = (uint8_t)channelCount;
    if (avcodec_open2(context, codec, NULL) < 0) {
        hostXma_Close(decoder);
        return NULL;
    }
    return decoder;
}

void hostXma_Close(HostXma* decoder)
{
    if (decoder != NULL) {
        avcodec_free_context(&decoder->context);
        av_packet_free(&decoder->packet);
        av_frame_free(&decoder->frame);
        free(decoder);
    }
}

bool hostXma_Feed(HostXma* decoder, const void* packet)
{
    if (packet == NULL) {
        return avcodec_send_packet(decoder->context, NULL) >= 0;
    }
    av_packet_unref(decoder->packet);
    if (av_new_packet(decoder->packet, HOST_XMA_PACKET_SIZE) < 0) {
        return false;
    }
    memcpy(decoder->packet->data, packet, HOST_XMA_PACKET_SIZE);
    return avcodec_send_packet(decoder->context, decoder->packet) >= 0;
}

uint32_t hostXma_Read(HostXma* decoder, float* samples, uint32_t frameCount)
{
    AVFrame* const frame = decoder->frame;
    if (decoder->position == (uint32_t)frame->nb_samples) {
        decoder->position = 0;
        if (avcodec_receive_frame(decoder->context, frame) < 0) {
            return 0;
        }
    }
    uint32_t count = (uint32_t)frame->nb_samples - decoder->position;
    if (count > frameCount) {
        count = frameCount;
    }
    for (uint32_t channel = 0; channel < decoder->channelCount; ++channel) {
        const float* const source = (const float*)frame->extended_data[channel] + decoder->position;
        for (uint32_t i = 0; i < count; ++i) {
            samples[i * decoder->channelCount + channel] = source[i];
        }
    }
    decoder->position += count;
    return count;
}

void hostXma_Reset(HostXma* decoder)
{
    avcodec_flush_buffers(decoder->context);
    av_frame_unref(decoder->frame);
    decoder->position = 0;
}

bool hostXma_IsAvailable(void)
{
    return avcodec_find_decoder(AV_CODEC_ID_XMA1) != NULL;
}

#else

bool hostXma_IsAvailable(void) { return false; }

HostXma* hostXma_Open(uint32_t channelCount, uint32_t sampleRate)
{
    (void)channelCount;
    (void)sampleRate;
    return NULL;
}

void hostXma_Close(HostXma* decoder) { (void)decoder; }
bool hostXma_Feed(HostXma* decoder, const void* packet) { (void)decoder; (void)packet; return false; }
uint32_t hostXma_Read(HostXma* decoder, float* samples, uint32_t frameCount)
{
    (void)decoder;
    (void)samples;
    (void)frameCount;
    return 0;
}
void hostXma_Reset(HostXma* decoder) { (void)decoder; }

#endif
