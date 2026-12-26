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

#pragma pack(push, 4)
/** A friend of a user, with the names of the public headers. The game reads only the first two. */
typedef struct XONLINE_FRIEND {
    uint64_t xuid;               /* +0x00 */
    char szGamertag[16];         /* +0x08 */
    uint32_t dwFriendState;      /* +0x18 */
    XNKID sessionID;             /* +0x1C  where he plays */
    uint32_t dwTitleID;          /* +0x24 */
    uint32_t ftUserTime[2];      /* +0x28  FILETIME */
    XNKID xnkidInvite;           /* +0x30 */
    uint32_t gameinviteTime[2];  /* +0x38  FILETIME */
    uint32_t cchRichPresence;    /* +0x40 */
    uint16_t wszRichPresence[64]; /* +0x44 */
} XONLINE_FRIEND;
#pragma pack(pop)
#ifdef __cplusplus
static_assert(sizeof(XONLINE_FRIEND) == 0xC4, "a friend");
#endif

typedef struct XUSER_ACHIEVEMENT {
    uint32_t dwUserIndex;        /* +0x00 */
    uint32_t dwAchievementId;    /* +0x04 */
} XUSER_ACHIEVEMENT;

/** An achievement as XEnumerate reads it. */
typedef struct XACHIEVEMENT_DETAILS {
    uint32_t dwId;                      /* +0x00 */
    const uint16_t* pwszLabel;          /* +0x04  UTF-16, as the next two */
    const uint16_t* pwszDescription;    /* +0x08 */
    const uint16_t* pwszUnachieved;     /* +0x0C */
    uint32_t dwImageId;                 /* +0x10 */
    uint32_t dwCred;                    /* +0x14 */
    uint32_t ftAchieved[2];             /* +0x18 */
    uint32_t dwFlags;                   /* +0x20  0x20000: the user has it */
} XACHIEVEMENT_DETAILS;

/** The columns to read from a leaderboard. */
typedef struct XUSER_STATS_SPEC {
    uint32_t dwViewId;           /* +0x00 */
    uint32_t dwNumColumnIds;     /* +0x04 */
    uint16_t rgwColumnIds[64];   /* +0x08 */
} XUSER_STATS_SPEC;

typedef struct XUSER_STATS_COLUMN {
    uint16_t wColumnId;          /* +0x00 */
    struct {
        uint8_t type;            /* +0x08 */
        union {
            int32_t nData;
            int64_t i64Data;
            float fData;
        } data;                  /* +0x10 */
    } value;
} XUSER_STATS_COLUMN;

typedef struct XUSER_STATS_ROW {
    uint64_t xuid;               /* +0x00 */
    uint32_t dwRank;             /* +0x08  0: the user has no entry */
    int64_t i64Rating;           /* +0x10 */
    char szGamertag[16];         /* +0x18 */
    int32_t dwNumColumns;        /* +0x28  unsigned in the SDK */
    XUSER_STATS_COLUMN* pColumns;    /* +0x2C */
} XUSER_STATS_ROW;

/** What was read of a leaderboard. */
typedef struct XUSER_STATS_VIEW {
    uint32_t dwViewId;           /* +0x00 */
    int32_t dwTotalViewRows;     /* +0x04  unsigned in the SDK, as the next one */
    int32_t dwNumRows;           /* +0x08 */
    XUSER_STATS_ROW* pRows;      /* +0x0C */
} XUSER_STATS_VIEW;

typedef struct XUSER_STATS_READ_RESULTS {
    uint32_t dwNumViews;         /* +0x00 */
    XUSER_STATS_VIEW* pViews;    /* +0x04 */
} XUSER_STATS_READ_RESULTS;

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
/** XEnumerate then reads the rows. The first rank is 1. @ 0x8257B320 */
uint32_t XUserCreateStatsEnumeratorByRank(uint32_t title, uint32_t firstRank, uint32_t rowCount, uint32_t specCount,
                                          const XUSER_STATS_SPEC* specs, uint32_t* resultSize, void** enumerator);
/** The user is in the middle of the rows. @ 0x8257B380 */
uint32_t XUserCreateStatsEnumeratorByXuid(uint32_t title, uint64_t xuid, uint32_t rowCount, uint32_t specCount,
                                          const XUSER_STATS_SPEC* specs, uint32_t* resultSize, void** enumerator);
/** Starts Winsock; the online service starts with the first question about the player. Returns an error. @ 0x8256A6A8 */
uint32_t XOnlineStartup(void);
uint32_t XOnlineCleanup(void);                                                    /* @ 0x8256A708 */
/** Gives a user a picture of the game for his profile. @ 0x8257B3E0 */
uint32_t XUserAwardGamerPicture(uint32_t user, uint32_t picture, uint32_t reserved, XOVERLAPPED* overlapped);
/** The two pictures are the small and the large one. @ 0x8258684C */
uint32_t XamWriteGamerTile(uint32_t user, uint32_t title, uint32_t smallPicture, uint32_t largePicture,
                           int32_t isAward, XOVERLAPPED* overlapped);
uint32_t XUserGetXUID(uint32_t user, uint64_t* xuid);                             /* @ 0x8257B480 */
/** With an XOVERLAPPED the achievements are written in the background. @ 0x8257B060 */
uint32_t XUserWriteAchievements(uint32_t count, const XUSER_ACHIEVEMENT* achievements, XOVERLAPPED* overlapped);
/** XEnumerate then reads `count` achievements. An xuid of 0 stands for the user. @ 0x8257B3F8 */
uint32_t XUserCreateAchievementEnumerator(uint32_t title, uint32_t user, uint64_t xuid, uint32_t detailFlags,
                                          uint32_t first, uint32_t count, uint32_t* bufferSize, void** enumerator);
/** Settings of a gamer. The top digit is the type of the value, 1 for a number. */
enum {
    XPROFILE_OPTION_CONTROLLER_VIBRATION = 0x10040003,
    XPROFILE_OPTION_VOICE_MUTED          = 0x1004000C,
    XPROFILE_OPTION_VOICE_THRU_SPEAKERS  = 0x1004000D,
    XPROFILE_OPTION_VOICE_VOLUME         = 0x1004000E,
    XPROFILE_GAMER_DIFFICULTY            = 0x10040015
};
enum { XSOURCE_NO_VALUE, XSOURCE_DEFAULT, XSOURCE_TITLE, XSOURCE_PERMISSION_DENIED };
enum { XUSER_DATA_TYPE_INT32 = 1 };

/** The game has it as GamerSettings::Value (0x28 bytes). */
typedef struct XUSER_PROFILE_SETTING {
    uint32_t source;             /* +0x00 */
    uint32_t paddingAfterSource; /* +0x04 */
    uint32_t dwUserIndex;        /* +0x08  or an xuid */
    uint32_t xuidLow;            /* +0x0C */
    uint32_t dwSettingId;        /* +0x10 */
    uint32_t paddingAfterId;     /* +0x14 */
    uint32_t type;               /* +0x18 */
    uint32_t paddingAfterType;   /* +0x1C */
    int32_t nData;               /* +0x20 */
    uint32_t secondWord;         /* +0x24  of values with 8 bytes */
} XUSER_PROFILE_SETTING;

/** The values are behind it. */
typedef struct XUSER_READ_PROFILE_SETTING_RESULT {
    uint32_t dwSettingsLen;
    XUSER_PROFILE_SETTING* pSettings;
} XUSER_READ_PROFILE_SETTING_RESULT;

/** Gives the size of the results if they are null. @ 0x8257B7A0 */
uint32_t XUserReadProfileSettings(uint32_t title, uint32_t user, uint32_t idCount, const uint32_t* ids,
                                  uint32_t* resultSize, void* results, XOVERLAPPED* overlapped);
/** The same for users of other consoles. @ 0x8257B808 */
uint32_t XUserReadProfileSettingsByXuid(uint32_t title, uint32_t requestor, uint32_t xuidCount, const uint64_t* xuids,
                                        uint32_t idCount, const uint32_t* ids, uint32_t* resultSize, void* results,
                                        XOVERLAPPED* overlapped);
/** Only settings of the game itself can be written. @ 0x8257B878 */
uint32_t XUserWriteProfileSettings(uint32_t user, uint32_t count, const void* settings, XOVERLAPPED* overlapped);
/**
 * XEnumerate then reads one XONLINE_FRIEND for each friend. A function of the library that sends requests to
 * Xbox Live; on the host it is in src/xam/live. @ 0x82569A60
 */
uint32_t XFriendsCreateEnumerator(uint32_t user, uint32_t first, uint32_t count, uint32_t* bufferSize,
                                  void** enumerator);
/**
 * What another gamer has asked the user for. A function of the library that sends requests to Xbox Live;
 * on the host it is in src/xam/live. @ 0x82569BC0
 */
uint32_t XInviteGetAcceptedInfo(uint32_t user, XINVITE_INFO* info);
/** Whether the user has muted somebody. Also in src/xam/live. @ 0x82569CF0 */
uint32_t XUserMuteListQuery(uint32_t user, uint64_t xuid, int32_t* isMuted);
/** Waits for a cancelled operation to end. @ 0x8257B4D0 */
uint32_t XCancelOverlapped(XOVERLAPPED* overlapped);

/* ── imports ─────────────────────────────────────────────────────────────── */

/** Sends a request to a part of the system. Negative if it fails. @ 0x825860EC */
int32_t XMsgStartIORequest(uint32_t app, uint32_t message, XOVERLAPPED* overlapped, void* arguments,
                           uint32_t argumentSize);
uint32_t XamSessionCreateHandle(uint32_t* handle);                                /* @ 0x8258678C */
uint32_t XamSessionRefObjByHandle(uint32_t handle, void** object);                /* @ 0x8258677C */

/** What the header of the program says about it. */
typedef struct XEX_EXECUTION_ID {
    uint32_t dwMediaId;          /* +0x00 */
    uint32_t dwVersion;          /* +0x04 */
    uint32_t dwBaseVersion;      /* +0x08 */
    uint32_t dwTitleId;          /* +0x0C */
    uint8_t  bPlatform;          /* +0x10 */
    uint8_t  bExecutableType;    /* +0x11 */
    uint8_t  bDiscNum;           /* +0x12 */
    uint8_t  bDiscsInSet;        /* +0x13 */
    uint32_t dwSaveGameId;       /* +0x14 */
} XEX_EXECUTION_ID;
int32_t XamGetExecutionId(const XEX_EXECUTION_ID** id);                           /* @ 0x8258687C */
/** `start` is a rank or an xuid. @ 0x8258683C */
uint32_t XamUserCreateStatsEnumerator(uint32_t title, int32_t isByRank, uint64_t start, uint32_t rowCount,
                                      uint32_t specCount, const XUSER_STATS_SPEC* specs, uint32_t* resultSize,
                                      void** enumerator);
uint32_t XamUserCreateAchievementEnumerator(uint32_t title, uint32_t user, uint64_t xuid, uint32_t detailFlags,
                                            uint32_t first, uint32_t count, uint32_t* bufferSize,
                                            void** enumerator);                   /* @ 0x8258685C */
/** Without xuids the settings are those of the user. @ 0x825867BC */
uint32_t XamUserReadProfileSettings(uint32_t title, uint32_t user, uint32_t xuidCount, const uint64_t* xuids,
                                    uint32_t idCount, const uint32_t* ids, uint32_t* resultSize, void* results,
                                    XOVERLAPPED* overlapped);
uint32_t XamUserWriteProfileSettings(uint32_t title, uint32_t user, uint32_t count, const void* settings,
                                     XOVERLAPPED* overlapped);                    /* @ 0x825868EC */

#ifdef __cplusplus
}
#endif
