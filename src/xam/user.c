/**
 * user.c - the players that are signed in to the console, on the host
 * Rockstar Presents Table Tennis
 *
 * User 0 is always signed in, nobody else is. He is the player of the host's game service if there is one
 * (platform/host_player.h) and counts as signed in to Xbox Live then; otherwise he is the local player. Each of them has
 * his own saved games, and his settings in a text file of the folder for saved data. See include/xam/input.h and
 * include/xam/session.h.
 */

#include "xam/input.h"

#include "content_drives.h"
#include "kernel_object.h"
#include "overlapped.h"
#include "platform/host_files.h"
#include "platform/host_input.h"
#include "platform/host_player.h"
#include "user.h"
#include "xam/session.h"
#include "xam/xapi.h"

#include <dirent.h>
#include <inttypes.h>
#include <pthread.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { kUserCount = kHostPadCount, kPathSize = 1024 };

/* ── Profiles ────────────────────────────────────────────────────────────── */

typedef struct ProfileSetting {
    uint32_t m_id;
    int32_t m_value;
    bool m_isStored;                    /* false: the value of a new profile */
} ProfileSetting;

/* What the game reads and writes, see GamerSettings. The values of a new profile are those of xenia's user_profile.cc. */
static const ProfileSetting kNewSettings[] = {
    { XPROFILE_OPTION_CONTROLLER_VIBRATION, 3, false },     /* on */
    { XPROFILE_OPTION_VOICE_MUTED, 0, false },
    { XPROFILE_OPTION_VOICE_THRU_SPEAKERS, 0, false },
    { XPROFILE_OPTION_VOICE_VOLUME, 100, false },
    { XPROFILE_GAMER_DIFFICULTY, 0, false },                /* normal */
};
enum { kSettingCount = sizeof(kNewSettings) / sizeof(kNewSettings[0]) };

typedef struct Profile {
    char m_fileName[24];                /* of his folder for content, and with .txt of his settings */
    char m_name[kHostPlayerNameSize];
    uint64_t m_xuid;
    bool m_isOnline;
    bool m_canPlayOnline;
    bool m_canTalk;
    bool m_wasAsked;                    /* local player: the game service has once asked him by itself */
    ProfileSetting m_settings[kSettingCount];
} Profile;

/* Other players see the name in a match over the network, so it is not that of the account on this computer. */
static const char kLocalName[] = "Player 1";
static const char kLocalFileName[] = "player1";

static pthread_mutex_t s_mutex = PTHREAD_MUTEX_INITIALIZER;     /* for all variables of this file */
static bool s_isStarted;
static Profile s_localPlayer;
static Profile s_accountPlayer;
static Profile* s_pPlayer;              /* one of them: user 0 */
static uint32_t s_accountChangeCount;   /* of the game service, when s_pPlayer was chosen */
static uint32_t s_signinCount;          /* how often another player has become user 0 */

/* The screen for signing in, see XNotifyGetNext. It stays open for longer than any picture of the game takes. */
enum { kLeastOpenTime = 250 };          /* milliseconds */
static bool s_isUiOpen;
static uint32_t s_uiCloseTime;          /* not closed before */

/* The functions that end in Locked need s_mutex. */

static ProfileSetting* FindSetting(Profile* profile, uint32_t id)
{
    for (int i = 0; i < kSettingCount; ++i) {
        if (profile->m_settings[i].m_id == id) {
            return &profile->m_settings[i];
        }
    }
    return NULL;
}

/** Writes a new file first, so that a crash cannot destroy the old one. */
static bool StoreProfile(const Profile* profile)
{
    const char* const folder = hostFiles_GetSavedDataFolder();
    char path[kPathSize];
    char newPath[kPathSize];
    snprintf(path, sizeof(path), "%s/%s.txt", folder, profile->m_fileName);
    snprintf(newPath, sizeof(newPath), "%s/%s.new", folder, profile->m_fileName);
    Content_MakeFolders(folder);
    FILE* const file = fopen(newPath, "w");
    if (file == NULL) {
        fprintf(stderr, "[host] the settings of a player cannot be written to the folder \"%s\"\n", folder);
        return false;
    }
    fprintf(file, "xuid %016" PRIx64 "\n", profile->m_xuid);
    if (profile->m_wasAsked) {
        fprintf(file, "asked\n");
    }
    for (int i = 0; i < kSettingCount; ++i) {
        if (profile->m_settings[i].m_isStored) {
            fprintf(file, "setting %08" PRIx32 " %" PRId32 "\n", profile->m_settings[i].m_id,
                    profile->m_settings[i].m_value);
        }
    }
    const bool isWritten = ferror(file) == 0;
    return fclose(file) == 0 && isWritten && rename(newPath, path) == 0;
}

/** False if there is no file for this player. */
static bool ReadProfile(Profile* profile)
{
    char path[kPathSize];
    snprintf(path, sizeof(path), "%s/%s.txt", hostFiles_GetSavedDataFolder(), profile->m_fileName);
    FILE* const file = fopen(path, "r");
    if (file == NULL) {
        return false;
    }
    char line[128];
    while (fgets(line, sizeof(line), file) != NULL) {
        uint64_t xuid;
        uint32_t id;
        int32_t value;
        if (sscanf(line, "xuid %" SCNx64, &xuid) == 1) {
            profile->m_xuid = xuid;
        } else if (strcmp(line, "asked\n") == 0) {
            profile->m_wasAsked = true;
        } else if (sscanf(line, "setting %" SCNx32 " %" SCNd32, &id, &value) == 2) {
            ProfileSetting* const setting = FindSetting(profile, id);
            if (setting != NULL) {
                setting->m_value = value;
                setting->m_isStored = true;
            }
        }
    }
    fclose(file);
    return true;
}

/** 48 random bits, because two players in a local network need different ids. */
static uint64_t MakeRandomBits(void)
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
    return (bits & 0xFFFFFFFFFFFFu) | 1;
}

/* ── The game service ────────────────────────────────────────────────────── */

static bool CopyFile(const char* from, const char* to)
{
    FILE* const source = fopen(from, "rb");
    FILE* const target = source != NULL ? fopen(to, "wb") : NULL;
    bool isDone = target != NULL;
    char buffer[0x4000];
    size_t size;
    while (isDone && (size = fread(buffer, 1, sizeof(buffer), source)) > 0) {
        isDone = fwrite(buffer, 1, size, target) == size;
    }
    if (source != NULL) {
        isDone = ferror(source) == 0 && isDone;
        fclose(source);
    }
    if (target != NULL) {
        isDone = fclose(target) == 0 && isDone;
    }
    return isDone;
}

/** Copies a folder with all that is in it. Changes nothing in `from`. */
static bool CopyFolder(const char* from, const char* to)
{
    DIR* const directory = opendir(from);
    if (directory == NULL) {
        return false;
    }
    mkdir(to, 0777);
    bool isDone = true;
    for (const struct dirent* entry = readdir(directory); entry != NULL && isDone; entry = readdir(directory)) {
        char source[kPathSize];
        char target[kPathSize];
        struct stat status;
        if (entry->d_name[0] == '.') {
            continue;
        }
        if ((size_t)snprintf(source, sizeof(source), "%s/%s", from, entry->d_name) >= sizeof(source) ||
            (size_t)snprintf(target, sizeof(target), "%s/%s", to, entry->d_name) >= sizeof(target) ||
            stat(source, &status) != 0) {
            isDone = false;
        } else if (S_ISDIR(status.st_mode)) {
            isDone = CopyFolder(source, target);
        } else {
            isDone = CopyFile(source, target);
        }
    }
    closedir(directory);
    return isDone;
}

/**
 * An account that plays for the first time starts with what the local player has reached; he keeps it as well. The file
 * with the settings is written last and tells that this has been done.
 */
static void StartAccountLocked(void)
{
    char from[kPathSize];
    char to[kPathSize];
    snprintf(from, sizeof(from), "%s/content/%s", hostFiles_GetSavedDataFolder(), kLocalFileName);
    snprintf(to, sizeof(to), "%s/content/%s", hostFiles_GetSavedDataFolder(), s_accountPlayer.m_fileName);
    struct stat status;
    if (stat(from, &status) == 0 && !CopyFolder(from, to)) {
        fprintf(stderr, "[host] the saved games of the local player could not be copied for the new account\n");
        return;                         /* tried again at the next start */
    }
    memcpy(s_accountPlayer.m_settings, s_localPlayer.m_settings, sizeof(s_accountPlayer.m_settings));
    StoreProfile(&s_accountPlayer);
}

/** Asks the game service who plays, and starts it the first time. */
static void UpdatePlayerLocked(void)
{
    if (!s_isStarted) {
        s_isStarted = true;
        s_localPlayer = (Profile){ .m_canPlayOnline = false };
        memcpy(s_localPlayer.m_settings, kNewSettings, sizeof(kNewSettings));
        strcpy(s_localPlayer.m_fileName, kLocalFileName);
        strcpy(s_localPlayer.m_name, kLocalName);
        ReadProfile(&s_localPlayer);
        if (s_localPlayer.m_xuid >> 48 != 0xE000) {
            s_localPlayer.m_xuid = 0xE000000000000000u | MakeRandomBits();
            StoreProfile(&s_localPlayer);
        }
        s_pPlayer = &s_localPlayer;
        hostPlayer_Start(!s_localPlayer.m_wasAsked);
    }

    const uint32_t changeCount = hostPlayer_GetChangeCount();
    if (changeCount == s_accountChangeCount) {
        return;
    }
    s_accountChangeCount = changeCount;
    hostPlayer account;
    if (!hostPlayer_Get(&account)) {
        s_pPlayer = &s_localPlayer;
    } else {
        s_accountPlayer = (Profile){
            .m_isOnline = true,
            .m_canPlayOnline = account.m_canPlayOnline,
            .m_canTalk = account.m_canTalk,
        };
        memcpy(s_accountPlayer.m_settings, kNewSettings, sizeof(kNewSettings));
        const uint64_t xuid = 0x0009000000000000u | (account.m_accountHash & 0xFFFFFFFFFFFFu);
        s_accountPlayer.m_xuid = xuid;
        snprintf(s_accountPlayer.m_fileName, sizeof(s_accountPlayer.m_fileName), "%016" PRIx64, xuid);
        snprintf(s_accountPlayer.m_name, sizeof(s_accountPlayer.m_name), "%s",
                 account.m_name[0] != '\0' ? account.m_name : kLocalName);
        if (!ReadProfile(&s_accountPlayer)) {
            StartAccountLocked();
        }
        s_accountPlayer.m_xuid = xuid;
        s_pPlayer = &s_accountPlayer;
    }
    ++s_signinCount;
    /* The game waits for a fixed time after the screen has closed, so it has to hear of the player before. */
    s_uiCloseTime = GetTickCount() + kLeastOpenTime;
}

/** Gives the lock back with ReturnPlayer. */
static Profile* TakePlayer(void)
{
    pthread_mutex_lock(&s_mutex);
    UpdatePlayerLocked();
    return s_pPlayer;
}

static void ReturnPlayer(void)
{
    pthread_mutex_unlock(&s_mutex);
}

/* ── Users ───────────────────────────────────────────────────────────────── */

static bool IsSignedIn(uint32_t userIndex)
{
    return userIndex == 0;
}

void User_GetFolderName(uint32_t user, char (*name)[24])
{
    (void)user;                         /* there is only one */
    snprintf(*name, sizeof(*name), "%s", TakePlayer()->m_fileName);
    ReturnPlayer();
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
    *pXuid = TakePlayer()->m_xuid;
    ReturnPlayer();
    return ERROR_SUCCESS;
}

uint32_t XamUserGetSigninState(uint32_t dwUserIndex)
{
    if (!IsSignedIn(dwUserIndex)) {
        return eXUserSigninState_NotSignedIn;
    }
    const bool isOnline = TakePlayer()->m_isOnline;
    ReturnPlayer();
    return isOnline ? eXUserSigninState_SignedInToLive : eXUserSigninState_SignedInLocally;
}

uint32_t XamUserGetName(uint32_t dwUserIndex, char* pchName, uint32_t cchName)
{
    if (dwUserIndex >= kUserCount || pchName == NULL || cchName == 0) {
        return ERROR_INVALID_PARAMETER;
    }
    if (!IsSignedIn(dwUserIndex)) {
        pchName[0] = '\0';
        return ERROR_NO_SUCH_USER;
    }
    snprintf(pchName, cchName, "%s", TakePlayer()->m_name);
    ReturnPlayer();
    return ERROR_SUCCESS;
}

uint32_t XamUserCheckPrivilege(uint32_t dwUserIndex, uint32_t dwPrivilege, int32_t* pfResult)
{
    enum { kMultiplayerSessions = 254, kCommunications = 252 };

    *pfResult = 0;
    if (!IsSignedIn(dwUserIndex)) {
        return ERROR_NOT_LOGGED_ON;
    }
    const Profile* const player = TakePlayer();
    const bool isOnline = player->m_isOnline;
    if (dwPrivilege == kMultiplayerSessions) {
        *pfResult = player->m_canPlayOnline;
    } else if (dwPrivilege == kCommunications) {
        *pfResult = player->m_canTalk;
    }
    ReturnPlayer();
    return isOnline ? ERROR_SUCCESS : ERROR_NOT_LOGGED_ON;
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
    Profile* const player = TakePlayer();
    for (uint32_t i = 0; i < idCount; ++i) {
        const ProfileSetting* const setting = FindSetting(player, ids[i]);
        values[i].dwUserIndex = user;
        values[i].dwSettingId = ids[i];
        if (setting != NULL) {
            values[i].source = setting->m_isStored ? XSOURCE_TITLE : XSOURCE_DEFAULT;
            values[i].type = XUSER_DATA_TYPE_INT32;
            values[i].nData = setting->m_value;
        }
    }
    ReturnPlayer();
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
    uint32_t error = ERROR_SUCCESS;
    Profile* const player = TakePlayer();
    for (uint32_t i = 0; i < count; ++i) {
        if (FindSetting(player, values[i].dwSettingId) == NULL || values[i].type != XUSER_DATA_TYPE_INT32) {
            error = ERROR_INVALID_PARAMETER;
        }
    }
    for (uint32_t i = 0; i < count && error == ERROR_SUCCESS; ++i) {
        ProfileSetting* const setting = FindSetting(player, values[i].dwSettingId);
        setting->m_value = values[i].nData;
        setting->m_isStored = true;
    }
    if (error == ERROR_SUCCESS && !StoreProfile(player)) {
        error = kErrorWriteFault;
    }
    ReturnPlayer();
    return error == ERROR_INVALID_PARAMETER ? error : FinishOverlapped(overlapped, error, 0);
}

/* ── Notifications ───────────────────────────────────────────────────────── */

enum {
    kSystemUiChanged = 0x09,            /* XN_SYS_UI, 1 while a screen of the system is open */
    kSigninChanged   = 0x0A             /* XN_SYS_SIGNINCHANGED, a bit for each user who is signed in */
};

/** What a listener knows. Nobody waits for the handles, so they are always signalled. */
typedef struct Listener {
    uint64_t m_areas;                   /* a bit for each group of notifications */
    bool m_isUiOpen;
    uint32_t m_signinCount;
} Listener;

/** Follows the screen of the game service. */
static void UpdateScreenLocked(void)
{
    const bool isAsking = hostPlayer_IsAsking();
    if (isAsking) {
        if (!s_localPlayer.m_wasAsked) {
            s_localPlayer.m_wasAsked = true;    /* from now on only when the game wants it */
            StoreProfile(&s_localPlayer);
        }
        s_isUiOpen = true;
    } else if (s_isUiOpen && (int32_t)(GetTickCount() - s_uiCloseTime) >= 0) {
        s_isUiOpen = false;
    }
}

void* XamNotifyCreateListener(uint64_t qwAreas, uint32_t dwMaxVersion)
{
    (void)dwMaxVersion;
    Listener* const listener = (Listener*)calloc(1, sizeof(Listener));
    if (listener == NULL) {
        return NULL;
    }
    listener->m_areas = qwAreas;
    TakePlayer();
    listener->m_isUiOpen = s_isUiOpen;
    listener->m_signinCount = s_signinCount;
    ReturnPlayer();

    HANDLE handle;
    return KernelObject_Open(KERNEL_OBJECT_LISTENER, listener, free, &handle) >= 0 ? handle : NULL;
}

/** XNotifyCreateListener @ 0x825670A8 | size: 0x8 */
void* XNotifyCreateListener(uint64_t qwAreas)
{
    return XamNotifyCreateListener(qwAreas, 0);
}

int32_t XNotifyGetNext(void* hListener, uint32_t dwMsgFilter, uint32_t* pdwId, uint32_t* pParam)
{
    enum { kSystemArea = 1, kFirstUser = 1 };

    void* object;
    Listener* const listener = (Listener*)KernelObject_GetData(hListener, KERNEL_OBJECT_LISTENER, &object);
    if (listener == NULL) {
        return 0;
    }
    TakePlayer();
    UpdateScreenLocked();
    int32_t isTold = 0;
    if ((listener->m_areas & kSystemArea) == 0) {
        /* The host has no notifications of the other groups. */
    } else if (listener->m_signinCount != s_signinCount && (dwMsgFilter == 0 || dwMsgFilter == kSigninChanged)) {
        listener->m_signinCount = s_signinCount;
        *pdwId = kSigninChanged;
        *pParam = kFirstUser;
        isTold = 1;
    } else if (listener->m_isUiOpen != s_isUiOpen && (dwMsgFilter == 0 || dwMsgFilter == kSystemUiChanged)) {
        listener->m_isUiOpen = s_isUiOpen;
        *pdwId = kSystemUiChanged;
        *pParam = s_isUiOpen;
        isTold = 1;
    }
    ReturnPlayer();
    ObDereferenceObject(object);
    return isTold;
}

/**
 * Opens the sign-in screen of the game service. The game waits until a screen has opened and closed again, so without a
 * service it is told just that, as if the player had left the screen without signing in.
 */
uint32_t XamShowSigninUI(uint32_t cPanes, uint32_t dwFlags)
{
    (void)cPanes;
    (void)dwFlags;                      /* the local player is always there, so only an account can be meant */
    TakePlayer();
    s_isUiOpen = true;
    s_uiCloseTime = GetTickCount() + kLeastOpenTime;
    ReturnPlayer();
    if (!hostPlayer_ShowSignIn()) {
        fprintf(stderr, "[host] there is no game service to sign in to: the local player goes on. On Apple's systems it "
                        "is Game Center and needs a signed program, see docs/PLATFORMS.md\n");
    }
    return ERROR_SUCCESS;
}
