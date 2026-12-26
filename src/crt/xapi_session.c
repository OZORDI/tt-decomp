/**
 * xapi_session.c - sessions, contexts and statistics
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * Part of the console's XAPI library. Each function packs its arguments into a structure and sends
 * it to the part of the system that is connected to Xbox Live. See xam/session.h.
 */

#include "xam/session.h"

#include "xam/input.h"
#include "xam/kernel.h"
#include "xam/voice.h"
#include "xam/xapi.h"

#include <stddef.h>

enum {
    kSuccess               = 0,
    kErrorInvalidParameter = 87,
    kErrorMoreSpaceNeeded  = 122,     /* ERROR_INSUFFICIENT_BUFFER */
    kErrorFunctionFailed   = 1627,
    kUserCount             = 4,
    kLiveApp               = 0xFB
};

/* Messages of kLiveApp. */
enum {
    kSetContext          = 0xB0006,
    kSetProperty         = 0xB0007,
    kWriteAchievements   = 0xB0008,
    kSessionCreate       = 0xB0010,
    kSessionDelete       = 0xB0011,
    kSessionJoin         = 0xB0012,
    kSessionLeave        = 0xB0013,
    kSessionStart        = 0xB0014,
    kSessionEnd          = 0xB0015,
    kSessionModify       = 0xB0018,
    kSessionArbitrate    = 0xB001A,
    kSessionSearch       = 0xB001C,
    kReadStats           = 0xB0021,
    kSessionWriteStats   = 0xB0025
};

/** Starts a request, and waits for it if there is no XOVERLAPPED. Inlined in the original. */
static uint32_t SendRequest(uint32_t message, XOVERLAPPED* overlapped, void* arguments, uint32_t size)
{
    if (XMsgStartIORequest(kLiveApp, message, overlapped, arguments, size) < 0) {
        return kErrorFunctionFailed;
    }
    if (overlapped != NULL) {
        return kErrorIoPending;
    }
    return GetLastError() != 0 ? kErrorFunctionFailed : kSuccess;
}

/** Inlined in the original. */
static int IsGuestXuid(uint64_t xuid)
{
    const uint32_t kind = (uint32_t)(xuid >> 48);
    return (kind & 0xF) == 9 && (kind & 0xC0) != 0;
}

/** True if a combination of XSESSION_CREATE flags makes sense. Inlined in the original. */
static int AreFlagsValid(uint32_t flags)
{
    const uint32_t restrictions = flags & (XSESSION_CREATE_INVITES_DISABLED |
                                           XSESSION_CREATE_JOIN_VIA_PRESENCE_DISABLED |
                                           XSESSION_CREATE_JOIN_IN_PROGRESS_DISABLED);
    if ((flags & ~0x173Fu) != 0) {
        return 0;
    }
    if ((flags & XSESSION_CREATE_USES_MATCHMAKING) != 0 &&
        (flags & XSESSION_CREATE_USES_PEER_NETWORK) == 0) {
        return 0;
    }
    if ((flags & XSESSION_CREATE_USES_ARBITRATION) != 0 && (flags & XSESSION_CREATE_USES_STATS) == 0) {
        return 0;
    }
    if ((flags & XSESSION_CREATE_HOST) != 0 &&
        (flags & (XSESSION_CREATE_USES_STATS | XSESSION_CREATE_USES_MATCHMAKING |
                  XSESSION_CREATE_USES_PEER_NETWORK)) == 0) {
        return 0;
    }
    if (restrictions != 0) {
        if ((flags & (XSESSION_CREATE_USES_PRESENCE | XSESSION_CREATE_USES_MATCHMAKING)) == 0) {
            return 0;
        }
        if ((flags & XSESSION_CREATE_USES_PRESENCE) == 0 &&
            restrictions != (flags & XSESSION_CREATE_JOIN_IN_PROGRESS_DISABLED)) {
            return 0;
        }
    }
    return 1;
}

/** XSessionCreate @ 0x82569D40 | size: 0x190 */
uint32_t XSessionCreate(uint32_t flags, uint32_t user, uint32_t publicSlots, uint32_t privateSlots,
                        uint64_t* nonce, XSESSION_INFO* info, XOVERLAPPED* overlapped, uint32_t* handle)
{
    struct {
        void* session;
        uint32_t flags, publicSlots, privateSlots, user;
        XSESSION_INFO* info;
        uint64_t* nonce;
    } arguments;

    if (user >= kUserCount || info == NULL || nonce == NULL || handle == NULL) {
        return kErrorInvalidParameter;
    }
    *handle = 0xFFFFFFFFu;
    if (!AreFlagsValid(flags)) {
        return kErrorInvalidParameter;
    }

    uint32_t result = XamSessionCreateHandle(handle);
    if (result != kSuccess) {
        return result;
    }
    void* session = NULL;
    result = XamSessionRefObjByHandle(*handle, &session);
    if (result != kSuccess) {
        return result;
    }
    arguments.session = session;
    arguments.flags = flags;
    arguments.publicSlots = publicSlots;
    arguments.privateSlots = privateSlots;
    arguments.user = user;
    arguments.info = info;
    arguments.nonce = nonce;
    result = SendRequest(kSessionCreate, overlapped, &arguments, sizeof(arguments));
    if (result != kErrorIoPending && result != kSuccess) {
        sysIpcHandle_Close((void*)(uintptr_t)*handle);
        *handle = 0;
    }
    return result;
}

/** Sends a message whose first argument is the session. Inlined in the original. */
static uint32_t SendToSession(uint32_t handle, uint32_t message, XOVERLAPPED* overlapped,
                              void* arguments, uint32_t size)
{
    void* session;
    uint32_t result = XamSessionRefObjByHandle(handle, &session);
    if (result == kSuccess) {
        *(void**)arguments = session;
        result = SendRequest(message, overlapped, arguments, size);
        ObDereferenceObject(session);
    }
    return result;
}

/** XSessionModify @ 0x82569ED0 | size: 0xA0 */
uint32_t XSessionModify(uint32_t handle, uint32_t flags, uint32_t publicSlots, uint32_t privateSlots,
                        XOVERLAPPED* overlapped)
{
    struct {
        void* session;
        uint32_t flags, publicSlots, privateSlots;
    } arguments = {NULL, flags, publicSlots, privateSlots};
    return SendToSession(handle, kSessionModify, overlapped, &arguments, sizeof(arguments));
}

/** Arguments of the messages that start, end and delete a session. */
typedef struct SessionArguments {
    void* session;
    uint32_t flags;
    uint64_t nonce;
} SessionArguments;

/** XSessionDelete @ 0x82569F70 | size: 0xB0 */
uint32_t XSessionDelete(uint32_t handle, XOVERLAPPED* overlapped)
{
    SessionArguments arguments = {NULL, 0, 0};
    return SendToSession(handle, kSessionDelete, overlapped, &arguments, sizeof(arguments));
}

/** Arguments of the messages about members. One of the two lists is NULL. */
typedef struct MemberArguments {
    void* session;
    uint32_t count;
    const uint64_t* xuids;
    const uint32_t* users;
    const uint32_t* usePrivateSlots;
} MemberArguments;

/** XSessionJoinLocal @ 0x8256A020 | size: 0xA8 */
uint32_t XSessionJoinLocal(uint32_t handle, uint32_t count, const uint32_t* users,
                           const uint32_t* usePrivateSlots, XOVERLAPPED* overlapped)
{
    MemberArguments arguments = {NULL, count, NULL, users, usePrivateSlots};
    return SendToSession(handle, kSessionJoin, overlapped, &arguments, sizeof(arguments));
}

/** XSessionJoinRemote @ 0x8256A0C8 | size: 0xA8 */
uint32_t XSessionJoinRemote(uint32_t handle, uint32_t count, const uint64_t* xuids,
                            const uint32_t* usePrivateSlots, XOVERLAPPED* overlapped)
{
    MemberArguments arguments = {NULL, count, xuids, NULL, usePrivateSlots};
    return SendToSession(handle, kSessionJoin, overlapped, &arguments, sizeof(arguments));
}

/** XSessionLeaveLocal @ 0x8256A170 | size: 0xA8 */
uint32_t XSessionLeaveLocal(uint32_t handle, uint32_t count, const uint32_t* users,
                            XOVERLAPPED* overlapped)
{
    MemberArguments arguments = {NULL, count, NULL, users, NULL};
    return SendToSession(handle, kSessionLeave, overlapped, &arguments, sizeof(arguments));
}

/** XSessionLeaveRemote @ 0x8256A218 | size: 0xA8 */
uint32_t XSessionLeaveRemote(uint32_t handle, uint32_t count, const uint64_t* xuids,
                             XOVERLAPPED* overlapped)
{
    MemberArguments arguments = {NULL, count, xuids, NULL, NULL};
    return SendToSession(handle, kSessionLeave, overlapped, &arguments, sizeof(arguments));
}

/** XSessionArbitrationRegister @ 0x8256A2C0 | size: 0xD8 */
uint32_t XSessionArbitrationRegister(uint32_t handle, uint32_t flags, uint64_t nonce,
                                     uint32_t* resultSize, XSESSION_REGISTRATION_RESULTS* results,
                                     XOVERLAPPED* overlapped)
{
    enum { kMinResultSize = 0x44, kMaxResultSize = 0x624, kTimeoutSeconds = 300 };

    if (results == NULL || *resultSize <= kMinResultSize) {
        *resultSize = kMaxResultSize;
        return kErrorMoreSpaceNeeded;
    }
    struct {
        void* session;
        uint32_t flags;
        uint64_t nonce;
        uint32_t timeout, resultSize;
        XSESSION_REGISTRATION_RESULTS* results;
    } arguments = {NULL, flags, nonce, kTimeoutSeconds, *resultSize, results};
    return SendToSession(handle, kSessionArbitrate, overlapped, &arguments, sizeof(arguments));
}

/** XSessionStart @ 0x8256A398 | size: 0x98 */
uint32_t XSessionStart(uint32_t handle, uint32_t flags, XOVERLAPPED* overlapped)
{
    SessionArguments arguments = {NULL, flags, 0};
    return SendToSession(handle, kSessionStart, overlapped, &arguments, sizeof(arguments));
}

/** XSessionEnd @ 0x8256A430 | size: 0xB0 */
uint32_t XSessionEnd(uint32_t handle, XOVERLAPPED* overlapped)
{
    SessionArguments arguments = {NULL, 0, 0};
    return SendToSession(handle, kSessionEnd, overlapped, &arguments, sizeof(arguments));
}

/** XSessionSearchEx @ 0x8256A4E0 | size: 0xF8 */
uint32_t XSessionSearchEx(uint32_t procedure, uint32_t user, uint32_t resultCount, uint32_t userCount,
                          uint16_t propertyCount, uint16_t contextCount, const XUSER_PROPERTY* properties,
                          const XUSER_CONTEXT* contexts, uint32_t* resultSize,
                          XSESSION_SEARCHRESULT_HEADER* results,
                          XOVERLAPPED* overlapped)
{
    /* Sizes of a result without and with all of its properties. */
    enum { kHeaderSize = 8, kMinSize = 0x5C, kMaxSize = 0x52E };
    static const int32_t kResultsTooLarge = (int32_t)0x80155207;

    if (*resultSize >= resultCount * kMinSize + kHeaderSize && results != NULL) {
        struct {
            uint32_t procedure, user, resultCount;
            uint16_t propertyCount, contextCount;
            const void* properties;
            const void* contexts;
            uint32_t resultSize;
            void* results;
            uint32_t userCount;
        } arguments = {procedure, user, resultCount, propertyCount, contextCount,
                       properties, contexts, *resultSize, results, userCount};
        results->dwSearchResults = 0;
        const int32_t status = XMsgStartIORequest(kLiveApp, kSessionSearch, overlapped, &arguments,
                                                  sizeof(arguments));
        if (status >= 0) {
            if (overlapped != NULL) {
                return kErrorIoPending;
            }
            return GetLastError() != 0 ? kErrorFunctionFailed : kSuccess;
        }
        if (status != kResultsTooLarge) {
            return kErrorFunctionFailed;
        }
    }
    *resultSize = resultCount * kMaxSize + kHeaderSize;
    return kErrorMoreSpaceNeeded;
}

/** XSessionWriteStats @ 0x8256A5D8 | size: 0xC0. Ignores guests of a gamer. */
uint32_t XSessionWriteStats(uint32_t handle, uint64_t xuid, uint32_t viewCount, const void* views,
                            XOVERLAPPED* overlapped)
{
    if (IsGuestXuid(xuid)) {
        return kSuccess;
    }
    struct {
        void* session;
        uint64_t xuid;
        uint32_t viewCount;
        const void* views;
    } arguments = {NULL, xuid, viewCount, views};
    return SendToSession(handle, kSessionWriteStats, overlapped, &arguments, sizeof(arguments));
}

/** XUserSetContext @ 0x8257B0E0 | size: 0x58 */
void XUserSetContext(uint32_t user, uint32_t context, uint32_t value)
{
    struct {
        uint32_t user;
        uint64_t xuid;
        uint32_t context, value;
    } arguments = {user, 0, context, value};
    XMsgStartIORequest(kLiveApp, kSetContext, NULL, &arguments, sizeof(arguments));
}

/** XUserSetProperty @ 0x8257B138 | size: 0x60 */
void XUserSetProperty(uint32_t user, uint32_t property, uint32_t size, const void* value)
{
    struct {
        uint32_t user;
        uint64_t xuid;
        uint32_t property, size;
        const void* value;
    } arguments = {user, 0, property, size, value};
    XMsgStartIORequest(kLiveApp, kSetProperty, NULL, &arguments, sizeof(arguments));
}

/** XUserReadStats @ 0x8257B238 | size: 0xE8 */
uint32_t XUserReadStats(uint32_t title, uint32_t xuidCount, const uint64_t* xuids, uint32_t specCount,
                        const XUSER_STATS_SPEC* specs, uint32_t* resultSize, void* results,
                        XOVERLAPPED* overlapped)
{
    /* Sizes of the parts of the results: on the console 8, 0x10, 0x34 and 0x1C. */
    enum {
        kHeaderSize = sizeof(XUSER_STATS_READ_RESULTS),
        kViewSize = sizeof(XUSER_STATS_VIEW),
        kRowSize = sizeof(XUSER_STATS_ROW) + 4,
        kColumnSize = sizeof(XUSER_STATS_COLUMN) + 4
    };

    uint32_t size = (xuidCount * kRowSize + kViewSize) * specCount + kHeaderSize;
    for (uint32_t i = 0; i < specCount; ++i) {
        size += specs[i].dwNumColumnIds * xuidCount * kColumnSize;
    }
    if (size > *resultSize) {
        *resultSize = size;
        return kErrorMoreSpaceNeeded;
    }
    struct {
        uint32_t title, xuidCount;
        const uint64_t* xuids;
        uint32_t specCount;
        const XUSER_STATS_SPEC* specs;
        uint32_t resultSize;
        void* results;
    } arguments = {title, xuidCount, xuids, specCount, specs, *resultSize, results};
    return SendRequest(kReadStats, overlapped, &arguments, sizeof(arguments));
}

/** XUserAwardGamerPicture @ 0x8257B3E0 | size: 0x18 */
uint32_t XUserAwardGamerPicture(uint32_t user, uint32_t picture, uint32_t reserved, XOVERLAPPED* overlapped)
{
    enum { kSmallPicture = 0x20000, kLargePicture = 0x10000 };

    (void)reserved;
    return XamWriteGamerTile(user, 0, picture | kSmallPicture, picture | kLargePicture, 1, overlapped);
}

/** CheckTitle @ 0x8257B738 | size: 0x64. Another title can only be asked about if it has the same publisher. */
static uint32_t CheckTitle(uint32_t title)
{
    enum { kPublisherShift = 16 };

    if (title == 0) {
        return kSuccess;
    }
    const XEX_EXECUTION_ID* id;
    if (XamGetExecutionId(&id) < 0 || id->dwTitleId >> kPublisherShift != title >> kPublisherShift) {
        return kErrorFunctionFailed;
    }
    return kSuccess;
}

/** XUserCreateStatsEnumeratorByRank @ 0x8257B320 | size: 0x60 */
uint32_t XUserCreateStatsEnumeratorByRank(uint32_t title, uint32_t firstRank, uint32_t rowCount, uint32_t specCount,
                                          const XUSER_STATS_SPEC* specs, uint32_t* resultSize, void** enumerator)
{
    const uint32_t error = CheckTitle(title);
    return error != kSuccess ? error
                             : XamUserCreateStatsEnumerator(title, 1, firstRank, rowCount, specCount, specs,
                                                            resultSize, enumerator);
}

/** XUserCreateStatsEnumeratorByXuid @ 0x8257B380 | size: 0x60 */
uint32_t XUserCreateStatsEnumeratorByXuid(uint32_t title, uint64_t xuid, uint32_t rowCount, uint32_t specCount,
                                          const XUSER_STATS_SPEC* specs, uint32_t* resultSize, void** enumerator)
{
    const uint32_t error = CheckTitle(title);
    return error != kSuccess ? error
                             : XamUserCreateStatsEnumerator(title, 0, xuid, rowCount, specCount, specs, resultSize,
                                                            enumerator);
}

/** XUserWriteAchievements @ 0x8257B060 | size: 0x80 */
uint32_t XUserWriteAchievements(uint32_t count, const XUSER_ACHIEVEMENT* achievements, XOVERLAPPED* overlapped)
{
    struct {
        uint32_t count;
        const XUSER_ACHIEVEMENT* achievements;
    } arguments = {count, achievements};
    return SendRequest(kWriteAchievements, overlapped, &arguments, sizeof(arguments));
}

/** XUserCreateAchievementEnumerator @ 0x8257B3F8 | size: 0x88 */
uint32_t XUserCreateAchievementEnumerator(uint32_t title, uint32_t user, uint64_t xuid, uint32_t detailFlags,
                                          uint32_t first, uint32_t count, uint32_t* bufferSize, void** enumerator)
{
    const uint32_t error = CheckTitle(title);
    if (error != kSuccess) {
        return error;
    }
    if (IsGuestXuid(xuid)) {
        return kErrorInvalidParameter;
    }
    return XamUserCreateAchievementEnumerator(title, user, xuid, detailFlags, first, count, bufferSize, enumerator);
}

/** XUserReadProfileSettings @ 0x8257B7A0 | size: 0x68 */
uint32_t XUserReadProfileSettings(uint32_t title, uint32_t user, uint32_t idCount, const uint32_t* ids,
                                  uint32_t* resultSize, void* results, XOVERLAPPED* overlapped)
{
    const uint32_t error = CheckTitle(title);
    return error != kSuccess ? error
                             : XamUserReadProfileSettings(title, user, 0, NULL, idCount, ids, resultSize, results,
                                                          overlapped);
}

/** XUserReadProfileSettingsByXuid @ 0x8257B808 | size: 0x70 */
uint32_t XUserReadProfileSettingsByXuid(uint32_t title, uint32_t requestor, uint32_t xuidCount, const uint64_t* xuids,
                                        uint32_t idCount, const uint32_t* ids, uint32_t* resultSize, void* results,
                                        XOVERLAPPED* overlapped)
{
    const uint32_t error = CheckTitle(title);
    return error != kSuccess ? error
                             : XamUserReadProfileSettings(title, requestor, xuidCount, xuids, idCount, ids,
                                                          resultSize, results, overlapped);
}

/** XUserWriteProfileSettings @ 0x8257B878 | size: 0x48. The original does nothing with the xuid it asks for. */
uint32_t XUserWriteProfileSettings(uint32_t user, uint32_t count, const void* settings, XOVERLAPPED* overlapped)
{
    enum { kLocalAndOnline = 3 };

    uint64_t xuid;
    XamUserGetXUID(user, kLocalAndOnline, &xuid);
    return XamUserWriteProfileSettings(0, user, count, settings, overlapped);
}

/** XUserGetXUID @ 0x8257B480 | size: 0x50 */
uint32_t XUserGetXUID(uint32_t user, uint64_t* xuid)
{
    enum { kAnyType = 7, kFacilityWin32 = 0x70000 };

    const uint32_t result = XamUserGetXUID(user, kAnyType, xuid);
    if ((int32_t)result >= 0) {
        return kSuccess;
    }
    return (result & 0x1FFF0000) == kFacilityWin32 ? result & 0xFFFF : kErrorFunctionFailed;
}

/** XCancelOverlapped @ 0x8257B4D0 | size: 0x24 */
uint32_t XCancelOverlapped(XOVERLAPPED* overlapped)
{
    XMsgCancelIORequest(overlapped, 1);
    return kSuccess;
}
