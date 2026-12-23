/**
 * session.c - Xbox 360 session imports
 * Rockstar Presents Table Tennis
 *
 * The host is not connected to Xbox Live: every request fails, and with it every operation on a
 * session. The game's code that sends the requests is in src/crt/xapi_session.c.
 */

#include "xam/session.h"

#include "xam/winsock.h"

enum {
    kFailed           = -2147467259,   /* E_FAIL */
    kErrorNotSupported = 50,
    kErrorFunctionFailed = 1627        /* what the library returns when a request fails */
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

uint32_t XInviteGetAcceptedInfo(uint32_t user, XINVITE_INFO* info)
{
    (void)user;
    (void)info;
    return kErrorFunctionFailed;
}

uint32_t XUserMuteListQuery(uint32_t user, uint64_t xuid, int32_t* isMuted)
{
    (void)user;
    (void)xuid;
    (void)isMuted;
    return kErrorFunctionFailed;
}

uint32_t XamWriteGamerTile(uint32_t user, uint32_t title, uint32_t smallPicture, uint32_t largePicture,
                           int32_t isAward, XOVERLAPPED* overlapped)
{
    (void)user;
    (void)title;
    (void)smallPicture;
    (void)largePicture;
    (void)isAward;
    (void)overlapped;
    return kErrorNotSupported;
}

uint32_t XOnlineStartup(void)
{
    WSADATA data;
    return (uint32_t)xWSAStartup(2, &data);
}

uint32_t XOnlineCleanup(void)
{
    xWSACleanup();
    return 0;
}
