/**
 * xam_utils.c - network session helpers and launch functions
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * See src/include/xam/xam_utils.h. The voice functions that used to be here are
 * in voice_chat.c. The registration of the command line options "netassets",
 * "path", "fast", "singlebufferverts", "noclothnet", "cfgPlatform", "cfgBuild",
 * "cfgOutput" and "nodbcb" (0x8257B940 and every 0x20 bytes after it) was here
 * too, taken for static initialisers of XAM. TODO: it belongs with
 * g_pCmdArgRegistry, whose records are 20 bytes long.
 */

#include "xam/xam_utils.h"

#include "xam/input.h"
#include "xam/kernel.h"

#include <stdatomic.h>
#include <stddef.h>
#include <string.h>

void* xam_CreateEvent(void* attributes, int manualReset, int initialState, const char* name);
void* xam_6D28_g(void* attributes, int32_t initialCount, int32_t maximumCount, const char* name);
void* _crt_tls_fiber_setup(void);           /* GetCurrentThreadId @ 0x82566B78 */
void rage_DebugLog(const char* fmt, ...);   /* empty in this build @ 0x8240E6D0 */
uint32_t XamEnumerate(void* enumerator, uint32_t flags, void* buffer, uint32_t bufferSize,
                      uint32_t* itemCount, void* overlapped);
void XamLoaderLaunchTitle(const char* path, uint32_t flags);

typedef uint32_t GuestAddress;

static void* GuestPtr(GuestAddress address)
{
    return (void*)(uintptr_t)address;
}

/* ── User and session objects ────────────────────────────────────────────── */

typedef struct SessionUser {
    uint8_t m_unk000[0x24];
    int32_t m_userIndex;        /* +0x024  below 0: none */
    uint8_t m_unk028[0x24];
    uint8_t m_unk04C;           /* +0x04C */
    uint8_t m_unk04D[0x167];
    uint8_t m_unk1B4;           /* +0x1B4  flags */
} SessionUser;
_Static_assert(offsetof(SessionUser, m_unk1B4) == 0x1B4, "user layout");

/** xam_9608_g @ 0x82369608 | size: 0x60 */
bool xam_9608_g(const void* object)
{
    const SessionUser* const self = (const SessionUser*)object;
    return (self->m_userIndex < 0 && self->m_unk04C != 0) || (self->m_unk1B4 & 0x40) != 0;
}

/** xam_9758_g @ 0x82369758 | size: 0x9C */
bool xam_9758_g(const void* object, uint32_t privilege)
{
    const SessionUser* const self = (const SessionUser*)object;
    if (self->m_userIndex < 0) {
        return false;
    }
    int32_t bGranted = 0;
    if (xam_B1A8((uint32_t)self->m_userIndex, privilege, &bGranted) != ERROR_SUCCESS) {
        rage_DebugLog("Error retrieving privilege:%d", privilege);
        return false;
    }
    return bGranted != 0;
}

/** xam_F460_g @ 0x8236F460 | size: 0x20 */
bool xam_F460_g(const void* object)
{
    return (*(const uint32_t*)((const uint8_t*)object + 0x24) & 0x10000) != 0;
}

enum SessionKind { kSessionKind1 = 1, kSessionKind2 = 2 };

typedef struct NetSession {
    uint8_t      m_unk000[0x28];
    int32_t      m_state;               /* +0x028  meanings not known */
    uint8_t      m_unk02C[0x7C];
    int32_t      m_kind;                /* +0x0A8  SessionKind or another value */
    uint8_t      m_unk0AC[8];
    uint8_t      m_properties[0x100];   /* +0x0B4  PropertyList */
    uint32_t     m_slotFlags;           /* +0x1B4 */
    uint8_t      m_unk1B8[8];
    int32_t      m_recordCountA;        /* +0x1C0 */
    int32_t      m_recordCountB;        /* +0x1C4 */
    uint8_t      m_unk1C8[0x500];
    GuestAddress m_pRecordsA;           /* +0x6C8  NamedRecord */
    GuestAddress m_pRecordsB;           /* +0x6CC  NamedRecord */
    uint8_t      m_unk6D0[0x10];
    uint32_t     m_unk6E0;              /* +0x6E0 */
    uint8_t      m_unk6E4[0x6D4];
    uint8_t      m_unkDB8;              /* +0xDB8  flags, see xam_FC58 */
} NetSession;
_Static_assert(offsetof(NetSession, m_kind) == 0xA8, "session kind offset");
_Static_assert(offsetof(NetSession, m_slotFlags) == 0x1B4, "session flags offset");
_Static_assert(offsetof(NetSession, m_pRecordsA) == 0x6C8, "session records offset");
_Static_assert(offsetof(NetSession, m_unkDB8) == 0xDB8, "session layout");

/** xam_F440_g @ 0x8236F440 | size: 0x1C */
bool xam_F440_g(const void* object)
{
    return ((const NetSession*)object)->m_kind == kSessionKind1;
}

/** xam_F480 @ 0x8236F480 | size: 0x1C */
bool xam_F480(const void* object)
{
    return ((const NetSession*)object)->m_unk6E0 != 0;
}

/** xam_F4A0_g @ 0x8236F4A0 | size: 0x1C */
bool xam_F4A0_g(const void* object)
{
    return ((const NetSession*)object)->m_state == 3;
}

/** xam_F4C0_g @ 0x8236F4C0 | size: 0x1C */
bool xam_F4C0_g(const void* object)
{
    return ((const NetSession*)object)->m_state == 2;
}

/** xam_5FF8_w @ 0x82425FF8 | size: 0x1C - another class. */
bool xam_5FF8_w(const void* object)
{
    return *(const int32_t*)((const uint8_t*)object + 0x24) == 1;
}

/* ── Property lists ──────────────────────────────────────────────────────── */

/* A list of values, each an id, a type and data without padding. The whole
 * structure takes 256 bytes. */
typedef struct PropertyList {
    int32_t  m_count;           /* +0x00 */
    uint32_t m_filledMaskHigh;  /* +0x04  one 64-bit word on the console; */
    uint32_t m_filledMaskLow;   /* +0x08  bit n is set if value n is filled in */
    uint8_t  m_values[0xF4];    /* +0x0C */
} PropertyList;
_Static_assert(sizeof(PropertyList) == 0x100, "property list size");

enum { kPropertyHeaderSize = 5 };   /* id +0, type +4, data +5 */

/**
 * 0x823724B0 | size: 0xBC - size of a value. The types are those of XUSER_DATA.
 * -1 for those that a list cannot hold.
 */
static int32_t GetPropertyDataSize(uint8_t type)
{
    switch (type) {
    case 0:     /* context */
    case 1:     /* int32 */
    case 5:     /* float */
        return 4;
    case 2:     /* int64 */
    case 7:     /* date and time */
        return 8;
    default:
        rage_DebugLog("Invalid field type:%u", type);
        return -1;
    }
}

/** The value after this one, or NULL at the end of the list's memory. */
static const uint8_t* GetNextProperty(const PropertyList* self, const uint8_t* value)
{
    const uint8_t* const begin = (const uint8_t*)self;
    const uint8_t* const end = begin + sizeof(*self);
    if (value < begin || value >= end) {
        return NULL;
    }
    value += kPropertyHeaderSize + GetPropertyDataSize(value[4]);
    return value >= begin && value < end ? value : NULL;
}

/** xam_2030_g @ 0x82372030 | size: 0xAC - index of a value, or -1. */
int32_t xam_2030_g(const void* properties, uint32_t id)
{
    const PropertyList* const self = (const PropertyList*)properties;
    const int32_t count = self != NULL ? self->m_count : 0;
    const uint8_t* value = self != NULL ? self->m_values : NULL;

    /* The original goes on reading at address 0 when the values run out. */
    for (int32_t i = 0; i < count && value != NULL; ++i) {
        uint32_t valueId;
        memcpy(&valueId, value, sizeof(valueId));
        if (valueId == id) {
            return i;
        }
        value = GetNextProperty(self, value);
    }
    return -1;
}

/** xam_1F78_g @ 0x82371F78 | size: 0x60 - true if a value has not been filled in. */
bool xam_1F78_g(const void* properties, int32_t index)
{
    const PropertyList* const self = (const PropertyList*)properties;
    if (index < 0 || self == NULL || index >= self->m_count) {
        return false;
    }
    const uint64_t filledMask = (uint64_t)self->m_filledMaskHigh << 32 | self->m_filledMaskLow;
    return index >= 64 || (filledMask >> index & 1) == 0;
}

/** xam_2560_g @ 0x82372560 | size: 0xA0 - a value with its header, or NULL. */
const void* xam_2560_g(const void* properties, int32_t index)
{
    const PropertyList* const self = (const PropertyList*)properties;
    if (index < 0 || self == NULL || index >= self->m_count) {
        return NULL;
    }
    const uint8_t* value = self->m_values;
    for (; index > 0 && value != NULL; --index) {
        value = GetNextProperty(self, value);
    }
    return value;
}

/* ── Session flags ───────────────────────────────────────────────────────── */

/* As in the Xbox SDK. */
enum SessionCreateFlags {
    kCreateHost            = 0x001,
    kCreateUsesPresence    = 0x002,
    kCreateUsesStats       = 0x004,
    kCreateUsesMatchmaking = 0x008,
    kCreateUsesArbitration = 0x010,
    kCreateUsesPeerNetwork = 0x020,
    kCreateNoInvites       = 0x100,
    kCreateNoPresenceJoin  = 0x200,
    kCreateNoLateJoin      = 0x400
};

/** True if the game type context (0x800A) of Xbox Live is "ranked", which is 0. */
static bool IsRanked(const void* properties)
{
    enum { kContextGameType = 0x800A };

    const int32_t index = xam_2030_g(properties, kContextGameType);
    const uint8_t* const value =
        xam_1F78_g(properties, index) ? NULL : (const uint8_t*)xam_2560_g(properties, index);
    if (value == NULL) {
        return false;   /* the original reads address 0 here */
    }
    uint32_t gameType;
    memcpy(&gameType, value + kPropertyHeaderSize, sizeof(gameType));
    return gameType == 0;
}

/** xam_FB20_g @ 0x8236FB20 | size: 0x134 */
uint32_t xam_FB20_g(int32_t sessionKind, const void* properties, uint32_t slotFlags, bool bRanked)
{
    bRanked = bRanked || IsRanked(properties);

    uint32_t flags;
    if (sessionKind == kSessionKind1) {
        flags = kCreateUsesPresence | kCreateUsesStats | kCreateUsesMatchmaking |
                kCreateUsesPeerNetwork;
        if (bRanked || (slotFlags & 0x02) != 0) {
            flags |= kCreateUsesArbitration;
        }
        if ((slotFlags & 0x04) != 0) {
            flags &= ~(uint32_t)kCreateUsesMatchmaking;
        }
        if ((slotFlags & 0x08) != 0) {
            flags &= ~(uint32_t)kCreateUsesPresence;
        } else {
            flags |= (slotFlags & 0x10) != 0 ? kCreateNoInvites : 0;
            flags |= (slotFlags & 0x20) != 0 ? kCreateNoPresenceJoin : 0;
        }
        flags |= (slotFlags & 0x40) != 0 ? kCreateNoLateJoin : 0;
    } else if (sessionKind == kSessionKind2) {
        flags = kCreateUsesPeerNetwork;
    } else {
        flags = kCreateUsesPresence | kCreateNoInvites | kCreateNoPresenceJoin | kCreateNoLateJoin;
    }
    return (slotFlags & 0x01) != 0 ? flags | kCreateUsesStats
                                   : flags & ~(uint32_t)kCreateUsesStats;
}

/** xam_FC58 @ 0x8236FC58 | size: 0x74 */
uint32_t xam_FC58(const void* session)
{
    const NetSession* const self = (const NetSession*)session;
    uint32_t flags = xam_FB20_g(self->m_kind, self->m_properties, self->m_slotFlags,
                                (self->m_unkDB8 & 0x20) != 0);
    if ((self->m_unkDB8 & 0x80) != 0) {
        flags |= kCreateHost;
    }
    if ((self->m_unkDB8 & 0x08) != 0) {
        flags |= kCreateUsesArbitration;
    }
    return flags;
}

/* ── Named records of a session ──────────────────────────────────────────── */

enum { kNamedRecordSize = 40 };     /* starts with the name */

static int32_t FindRecord(GuestAddress records, int32_t count, const char* name)
{
    const char* const names = (const char*)GuestPtr(records);
    for (int32_t i = 0; i < count; ++i) {
        if (strcmp(name, names + (size_t)i * kNamedRecordSize) == 0) {
            return i;
        }
    }
    return -1;
}

/** xam_F2D8_g @ 0x8236F2D8 | size: 0x80 - true if the first array has the name. */
bool xam_F2D8_g(const void* session, const char* name)
{
    const NetSession* const self = (const NetSession*)session;
    return FindRecord(self->m_pRecordsA, self->m_recordCountA, name) >= 0;
}

/** SinglesNetworkClient_F358_g @ 0x8236F358 | size: 0x80 - true if the second has it. */
bool SinglesNetworkClient_F358_g(const void* session, const char* name)
{
    const NetSession* const self = (const NetSession*)session;
    return FindRecord(self->m_pRecordsB, self->m_recordCountB, name) >= 0;
}

/** xam_00A0_g @ 0x823700A0 | size: 0x108 - index in the first array, else in the second, or -1. */
int32_t xam_00A0_g(const void* session, const char* name)
{
    const NetSession* const self = (const NetSession*)session;
    const int32_t index = FindRecord(self->m_pRecordsA, self->m_recordCountA, name);
    return index >= 0 ? index : FindRecord(self->m_pRecordsB, self->m_recordCountB, name);
}

/** xam_01A8_g @ 0x823701A8 | size: 0x98 - the record with a name, or NULL. */
void* xam_01A8_g(const void* session, const char* name)
{
    const NetSession* const self = (const NetSession*)session;
    GuestAddress records;
    if (xam_F2D8_g(session, name)) {
        records = self->m_pRecordsA;
    } else if (SinglesNetworkClient_F358_g(session, name)) {
        records = self->m_pRecordsB;
    } else {
        return NULL;
    }
    return (uint8_t*)GuestPtr(records) + xam_00A0_g(session, name) * kNamedRecordSize;
}

/* ── Asynchronous task ───────────────────────────────────────────────────── */

/* A lock its owner can take several times. */
typedef struct RecursiveLock {
    uint32_t m_owner;               /* +0x00  thread id, 0xFFFFFFFF when free */
    int32_t  m_depth;               /* +0x04 */
    _Atomic uint32_t m_bTaken;      /* +0x08 */
} RecursiveLock;

/**
 * sysMemSimpleAllocator_7EA8_p44 @ 0x82187EA8 | size: 0xB8
 *
 * Takes the lock if it is free or already held by this thread. The name is
 * wrong: this has nothing to do with the allocator.
 */
bool sysMemSimpleAllocator_7EA8_p44(void* lock)
{
    RecursiveLock* const self = (RecursiveLock*)lock;
    const uint32_t threadId = (uint32_t)(uintptr_t)_crt_tls_fiber_setup();

    if (self->m_owner != threadId) {
        uint32_t expected = 0;
        if (!atomic_compare_exchange_strong(&self->m_bTaken, &expected, 1)) {
            return false;
        }
        self->m_owner = threadId;
    }
    ++self->m_depth;
    return true;
}

typedef struct AsyncTask {
    GuestAddress  m_vtable;         /* +0x00 */
    uint32_t      m_semaphore;      /* +0x04  handle */
    uint32_t      m_event;          /* +0x08  handle */
    GuestAddress  m_pUnk0C;         /* +0x0C */
    GuestAddress  m_pUnk10;         /* +0x10 */
    uint8_t       m_unk14;          /* +0x14  flags in the top two bits */
    RecursiveLock m_lock;           /* +0x18 */
    uint8_t       m_flags;          /* +0x24  0x80: the result, see xam_1978_wrh */
} AsyncTask;
_Static_assert(offsetof(AsyncTask, m_lock) == 0x18, "task lock offset");
_Static_assert(offsetof(AsyncTask, m_flags) == 0x24, "task flags offset");

/**
 * xam_52F8_g @ 0x823752F8 | size: 0x98 - base class constructor
 *
 * The original builds the two pointers with 0x82121B00, which matters only for
 * objects inside a resource that is being loaded, and then clears them.
 */
void* xam_52F8_g(void* task)
{
    AsyncTask* const self = (AsyncTask*)task;
    self->m_vtable = 0x82069FB0u;
    self->m_pUnk0C = 0;
    self->m_pUnk10 = 0;
    self->m_unk14 &= 0x3F;
    self->m_semaphore = (uint32_t)(uintptr_t)xam_6D28_g(NULL, 1, 1, NULL);
    self->m_event = (uint32_t)(uintptr_t)xam_CreateEvent(NULL, 1, 1, NULL);
    return self;
}

/** xam_18A0_fw @ 0x823718A0 | size: 0x5C - constructor of the derived class. */
void* xam_18A0_fw(void* task)
{
    AsyncTask* const self = (AsyncTask*)xam_52F8_g(task);
    self->m_vtable = 0x820680F4u;
    self->m_lock.m_owner = 0xFFFFFFFFu;
    self->m_lock.m_depth = 0;
    self->m_lock.m_bTaken = 0;
    self->m_flags &= 0x3F;
    return self;
}

/** xam_1978_wrh @ 0x82371978 | size: 0x68 - reads flag 0x80, or 0 if the lock is taken. */
uint32_t xam_1978_wrh(void* task)
{
    AsyncTask* const self = (AsyncTask*)task;
    if (!sysMemSimpleAllocator_7EA8_p44(&self->m_lock)) {
        return 0;
    }
    const uint32_t result = self->m_flags >> 7;
    if (--self->m_lock.m_depth == 0) {
        self->m_lock.m_owner = 0xFFFFFFFFu;
        atomic_store_explicit(&self->m_lock.m_bTaken, 0, memory_order_release);
    }
    return result;
}

/* ── XAM library ─────────────────────────────────────────────────────────── */

/** XEnumerate @ 0x82567948 | size: 0x18 */
uint32_t xam_7948_g(void* enumerator, void* buffer, uint32_t bufferSize, uint32_t* itemCount,
                    void* overlapped)
{
    return XamEnumerate(enumerator, 0, buffer, bufferSize, itemCount, overlapped);
}

/**
 * XUserCheckPrivilege @ 0x8257B1A8 | size: 0x90
 *
 * On a console with a system older than 2.0.2411 the original first refuses
 * users that are only signed in locally. A userIndex of 255 means any user.
 */
uint32_t xam_B1A8(uint32_t userIndex, uint32_t privilege, int32_t* pResult)
{
    enum { kAnyUser = 255, kErrorNotLoggedOn = 1245 };

    if (XamGetSystemVersion() < 0x20096B00u) {
        const uint32_t first = userIndex == kAnyUser ? 0 : userIndex;
        const uint32_t last = userIndex == kAnyUser ? 3 : userIndex;
        for (uint32_t i = first; i <= last; ++i) {
            if (XamUserGetSigninState(i) == eXUserSigninState_SignedInLocally) {
                *pResult = 0;
                return kErrorNotLoggedOn;
            }
        }
    }
    return XamUserCheckPrivilege(userIndex, privilege, pResult);
}

/**
 * XLaunchNewImage @ 0x82569010 | size: 0x8C
 *
 * Two names stand for places in the system. Does not return.
 */
void xam_9010_h(const char* path, uint32_t flags)
{
    if (path != NULL) {
        if (strcmp(path, "XLNI_DET_MEDIA") == 0) {
            flags |= 2;
            path = NULL;
        } else if (strcmp(path, "XLNI_DASH_ARCADE") == 0) {
            flags |= 0x100;
            path = NULL;
        }
    }
    XamLoaderLaunchTitle(path, flags);
}

/** XShowDirtyDiscErrorUI @ 0x825670E0 | size: 0x1C - does not return. */
void xam_70E0(uint32_t userIndex)
{
    XamShowDirtyDiscErrorUI(userIndex);
    xam_9010_h(NULL, 0);
}
