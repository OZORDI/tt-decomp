/**
 * voice.h - Xbox 360 voice imports
 * Rockstar Presents Table Tennis
 *
 * The host has no voice chat: a voice cannot be created. The game's code that
 * uses these functions is in src/xdk/xhv/voice_chat.c.
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef void* XVOICE_HANDLE;

/** Fails with "device not connected". @ 0x8258681C */
int32_t XamVoiceCreate(uint32_t dwUserIndex, uint32_t dwFlags, XVOICE_HANDLE* pVoiceHandle);
void XamVoiceClose(XVOICE_HANDLE hVoice);                         /* @ 0x825867EC */
/** Fails with "device not connected". @ 0x8258680C */
int32_t XamVoiceSubmitPacket(XVOICE_HANDLE hVoice, uint32_t dwCount, void* pPackets);

/** Waits for a request, or cancels it. None can be pending here. @ 0x825867FC */
uint32_t XMsgCancelIORequest(void* overlapped, uint32_t bWait);

#ifdef __cplusplus
}
#endif
