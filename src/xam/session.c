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

uint32_t XFriendsCreateEnumerator(uint32_t user, uint32_t first, uint32_t count, uint32_t* bufferSize,
                                  void** enumerator)
{
    (void)user;
    (void)first;
    (void)count;
    (void)bufferSize;
    (void)enumerator;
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

int32_t XamGetExecutionId(const XEX_EXECUTION_ID** id)
{
    /* From the header of default.xex. */
    static const XEX_EXECUTION_ID s_id = {0x434C4803, 0x00000001, 0x00000001, 0x545407DF, 0, 0, 0, 0, 0};
    *id = &s_id;
    return 0;
}

uint32_t XamUserCreateStatsEnumerator(uint32_t title, int32_t isByRank, uint64_t start, uint32_t rowCount,
                                      uint32_t specCount, const XUSER_STATS_SPEC* specs, uint32_t* resultSize,
                                      void** enumerator)
{
    (void)title;
    (void)isByRank;
    (void)start;
    (void)rowCount;
    (void)specCount;
    (void)specs;
    (void)resultSize;
    (void)enumerator;
    return kErrorNotSupported;
}

uint32_t XamUserCreateAchievementEnumerator(uint32_t title, uint32_t user, uint64_t xuid, uint32_t detailFlags,
                                            uint32_t first, uint32_t count, uint32_t* bufferSize,
                                            void** enumerator)
{
    (void)title;
    (void)user;
    (void)xuid;
    (void)detailFlags;
    (void)first;
    (void)count;
    (void)bufferSize;
    (void)enumerator;
    return kErrorNotSupported;
}

uint32_t XamUserReadProfileSettings(uint32_t title, uint32_t user, uint32_t xuidCount, const uint64_t* xuids,
                                    uint32_t idCount, const uint32_t* ids, uint32_t* resultSize, void* results,
                                    XOVERLAPPED* overlapped)
{
    (void)title;
    (void)user;
    (void)xuidCount;
    (void)xuids;
    (void)idCount;
    (void)ids;
    (void)resultSize;
    (void)results;
    (void)overlapped;
    return kErrorNotSupported;
}

uint32_t XamUserWriteProfileSettings(uint32_t title, uint32_t user, uint32_t count, const void* settings,
                                     XOVERLAPPED* overlapped)
{
    (void)title;
    (void)user;
    (void)count;
    (void)settings;
    (void)overlapped;
    return kErrorNotSupported;
}
