/**
 * voice.h - Xbox 360 voice imports
 * Rockstar Presents Table Tennis
 *
 * A voice cannot be created: the host's voice chat is in src/xam/xhv.cpp. The game's code that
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

/** Ends a request at once with the error 995. @ 0x825867FC */
uint32_t XMsgCancelIORequest(void* overlapped, uint32_t bWait);

#ifdef __cplusplus
}
#endif
