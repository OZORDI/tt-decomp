/**
 * voice.c - Xbox 360 voice imports, not available on the host
 * Rockstar Presents Table Tennis
 */

#include "xam/voice.h"

#include <stddef.h>

int32_t XamVoiceCreate(uint32_t dwUserIndex, uint32_t dwFlags, XVOICE_HANDLE* pVoiceHandle)
{
    (void)dwUserIndex;
    (void)dwFlags;
    *pVoiceHandle = NULL;
    return (int32_t)0x8007048Fu;    /* HRESULT of ERROR_DEVICE_NOT_CONNECTED */
}

void XamVoiceClose(XVOICE_HANDLE hVoice)
{
    (void)hVoice;
}

int32_t XamVoiceSubmitPacket(XVOICE_HANDLE hVoice, uint32_t dwCount, void* pPackets)
{
    (void)hVoice;
    (void)dwCount;
    (void)pPackets;
    return (int32_t)0x8007048Fu;    /* HRESULT of ERROR_DEVICE_NOT_CONNECTED */
}

uint32_t XMsgCancelIORequest(void* overlapped, uint32_t bWait)
{
    (void)overlapped;
    (void)bWait;
    return 0;
}
