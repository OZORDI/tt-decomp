/**
 * session.c - Xbox 360 session imports
 * Rockstar Presents Table Tennis
 *
 * The host is not connected to Xbox Live: every request fails, and with it every operation on a
 * session. The game's code that sends the requests is in src/crt/xapi_session.c.
 */

#include "xam/session.h"

enum {
    kFailed           = -2147467259,   /* E_FAIL */
    kErrorNotSupported = 50
};

int32_t XMsgStartIORequest(uint32_t app, uint32_t message, XOVERLAPPED* overlapped, void* arguments,
                           uint32_t argumentSize)
{
    (void)app;
    (void)message;
    (void)overlapped;
    (void)arguments;
    (void)argumentSize;
    return kFailed;
}

uint32_t XamSessionCreateHandle(uint32_t* handle)
{
    (void)handle;
    return kErrorNotSupported;
}

uint32_t XamSessionRefObjByHandle(uint32_t handle, void** object)
{
    (void)handle;
    (void)object;
    return kErrorNotSupported;
}
