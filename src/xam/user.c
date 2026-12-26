/**
 * user.c - the players that are signed in to the console, on the host
 * Rockstar Presents Table Tennis
 *
 * User 0 is always signed in, nobody else is. He has an account on the online service (live/player.h) and counts as signed
 * in to Xbox Live while it can be reached, or he is the local player. Each of them has his own saved games, and his settings
 * and achievements in a text file of the folder for saved data. See include/xam/input.h and include/xam/session.h.
 */

#include "xam/input.h"

#include "content_drives.h"
#include "kernel_object.h"
#include "live/player.h"
#include "live/settings.h"
#include "overlapped.h"
#include "platform/host_achievements.h"
#include "platform/host_files.h"
#include "platform/host_input.h"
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
enum { kSettingCount = sizeof(kNewSettings) / sizeof(kNewSettings[0]), kAchievementLimit = 64 };

typedef struct Profile {
    char m_fileName[24];                /* of his folder for content, and with .txt of his settings */
    char m_name[kLiveNameSize];
    uint64_t m_xuid;
    bool m_isOnline;
    ProfileSetting m_settings[kSettingCount];
    uint32_t m_achievementCount;
    uint32_t m_achievements[kAchievementLimit];     /* ids */
} Profile;

/* Other players see the name in a match over the network, so it is not that of the account on this computer. */
static const char kLocalName[] = "Player 1";
static const char kLocalFileName[] = "player1";

static pthread_mutex_t s_mutex = PTHREAD_MUTEX_INITIALIZER;     /* for all variables of this file */
static bool s_isStarted;
static Profile s_localPlayer;
static Profile s_accountPlayer;
static Profile* s_pPlayer;              /* one of them: user 0 */
static uint32_t s_accountChangeCount;   /* of the online service, when s_pPlayer was chosen */
static uint32_t s_signinCount;          /* how often another player has become user 0, or has come or gone online */
static uint32_t s_profileCount;         /* how often his settings have changed */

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
    for (int i = 0; i < kSettingCount; ++i) {
        if (profile->m_settings[i].m_isStored) {
            fprintf(file, "setting %08" PRIx32 " %" PRId32 "\n", profile->m_settings[i].m_id,
                    profile->m_settings[i].m_value);
        }
    }
    for (uint32_t i = 0; i < profile->m_achievementCount; ++i) {
        fprintf(file, "achievement %" PRIu32 "\n", profile->m_achievements[i]);
    }
    const bool isWritten = ferror(file) == 0;
    return fclose(file) == 0 && isWritten && rename(newPath, path) == 0;
}

/** False if he has it already. */
static bool AddAchievement(Profile* profile, uint32_t id)
{
    for (uint32_t i = 0; i < profile->m_achievementCount; ++i) {
        if (profile->m_achievements[i] == id) {
            return false;
        }
    }
    if (profile->m_achievementCount == kAchievementLimit) {
        return false;
    }
    profile->m_achievements[profile->m_achievementCount++] = id;
    return true;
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
        } else if (sscanf(line, "achievement %" SCNu32, &id) == 1) {
            AddAchievement(profile, id);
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

/* ── The online service ──────────────────────────────────────────────────── */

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
    memcpy(s_accountPlayer.m_achievements, s_localPlayer.m_achievements, sizeof(s_accountPlayer.m_achievements));
    s_accountPlayer.m_achievementCount = s_localPlayer.m_achievementCount;
    StoreProfile(&s_accountPlayer);
}

/** Other consoles ask the service for these. */
static void SendProfileLocked(void)
{
    uint32_t ids[kSettingCount];
    int32_t values[kSettingCount];
    for (int i = 0; i < kSettingCount; ++i) {
        ids[i] = s_pPlayer->m_settings[i].m_id;
        values[i] = s_pPlayer->m_settings[i].m_value;
    }
    livePlayer_SendSettings(ids, values, kSettingCount);
    livePlayer_SendAchievements(s_pPlayer->m_achievements, s_pPlayer->m_achievementCount);
}

/** Asks the online service who plays, and starts it the first time. */
static void UpdatePlayerLocked(void)
{
    if (!s_isStarted) {
        s_isStarted = true;
        s_localPlayer = (Profile){ .m_isOnline = false };
        memcpy(s_localPlayer.m_settings, kNewSettings, sizeof(kNewSettings));
        strcpy(s_localPlayer.m_fileName, kLocalFileName);
        strcpy(s_localPlayer.m_name, kLocalName);
        ReadProfile(&s_localPlayer);
        if (s_localPlayer.m_xuid >> 48 != 0xE000) {
            s_localPlayer.m_xuid = 0xE000000000000000u | MakeRandomBits();
            StoreProfile(&s_localPlayer);
        }
        s_pPlayer = &s_localPlayer;
        livePlayer_Start();
        HostAchievements_Start();
        HostAchievements_Unlock(s_localPlayer.m_achievements, s_localPlayer.m_achievementCount);
    }

    const uint32_t changeCount = livePlayer_GetChangeCount();
    if (changeCount == s_accountChangeCount) {
        return;
    }
    s_accountChangeCount = changeCount;
    livePlayer account;
    if (!livePlayer_Get(&account)) {
        s_pPlayer = &s_localPlayer;
    } else {
        s_accountPlayer = (Profile){ .m_isOnline = account.m_isOnline };
        memcpy(s_accountPlayer.m_settings, kNewSettings, sizeof(kNewSettings));
        s_accountPlayer.m_xuid = account.m_xuid;
        snprintf(s_accountPlayer.m_fileName, sizeof(s_accountPlayer.m_fileName), "%016" PRIx64, account.m_xuid);
        snprintf(s_accountPlayer.m_name, sizeof(s_accountPlayer.m_name), "%s", account.m_name);
        if (!ReadProfile(&s_accountPlayer)) {
            StartAccountLocked();
        }
        s_accountPlayer.m_xuid = account.m_xuid;
        s_pPlayer = &s_accountPlayer;
        HostAchievements_Unlock(s_accountPlayer.m_achievements, s_accountPlayer.m_achievementCount);
        if (account.m_isOnline) {
            SendProfileLocked();
        }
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
    if (dwPrivilege == kMultiplayerSessions || dwPrivilege == kCommunications) {
        *pfResult = isOnline;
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
    if (user >= kUserCount || idCount == 0 || ids == NULL || resultSize == NULL) {
        return ERROR_INVALID_PARAMETER;
    }
    if (xuidCount > 1) {
        return ERROR_NOT_SUPPORTED;     /* the game asks about one player at a time */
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
    if (xuidCount == 1) {
        uint64_t own;
        XamUserGetXUID(user, 0, &own);
        if (xuids[0] != own) {
            return LiveSettings_Read(xuids[0], idCount, ids, results, size, overlapped);
        }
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
    if (error == ERROR_SUCCESS) {
        ++s_profileCount;
        SendProfileLocked();
    }
    ReturnPlayer();
    return error == ERROR_INVALID_PARAMETER ? error : FinishOverlapped(overlapped, error, 0);
}

/* ── Achievements ────────────────────────────────────────────────────────── */

void User_AddAchievements(uint64_t xuid, const uint32_t* ids, uint32_t count)
{
    Profile* const player = TakePlayer();
    bool isChanged = false;
    for (uint32_t i = 0; i < count && player->m_xuid == xuid; ++i) {
        isChanged |= AddAchievement(player, ids[i]);
    }
    if (isChanged) {
        StoreProfile(player);
        ++s_profileCount;
    }
    ReturnPlayer();
}

uint32_t User_GetAchievements(uint32_t* ids, uint32_t maxCount)
{
    const Profile* const player = TakePlayer();
    const uint32_t count = player->m_achievementCount;
    memcpy(ids, player->m_achievements, (count < maxCount ? count : maxCount) * sizeof(*ids));
    ReturnPlayer();
    return count;
}

/* ── Notifications ───────────────────────────────────────────────────────── */

/** Notifications have their area in the highest bits. */
enum {
    kSystemArea       = 1,
    kLiveArea         = 2,
    kFriendsArea      = 4,
    kSystemUiChanged  = 0x09,           /* XN_SYS_UI, 1 while a screen of the system is open */
    kSigninChanged    = 0x0A,           /* XN_SYS_SIGNINCHANGED, a bit for each user who is signed in */
    kProfileChanged   = 0x0E,           /* XN_SYS_PROFILESETTINGCHANGED, a bit for each user */
    kMutesChanged     = 0x11,           /* XN_SYS_MUTELISTCHANGED */
    kInviteAccepted   = 0x02000002,     /* XN_LIVE_INVITE_ACCEPTED, the index of the user */
    kFriendsChanged   = 0x04000001      /* XN_FRIENDS_PRESENCE_CHANGED, the index of the user */
};

/** Everything that a listener is told about, and how often it has changed. */
typedef enum News {
    NEWS_SIGNIN,                        /* first: the game has to know the player before it hears the rest */
    NEWS_UI,
    NEWS_PROFILE,
    NEWS_MUTES,
    NEWS_INVITE,
    NEWS_FRIENDS,
    NEWS_COUNT
} News;

static const struct { uint32_t m_area, m_id, m_parameter; } kNews[NEWS_COUNT] = {
    [NEWS_SIGNIN]  = { kSystemArea, kSigninChanged, 1 },
    [NEWS_UI]      = { kSystemArea, kSystemUiChanged, 0 },
    [NEWS_PROFILE] = { kSystemArea, kProfileChanged, 1 },
    [NEWS_MUTES]   = { kSystemArea, kMutesChanged, 0 },
    [NEWS_INVITE]  = { kLiveArea, kInviteAccepted, 0 },
    [NEWS_FRIENDS] = { kFriendsArea, kFriendsChanged, 0 },
};

/** What a listener knows. Nobody waits for the handles, so they are always signalled. */
typedef struct Listener {
    uint64_t m_areas;                   /* a bit for each group of notifications */
    uint32_t m_known[NEWS_COUNT];
} Listener;

static uint32_t GetNewsLocked(News news)
{
    switch (news) {
    case NEWS_SIGNIN:  return s_signinCount;
    case NEWS_UI:      return s_isUiOpen;
    case NEWS_PROFILE: return s_profileCount;
    case NEWS_MUTES:   return livePlayer_GetNewsCount(LIVE_NEWS_MUTES);
    case NEWS_INVITE:  return livePlayer_GetNewsCount(LIVE_NEWS_INVITE);
    case NEWS_FRIENDS: return livePlayer_GetNewsCount(LIVE_NEWS_FRIENDS);
    default:           return 0;
    }
}

/** Follows the screen of the online service. */
static void UpdateScreenLocked(void)
{
    if (livePlayer_IsAsking()) {
        s_isUiOpen = true;
        s_uiCloseTime = GetTickCount() + kLeastOpenTime;
    } else if (s_isUiOpen && (int32_t)(GetTickCount() - s_uiCloseTime) >= 0) {
        s_isUiOpen = false;
    }
}

bool User_IsScreenOpen(void)
{
    TakePlayer();
    const bool isOpen = s_isUiOpen;
    ReturnPlayer();
    return isOpen;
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
    for (int i = 0; i < NEWS_COUNT; ++i) {
        listener->m_known[i] = GetNewsLocked((News)i);
    }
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
    void* object;
    Listener* const listener = (Listener*)KernelObject_GetData(hListener, KERNEL_OBJECT_LISTENER, &object);
    if (listener == NULL) {
        return 0;
    }
    TakePlayer();
    UpdateScreenLocked();
    int32_t isTold = 0;
    for (int i = 0; i < NEWS_COUNT && !isTold; ++i) {
        const uint32_t now = GetNewsLocked((News)i);
        if ((listener->m_areas & kNews[i].m_area) != 0 && listener->m_known[i] != now &&
            (dwMsgFilter == 0 || dwMsgFilter == kNews[i].m_id)) {
            listener->m_known[i] = now;
            *pdwId = kNews[i].m_id;
            *pParam = i == NEWS_UI ? now : kNews[i].m_parameter;
            isTold = 1;
        }
    }
    ReturnPlayer();
    ObDereferenceObject(object);
    return isTold;
}

/**
 * Opens the sign-in screen of the online service. The game waits until a screen has opened and closed again, so without one
 * it is told just that, as if the player had left the screen without signing in.
 */
uint32_t XamShowSigninUI(uint32_t cPanes, uint32_t dwFlags)
{
    (void)cPanes;
    (void)dwFlags;                      /* the local player is always there, so only an account can be meant */
    TakePlayer();
    s_isUiOpen = true;
    s_uiCloseTime = GetTickCount() + kLeastOpenTime;
    ReturnPlayer();
    if (!livePlayer_ShowSignIn()) {
        fprintf(stderr, "[live] there is no screen for signing in here: set TT_SERVER, TT_GAMERTAG and TT_PASSWORD, see "
                        "docs/ONLINE.md\n");
    }
    return ERROR_SUCCESS;
}
