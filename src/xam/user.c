/**
 * user.c - the players that are signed in to the console, on the host
 * Rockstar Presents Table Tennis
 *
 * User 0 is always signed in locally, nobody else is, and nobody is signed in to Xbox Live. His id and settings are in
 * the file player1.txt of the folder for saved data. See include/xam/input.h and include/xam/session.h.
 */

#include "xam/input.h"

#include "kernel_object.h"
#include "overlapped.h"
#include "platform/host_files.h"
#include "platform/host_input.h"
#include "xam/session.h"
#include "xam/xapi.h"

#include <inttypes.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { kUserCount = kHostPadCount };

/* ── The file of the player ──────────────────────────────────────────────── */

/* The name is not that of the account on this computer: other players see it in a match over the network. */
static const char kUserName[] = "Player 1";

typedef struct ProfileSetting {
    uint32_t m_id;
    int32_t m_value;
    bool m_isStored;                    /* false: the value of a new profile */
} ProfileSetting;

/* What the game reads and writes, see GamerSettings. The values of a new profile are those of xenia's user_profile.cc. */
static ProfileSetting s_settings[] = {
    { XPROFILE_OPTION_CONTROLLER_VIBRATION, 3, false },     /* on */
    { XPROFILE_OPTION_VOICE_MUTED, 0, false },
    { XPROFILE_OPTION_VOICE_THRU_SPEAKERS, 0, false },
    { XPROFILE_OPTION_VOICE_VOLUME, 100, false },
    { XPROFILE_GAMER_DIFFICULTY, 0, false },                /* normal */
};
enum { kSettingCount = sizeof(s_settings) / sizeof(s_settings[0]) };

static pthread_mutex_t s_mutex = PTHREAD_MUTEX_INITIALIZER;     /* for all variables of this file */
static bool s_isLoaded;
static uint64_t s_xuid;

static ProfileSetting* FindSetting(uint32_t id)
{
    for (int i = 0; i < kSettingCount; ++i) {
        if (s_settings[i].m_id == id) {
            return &s_settings[i];
        }
    }
    return NULL;
}

/** Writes a new file first, so that a crash cannot destroy the old one. */
static bool StoreProfileLocked(void)
{
    const char* const folder = hostFiles_GetSavedDataFolder();
    char path[1024];
    char newPath[1024];
    snprintf(path, sizeof(path), "%s/player1.txt", folder);
    snprintf(newPath, sizeof(newPath), "%s/player1.new", folder);
    mkdir(hostFiles_GetCacheFolder(), 0777);
    mkdir(folder, 0777);
    FILE* const file = fopen(newPath, "w");
    if (file == NULL) {
        fprintf(stderr, "[host] the player's settings cannot be written to \"%s\"\n", newPath);
        return false;
    }
    fprintf(file, "xuid %016" PRIx64 "\n", s_xuid);
    for (int i = 0; i < kSettingCount; ++i) {
        if (s_settings[i].m_isStored) {
            fprintf(file, "setting %08" PRIx32 " %" PRId32 "\n", s_settings[i].m_id, s_settings[i].m_value);
        }
    }
    const bool isWritten = ferror(file) == 0;
    return fclose(file) == 0 && isWritten && rename(newPath, path) == 0;
}

/** An id of a local user, 0xE000 and 48 bits. They are random, because two players in a local network need different ones. */
static uint64_t MakeXuid(void)
{
    uint64_t bits = 0;
    FILE* const source = fopen("/dev/urandom", "rb");
    if (source != NULL) {
        if (fread(&bits, sizeof(bits), 1, source) != 1) {
            bits = 0;
        }
        fclose(source);
    }
    if (bits == 0) {
        bits = GetTickCount();
    }
    return 0xE000000000000000u | (bits & 0xFFFFFFFFFFFFu) | 1;
}

static void LoadProfileLocked(void)
{
    if (s_isLoaded) {
        return;
    }
    s_isLoaded = true;

    char path[1024];
    snprintf(path, sizeof(path), "%s/player1.txt", hostFiles_GetSavedDataFolder());
    FILE* const file = fopen(path, "r");
    if (file != NULL) {
        char line[128];
        while (fgets(line, sizeof(line), file) != NULL) {
            uint64_t xuid;
            uint32_t id;
            int32_t value;
            if (sscanf(line, "xuid %" SCNx64, &xuid) == 1) {
                s_xuid = xuid;
            } else if (sscanf(line, "setting %" SCNx32 " %" SCNd32, &id, &value) == 2) {
                ProfileSetting* const setting = FindSetting(id);
                if (setting != NULL) {
                    setting->m_value = value;
                    setting->m_isStored = true;
                }
            }
        }
        fclose(file);
    }
    if (s_xuid >> 48 != 0xE000) {
        s_xuid = MakeXuid();
        StoreProfileLocked();
    }
}

/* ── Users ───────────────────────────────────────────────────────────────── */

static bool IsSignedIn(uint32_t userIndex)
{
    return userIndex == 0;
}

uint32_t XamUserGetXUID(uint32_t dwUserIndex, uint32_t dwTypes, uint64_t* pXuid)
{
    (void)dwTypes;
    if (dwUserIndex >= kUserCount || pXuid == NULL) {
        return ERROR_INVALID_PARAMETER;
    }
    if (!IsSignedIn(dwUserIndex)) {
        *pXuid = 0;
        return ERROR_NO_SUCH_USER;
    }
    pthread_mutex_lock(&s_mutex);
    LoadProfileLocked();
    *pXuid = s_xuid;
    pthread_mutex_unlock(&s_mutex);
    return ERROR_SUCCESS;
}

uint32_t XamUserGetSigninState(uint32_t dwUserIndex)
{
    return IsSignedIn(dwUserIndex) ? eXUserSigninState_SignedInLocally : eXUserSigninState_NotSignedIn;
}

uint32_t XamUserGetName(uint32_t dwUserIndex, char* pchName, uint32_t cchName)
{
    if (dwUserIndex >= kUserCount || pchName == NULL || cchName == 0) {
        return ERROR_INVALID_PARAMETER;
    }
    snprintf(pchName, cchName, "%s", IsSignedIn(dwUserIndex) ? kUserName : "");
    return IsSignedIn(dwUserIndex) ? ERROR_SUCCESS : ERROR_NO_SUCH_USER;
}

uint32_t XamUserCheckPrivilege(uint32_t dwUserIndex, uint32_t dwPrivilege, int32_t* pfResult)
{
    (void)dwUserIndex;
    (void)dwPrivilege;
    *pfResult = 0;
    return ERROR_NOT_LOGGED_ON;
}

/* ── Settings ────────────────────────────────────────────────────────────── */

uint32_t XamUserReadProfileSettings(uint32_t title, uint32_t user, uint32_t xuidCount, const uint64_t* xuids,
                                    uint32_t idCount, const uint32_t* ids, uint32_t* resultSize, void* results,
                                    XOVERLAPPED* overlapped)
{
    enum { kErrorInsufficientBuffer = 122 };

    (void)title;
    (void)xuids;
    if (user >= kUserCount || idCount == 0 || ids == NULL || resultSize == NULL) {
        return ERROR_INVALID_PARAMETER;
    }
    if (xuidCount != 0) {
        return ERROR_NOT_SUPPORTED;     /* only Xbox Live knows the settings of other players */
    }
    if (!IsSignedIn(user)) {
        return ERROR_NO_SUCH_USER;
    }
    const uint32_t size =
        (uint32_t)(sizeof(XUSER_READ_PROFILE_SETTING_RESULT) + idCount * sizeof(XUSER_PROFILE_SETTING));
    if (results == NULL || *resultSize < size) {
        *resultSize = size;
        return kErrorInsufficientBuffer;
    }

    XUSER_READ_PROFILE_SETTING_RESULT* const list = (XUSER_READ_PROFILE_SETTING_RESULT*)results;
    XUSER_PROFILE_SETTING* const values = (XUSER_PROFILE_SETTING*)(list + 1);
    memset(results, 0, size);
    list->dwSettingsLen = idCount;
    list->pSettings = values;
    pthread_mutex_lock(&s_mutex);
    LoadProfileLocked();
    for (uint32_t i = 0; i < idCount; ++i) {
        const ProfileSetting* const setting = FindSetting(ids[i]);
        values[i].dwUserIndex = user;
        values[i].dwSettingId = ids[i];
        if (setting != NULL) {
            values[i].source = setting->m_isStored ? XSOURCE_TITLE : XSOURCE_DEFAULT;
            values[i].type = XUSER_DATA_TYPE_INT32;
            values[i].nData = setting->m_value;
        }
    }
    pthread_mutex_unlock(&s_mutex);
    return FinishOverlapped(overlapped, ERROR_SUCCESS, 0);
}

uint32_t XamUserWriteProfileSettings(uint32_t title, uint32_t user, uint32_t count, const void* settings,
                                     XOVERLAPPED* overlapped)
{
    enum { kErrorWriteFault = 29 };

    (void)title;
    if (user >= kUserCount || count == 0 || settings == NULL) {
        return ERROR_INVALID_PARAMETER;
    }
    if (!IsSignedIn(user)) {
        return ERROR_NO_SUCH_USER;
    }
    const XUSER_PROFILE_SETTING* const values = (const XUSER_PROFILE_SETTING*)settings;
    for (uint32_t i = 0; i < count; ++i) {
        if (FindSetting(values[i].dwSettingId) == NULL || values[i].type != XUSER_DATA_TYPE_INT32) {
            return ERROR_INVALID_PARAMETER;
        }
    }

    pthread_mutex_lock(&s_mutex);
    LoadProfileLocked();
    for (uint32_t i = 0; i < count; ++i) {
        ProfileSetting* const setting = FindSetting(values[i].dwSettingId);
        setting->m_value = values[i].nData;
        setting->m_isStored = true;
    }
    const bool isStored = StoreProfileLocked();
    pthread_mutex_unlock(&s_mutex);
    return FinishOverlapped(overlapped, isStored ? ERROR_SUCCESS : kErrorWriteFault, 0);
}

/* ── Notifications ───────────────────────────────────────────────────────── */

enum { kSystemUiChanged = 9 };          /* XN_SYS_UI, 1 while a screen of the system is open */

/** What a listener has not been told yet. Nobody waits for the handles, so they are always signalled. */
typedef struct Listener {
    struct Listener* m_pNext;
    uint64_t m_areas;                   /* a bit for each group of notifications */
    bool m_isUiOpen;                    /* what the listener knows */
} Listener;

static Listener* s_pFirstListener;
static bool s_isUiOpen;
static uint32_t s_uiCloseTime;

static void DestroyListener(void* data)
{
    pthread_mutex_lock(&s_mutex);
    for (Listener** link = &s_pFirstListener; *link != NULL; link = &(*link)->m_pNext) {
        if (*link == data) {
            *link = (*link)->m_pNext;
            break;
        }
    }
    pthread_mutex_unlock(&s_mutex);
    free(data);
}

void* XamNotifyCreateListener(uint64_t qwAreas, uint32_t dwMaxVersion)
{
    (void)dwMaxVersion;
    Listener* const listener = (Listener*)calloc(1, sizeof(Listener));
    if (listener == NULL) {
        return NULL;
    }
    listener->m_areas = qwAreas;
    pthread_mutex_lock(&s_mutex);
    listener->m_isUiOpen = s_isUiOpen;
    listener->m_pNext = s_pFirstListener;
    s_pFirstListener = listener;
    pthread_mutex_unlock(&s_mutex);

    HANDLE handle;
    return KernelObject_Open(KERNEL_OBJECT_LISTENER, listener, DestroyListener, &handle) >= 0 ? handle : NULL;
}

/** XNotifyCreateListener @ 0x825670A8 | size: 0x8 */
void* XNotifyCreateListener(uint64_t qwAreas)
{
    return XamNotifyCreateListener(qwAreas, 0);
}

int32_t XNotifyGetNext(void* hListener, uint32_t dwMsgFilter, uint32_t* pdwId, uint32_t* pParam)
{
    enum { kSystemArea = 1 };

    void* object;
    Listener* const listener = (Listener*)KernelObject_GetData(hListener, KERNEL_OBJECT_LISTENER, &object);
    if (listener == NULL) {
        return 0;
    }
    pthread_mutex_lock(&s_mutex);
    if (s_isUiOpen && (int32_t)(GetTickCount() - s_uiCloseTime) >= 0) {
        s_isUiOpen = false;
    }
    const bool isTold = (listener->m_areas & kSystemArea) != 0 && listener->m_isUiOpen != s_isUiOpen &&
                        (dwMsgFilter == 0 || dwMsgFilter == kSystemUiChanged);
    if (isTold) {
        listener->m_isUiOpen = s_isUiOpen;
        *pdwId = kSystemUiChanged;
        *pParam = s_isUiOpen;
    }
    pthread_mutex_unlock(&s_mutex);
    ObDereferenceObject(object);
    return isTold;
}

/**
 * There is no other account that could be chosen. The game waits until the screen has opened and closed again, so it is
 * told just that, as if the player had left it without signing in.
 */
uint32_t XamShowSigninUI(uint32_t cPanes, uint32_t dwFlags)
{
    enum { kOpenTime = 250 };           /* milliseconds: longer than any picture takes */

    (void)cPanes;
    (void)dwFlags;
    fprintf(stderr, "[XAM] nobody else can sign in on this computer, and there is no Xbox Live\n");
    pthread_mutex_lock(&s_mutex);
    s_isUiOpen = true;
    s_uiCloseTime = GetTickCount() + kOpenTime;
    pthread_mutex_unlock(&s_mutex);
    return ERROR_SUCCESS;
}
