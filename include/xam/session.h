/**
 * xam/session.h — sessions, contexts and statistics of the Xbox SDK
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * All functions return an error code of Windows, 0 for success. With an XOVERLAPPED they only start
 * the operation and return kErrorIoPending.
 */
#pragma once

#include <stdint.h>

#include "xam/content.h"
#include "xam/network.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Flags of a session. */
enum {
    XSESSION_CREATE_HOST                      = 0x001,
    XSESSION_CREATE_USES_PRESENCE             = 0x002,
    XSESSION_CREATE_USES_STATS                = 0x004,
    XSESSION_CREATE_USES_MATCHMAKING          = 0x008,
    XSESSION_CREATE_USES_ARBITRATION          = 0x010,
    XSESSION_CREATE_USES_PEER_NETWORK         = 0x020,
    XSESSION_CREATE_SOCIAL_MATCHMAKING_ALLOWED = 0x080,
    XSESSION_CREATE_INVITES_DISABLED          = 0x100,
    XSESSION_CREATE_JOIN_VIA_PRESENCE_DISABLED = 0x200,
    XSESSION_CREATE_JOIN_IN_PROGRESS_DISABLED = 0x400
};

/** What another console needs to reach a session. */
typedef struct XSESSION_INFO {
    XNKID  sessionID;            /* +0x00 */
    XNADDR hostAddress;          /* +0x08 */
    XNKEY  keyExchangeKey;       /* +0x2C */
} XSESSION_INFO;

/** An invitation to a session that a user has accepted. */
typedef struct XINVITE_INFO {
    uint64_t xuidInvitee;        /* +0x00 */
    uint64_t xuidInviter;        /* +0x08 */
    uint32_t dwTitleID;          /* +0x10 */
    XSESSION_INFO hostInfo;      /* +0x14 */
    int32_t fFromGameInvite;     /* +0x50  0: joined through the list of friends */
} XINVITE_INFO;

/** A gamer that takes part in an arbitrated match. */
typedef struct XSESSION_REGISTRANT {
    uint64_t qwMachineID;        /* +0x00 */
    uint32_t bTrustworthiness;   /* +0x08 */
    uint32_t bNumUsers;          /* +0x0C */
    uint64_t* rgUsers;           /* +0x10 */
} XSESSION_REGISTRANT;

typedef struct XSESSION_REGISTRATION_RESULTS {
    uint32_t wNumRegistrants;               /* +0x00 */
    XSESSION_REGISTRANT* rgRegistrants;     /* +0x04 */
} XSESSION_REGISTRATION_RESULTS;

/** A value of a user. `type` is one of rage::rlSchema::Type. */
typedef struct XUSER_PROPERTY {
    uint32_t dwPropertyId;       /* +0x00 */
    struct {
        uint8_t type;            /* +0x08 */
        union {
            int32_t nData;
            int64_t i64Data;
            float fData;
            struct {
                uint32_t cbData;            /* +0x10 */
                const uint16_t* pwszData;   /* +0x14 */
            } string;
        } data;                  /* +0x10 */
    } value;
} XUSER_PROPERTY;

typedef struct XUSER_CONTEXT {
    uint32_t dwContextId;        /* +0x00 */
    uint32_t dwValue;            /* +0x04 */
} XUSER_CONTEXT;

/** A session that XSessionSearchEx has found, 0x5C bytes. */
typedef struct XSESSION_SEARCHRESULT {
    XSESSION_INFO info;                    /* +0x00 */
    uint32_t dwOpenPublicSlots;            /* +0x3C */
    uint32_t dwOpenPrivateSlots;           /* +0x40 */
    uint32_t dwFilledPublicSlots;          /* +0x44 */
    uint32_t dwFilledPrivateSlots;         /* +0x48 */
    uint32_t cProperties;                  /* +0x4C */
    uint32_t cContexts;                    /* +0x50 */
    const XUSER_PROPERTY* pProperties;     /* +0x54 */
    const XUSER_CONTEXT* pContexts;        /* +0x58 */
} XSESSION_SEARCHRESULT;

typedef struct XSESSION_SEARCHRESULT_HEADER {
    uint32_t dwSearchResults;              /* +0x00 */
    const XSESSION_SEARCHRESULT* pResults; /* +0x04 */
} XSESSION_SEARCHRESULT_HEADER;

/** The columns to read from a leaderboard. */
typedef struct XUSER_STATS_SPEC {
    uint32_t dwViewId;           /* +0x00 */
    uint32_t dwNumColumnIds;     /* +0x04 */
    uint16_t rgwColumnIds[64];   /* +0x08 */
} XUSER_STATS_SPEC;

uint32_t XSessionCreate(uint32_t flags, uint32_t user, uint32_t publicSlots, uint32_t privateSlots,
                        uint64_t* nonce, XSESSION_INFO* info, XOVERLAPPED* overlapped,
                        uint32_t* handle);                                        /* @ 0x82569D40 */
/** The flags and slots replace those given to XSessionCreate. @ 0x82569ED0 */
uint32_t XSessionModify(uint32_t handle, uint32_t flags, uint32_t publicSlots, uint32_t privateSlots,
                        XOVERLAPPED* overlapped);
uint32_t XSessionDelete(uint32_t handle, XOVERLAPPED* overlapped);                /* @ 0x82569F70 */
uint32_t XSessionJoinLocal(uint32_t handle, uint32_t count, const uint32_t* users,
                           const uint32_t* usePrivateSlots, XOVERLAPPED* overlapped);  /* @ 0x8256A020 */
uint32_t XSessionJoinRemote(uint32_t handle, uint32_t count, const uint64_t* xuids,
                            const uint32_t* usePrivateSlots, XOVERLAPPED* overlapped); /* @ 0x8256A0C8 */
uint32_t XSessionLeaveLocal(uint32_t handle, uint32_t count, const uint32_t* users,
                            XOVERLAPPED* overlapped);                             /* @ 0x8256A170 */
uint32_t XSessionLeaveRemote(uint32_t handle, uint32_t count, const uint64_t* xuids,
                             XOVERLAPPED* overlapped);                            /* @ 0x8256A218 */
uint32_t XSessionArbitrationRegister(uint32_t handle, uint32_t flags, uint64_t nonce,
                                     uint32_t* resultSize, XSESSION_REGISTRATION_RESULTS* results,
                                     XOVERLAPPED* overlapped);                    /* @ 0x8256A2C0 */
uint32_t XSessionStart(uint32_t handle, uint32_t flags, XOVERLAPPED* overlapped); /* @ 0x8256A398 */
uint32_t XSessionEnd(uint32_t handle, XOVERLAPPED* overlapped);                   /* @ 0x8256A430 */
/** Looks for sessions on Xbox Live. `results` starts with their count. @ 0x8256A4E0 */
uint32_t XSessionSearchEx(uint32_t procedure, uint32_t user, uint32_t resultCount, uint32_t userCount,
                          uint16_t propertyCount, uint16_t contextCount, const XUSER_PROPERTY* properties,
                          const XUSER_CONTEXT* contexts, uint32_t* resultSize,
                          XSESSION_SEARCHRESULT_HEADER* results,
                          XOVERLAPPED* overlapped);
uint32_t XSessionWriteStats(uint32_t handle, uint64_t xuid, uint32_t viewCount, const void* views,
                            XOVERLAPPED* overlapped);                             /* @ 0x8256A5D8 */

void XUserSetContext(uint32_t user, uint32_t context, uint32_t value);            /* @ 0x8257B0E0 */
void XUserSetProperty(uint32_t user, uint32_t property, uint32_t size, const void* value);
                                                                                  /* @ 0x8257B138 */
uint32_t XUserReadStats(uint32_t title, uint32_t xuidCount, const uint64_t* xuids, uint32_t specCount,
                        const XUSER_STATS_SPEC* specs, uint32_t* resultSize, void* results,
                        XOVERLAPPED* overlapped);                                 /* @ 0x8257B238 */
uint32_t XUserGetXUID(uint32_t user, uint64_t* xuid);                             /* @ 0x8257B480 */
/** TODO: not decompiled. @ 0x82569BC0 */
uint32_t XInviteGetAcceptedInfo(uint32_t user, XINVITE_INFO* info);
/** Waits for a cancelled operation to end. @ 0x8257B4D0 */
uint32_t XCancelOverlapped(XOVERLAPPED* overlapped);

/* ── imports ─────────────────────────────────────────────────────────────── */

/** Sends a request to a part of the system. Negative if it fails. @ 0x825860EC */
int32_t XMsgStartIORequest(uint32_t app, uint32_t message, XOVERLAPPED* overlapped, void* arguments,
                           uint32_t argumentSize);
uint32_t XamSessionCreateHandle(uint32_t* handle);                                /* @ 0x8258678C */
uint32_t XamSessionRefObjByHandle(uint32_t handle, void** object);                /* @ 0x8258677C */

#ifdef __cplusplus
}
#endif
