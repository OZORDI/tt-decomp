/**
 * pong_frontend_live_search.cpp — online part of the front end: searching, joining and making a match
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include "pong_frontend_live_internal.hpp"

#include <cstdlib>

#include "rage/network/net_message_type.hpp"

extern "C" uint32_t GetTickCount();                         // @ 0x82566F98
extern "C" uint32_t XShowGamerCardUI(uint32_t userIndex, uint64_t xuid);        // @ 0x825670C0

extern void pongLiveManager_FindSessions(LiveManagerUnlocks* manager, int controller, const pongMatchQuery& query);     // @ 0x823AD528
extern void pongLiveManager_HostSession(LiveManagerUnlocks* manager, int controller,
                                        const pongMatchProperties& properties);     // @ 0x823AD608
/** To watch. */
extern void SinglesNetworkClient_D910_g(void* manager, const void* sessionInfo, int controller, bool unk);      // @ 0x823AD910

sysParam g_halfMaxPlayers("halfmaxplayers");                // @ 0x825D072C
sysParam g_untimedRoundRobin("untimedroundrobin");          // @ 0x825D0740
extern sysParam g_timedMatch;                               // @ 0x825CA180  "timedmatch"
extern sysParam g_winningScore;                             // @ 0x825CB208  "winningscore"
extern sysParam g_gamesPerMatch;                            // @ 0x825CB21C  "gamespermatch"

using namespace frontendLive;

namespace {

constexpr uint32_t kQuickMatchTime = 15000;                 // milliseconds to find a match that can be joined
constexpr int kFewPlayers = 4;                              // sizes of a tournament
constexpr int kManyPlayers = 8;
constexpr int kDefaultPointTime = 180;                      // seconds, of the option "timedmatch"

/** The games must have the same version, or they do not find each other. */
int32_t GetNetworkVersion() {
    constexpr int32_t kVersion = 0x0A000000;
    return kVersion | netMessageTypeRegistry::Get().m_count << 16 | g_pGameData->m_unk148;
}

/** Seconds of a match of a tournament, by the position in the options. */
int32_t GetRoundTime(int setting) {
    switch (setting) {
    case 0: return 420;
    case 1: return 480;
    case 2: return 540;
    default: return 600;
    }
}

}  // namespace

// ─────────────────────────────────────────────────────────────────────────────
// Kind of the match
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendLive::IsRanked @ 0x82300FF8 | size: 0xA0 — the match that the user wants counts for the ranking */
bool pongFrontendLive::IsRanked() {
    const int mode = ReadInt("onlineMode");
    if (mode == 1) {
        return false;
    }
    if (mode == 2) {
        return true;
    }
    rage_debugLog("Unknown onlineMode = %d", mode);
    return false;
}

/** pongFrontendLive::FillQuery @ 0x82301098 | size: 0x580 — what has been chosen on the page of a search */
void pongFrontendLive::FillQuery(pongMatchQuery& query, bool isSpectator) {
    using Query = pongMatchQuery;

    const bool isRanked = !isSpectator && IsRanked();
    query.Set(query.m_gameType, Query::FIELD_GAME_TYPE, isRanked ? Query::GAME_TYPE_RANKED : Query::GAME_TYPE_STANDARD);

    // The original keeps the last number when the movie has no such variable.
    int choice = ReadInt("iCurrChooseModeSel");
    switch (choice) {
    case 0:
        query.Set(query.m_gameMode, Query::FIELD_GAME_MODE, Query::GAME_MODE_EXHIBITION);
        break;
    case 1:
        query.Set(query.m_gameMode, Query::FIELD_GAME_MODE, Query::GAME_MODE_TOURNAMENT);
        break;
    default:
        query.Set(query.m_gameMode, Query::FIELD_GAME_MODE, Query::GAME_MODE_EXHIBITION);
        rage_debugLog("Unknown iCurrChooseModeSel = %d", choice);
        break;
    }

    m_pMovie->ReadInt("custom_NumPlayers", &choice);
    if (choice == 1) {
        query.Set(query.m_maxPlayers, Query::FIELD_MAX_PLAYERS, kFewPlayers);
    } else if (choice == 2) {
        query.Set(query.m_maxPlayers, Query::FIELD_MAX_PLAYERS, kManyPlayers);
    } else {
        query.Clear(Query::FIELD_MAX_PLAYERS);
    }
    if (isSpectator) {
        query.Clear(Query::FIELD_MAX_PLAYERS);
    }

    m_pMovie->ReadInt("custom_GamesPerMatch", &choice);
    switch (choice) {
    case -2:
        query.Set(query.m_gamesPerMatch, Query::FIELD_GAMES_PER_MATCH,
                  g_untimedRoundRobin.IsSet() ? Query::GAMES_2_OF_3 : Query::GAMES_3);
        break;
    case 0:
        query.Clear(Query::FIELD_GAMES_PER_MATCH);
        break;
    case 1:
        query.Set(query.m_gamesPerMatch, Query::FIELD_GAMES_PER_MATCH, Query::GAMES_1_OF_1);
        break;
    case 2:
        query.Set(query.m_gamesPerMatch, Query::FIELD_GAMES_PER_MATCH, Query::GAMES_2_OF_3);
        break;
    case 3:
        query.Set(query.m_gamesPerMatch, Query::FIELD_GAMES_PER_MATCH, Query::GAMES_3_OF_5);
        break;
    default:
        query.Clear(Query::FIELD_GAMES_PER_MATCH);
        rage_debugLog("Unknown custom_GamesPerMatch = %d", choice);
        break;
    }

    if (query.m_gameMode.m_value == Query::GAME_MODE_EXHIBITION) {
        m_pMovie->ReadInt("custom_PointsPerGame", &choice);
        switch (choice) {
        case 0:
            query.Clear(Query::FIELD_POINTS_PER_GAME);
            break;
        case 1:
            query.Set(query.m_pointsPerGame, Query::FIELD_POINTS_PER_GAME, 7);
            break;
        case 2:
            query.Set(query.m_pointsPerGame, Query::FIELD_POINTS_PER_GAME, 11);
            break;
        case 3:
            query.Set(query.m_pointsPerGame, Query::FIELD_POINTS_PER_GAME, 21);
            break;
        default:
            query.Clear(Query::FIELD_POINTS_PER_GAME);
            rage_debugLog("Unknown custom_PointsPerGame = %d", choice);
            break;
        }
    } else {
        query.Clear(Query::FIELD_POINTS_PER_GAME);
    }

    m_pMovie->ReadInt("custom_PointsPerServe", &choice);
    switch (choice) {
    case 0:
        query.Clear(Query::FIELD_POINTS_PER_SERVE);
        break;
    case 1:
        query.Set(query.m_pointsPerServe, Query::FIELD_POINTS_PER_SERVE, 2);
        break;
    case 2:
        query.Set(query.m_pointsPerServe, Query::FIELD_POINTS_PER_SERVE, 5);
        break;
    default:
        query.Set(query.m_pointsPerServe, Query::FIELD_POINTS_PER_SERVE, 2);
        rage_debugLog("Unknown custom_PointsPerServe = %d", choice);
        break;
    }

    query.Clear(Query::FIELD_ROUND_TIME);
    if (query.m_gameMode.m_value == Query::GAME_MODE_TOURNAMENT) {
        m_pMovie->ReadInt("custom_RoundTimer", &choice);
        if (choice >= 1 && choice <= 4) {
            query.Set(query.m_roundTime, Query::FIELD_ROUND_TIME, GetRoundTime(choice - 1));
        }
    }

    query.Set(query.m_version, Query::FIELD_VERSION, GetNetworkVersion());
    if (isSpectator) {
        // Whatever is played, but others must be allowed to watch.
        query.Clear(Query::FIELD_POINTS_PER_GAME);
        query.Clear(Query::FIELD_GAMES_PER_MATCH);
        query.Clear(Query::FIELD_POINTS_PER_SERVE);
        query.Set(query.m_spectators, Query::FIELD_SPECTATORS, 0);
        query.Set(query.m_isSpectator, Query::FIELD_IS_SPECTATOR, 1);
        return;
    }

    int spectators = 0;
    m_pMovie->ReadInt("custom_Spectators", &spectators);
    if (spectators == 2) {
        query.Clear(Query::FIELD_SPECTATORS);
    } else {
        query.Set(query.m_spectators, Query::FIELD_SPECTATORS, static_cast<int32_t>(spectators == 0));
    }
    query.Set(query.m_isSpectator, Query::FIELD_IS_SPECTATOR, 0);
}

/** pongFrontendLive::FillProperties @ 0x82301618 | size: 0x630 — what has been chosen for a match of one's own */
void pongFrontendLive::FillProperties(pongMatchProperties& properties) {
    using Properties = pongMatchProperties;

    properties.Set(properties.m_gameType, Properties::FIELD_GAME_TYPE,
                   IsRanked() ? Properties::GAME_TYPE_RANKED : Properties::GAME_TYPE_STANDARD);

    // The original keeps the last number when the movie has no such variable.
    int choice = ReadInt("iCurrChooseModeSel");
    switch (choice) {
    case 0:
        properties.Set(properties.m_gameMode, Properties::FIELD_GAME_MODE, Properties::GAME_MODE_EXHIBITION);
        break;
    case 1:
        properties.Set(properties.m_gameMode, Properties::FIELD_GAME_MODE, Properties::GAME_MODE_TOURNAMENT);
        break;
    default:
        properties.Set(properties.m_gameMode, Properties::FIELD_GAME_MODE, Properties::GAME_MODE_EXHIBITION);
        rage_debugLog("Unknown iCurrChooseModeSel = %d", choice);
        break;
    }

    int32_t maxPlayers = kLobbySize;
    if (properties.m_gameMode.m_value != Properties::GAME_MODE_EXHIBITION) {
        const int32_t sizes[4] = { 2, 4, 8, 16 };
        m_pMovie->ReadInt("create_NumPlayers", &choice);
        if (choice >= 0 && choice < 4) {
            maxPlayers = sizes[choice];
        }
    }
    if (g_halfMaxPlayers.IsSet() && properties.m_gameMode.m_value == Properties::GAME_MODE_TOURNAMENT) {
        maxPlayers /= 2;
    }
    properties.Set(properties.m_maxPlayers, Properties::FIELD_MAX_PLAYERS, maxPlayers);
    rage_debugLog("Max_Players = %d", maxPlayers);

    m_pMovie->ReadInt("create_PublicPrivate", &choice);
    int32_t privateSlots = choice == 1 ? maxPlayers : choice >= 2 ? choice - 1 : 0;
    if (privateSlots < 0) {
        privateSlots = 0;
    } else if (privateSlots > maxPlayers) {
        privateSlots = maxPlayers;
    }
    properties.Set(properties.m_privateSlots, Properties::FIELD_PRIVATE_SLOTS, privateSlots);
    rage_debugLog("Private_Slots = %d", privateSlots);

    m_pMovie->ReadInt("create_GamesPerMatch", &choice);
    switch (choice) {
    case -2:
        properties.Set(properties.m_gamesPerMatch, Properties::FIELD_GAMES_PER_MATCH,
                       g_untimedRoundRobin.IsSet() ? Properties::GAMES_2_OF_3 : Properties::GAMES_3);
        break;
    case 0:
        properties.Set(properties.m_gamesPerMatch, Properties::FIELD_GAMES_PER_MATCH, Properties::GAMES_1_OF_1);
        break;
    case 1:
        properties.Set(properties.m_gamesPerMatch, Properties::FIELD_GAMES_PER_MATCH, Properties::GAMES_2_OF_3);
        break;
    case 2:
        properties.Set(properties.m_gamesPerMatch, Properties::FIELD_GAMES_PER_MATCH, Properties::GAMES_3_OF_5);
        break;
    default:
        properties.Set(properties.m_gamesPerMatch, Properties::FIELD_GAMES_PER_MATCH, Properties::GAMES_2_OF_3);
        rage_debugLog("Unknown create_GamesPerMatch = %d", choice);
        break;
    }

    if (properties.m_gameMode.m_value == Properties::GAME_MODE_TOURNAMENT) {
        properties.Set(properties.m_pointsPerGame, Properties::FIELD_POINTS_PER_GAME, 5);
    } else {
        m_pMovie->ReadInt("create_PointsPerGame", &choice);
        switch (choice) {
        case 0:
            properties.Set(properties.m_pointsPerGame, Properties::FIELD_POINTS_PER_GAME, 7);
            break;
        case 1:
            properties.Set(properties.m_pointsPerGame, Properties::FIELD_POINTS_PER_GAME, 11);
            break;
        case 2:
            properties.Set(properties.m_pointsPerGame, Properties::FIELD_POINTS_PER_GAME, 21);
            break;
        default:
            properties.Set(properties.m_pointsPerGame, Properties::FIELD_POINTS_PER_GAME, 7);
            rage_debugLog("Unknown create_PointsPerGame = %d", choice);
            break;
        }
    }

    m_pMovie->ReadInt("create_PointsPerServe", &choice);
    switch (choice) {
    case 0:
        properties.Set(properties.m_pointsPerServe, Properties::FIELD_POINTS_PER_SERVE, 2);
        break;
    case 1:
        properties.Set(properties.m_pointsPerServe, Properties::FIELD_POINTS_PER_SERVE, 5);
        break;
    default:
        properties.Set(properties.m_pointsPerServe, Properties::FIELD_POINTS_PER_SERVE, 2);
        rage_debugLog("Unknown create_PointsPerServe = %d", choice);
        break;
    }

    properties.Set(properties.m_roundTime, Properties::FIELD_ROUND_TIME, 0);
    if (properties.m_gameMode.m_value == Properties::GAME_MODE_TOURNAMENT) {
        m_pMovie->ReadInt("create_RoundTimer", &choice);
        if (choice >= 0 && choice <= 3) {
            properties.Set(properties.m_roundTime, Properties::FIELD_ROUND_TIME, GetRoundTime(choice));
        }
    }
    if (g_timedMatch.IsSet()) {
        int seconds;
        properties.Set(properties.m_roundTime, Properties::FIELD_ROUND_TIME,
                       g_timedMatch.Get(seconds) ? seconds : kDefaultPointTime);
    }

    properties.Set(properties.m_version, Properties::FIELD_VERSION, GetNetworkVersion());
    properties.Set(properties.m_isSpectator, Properties::FIELD_IS_SPECTATOR, 0);
    properties.Set(properties.m_hostId, Properties::FIELD_HOST_ID, static_cast<int64_t>(GetMenuGamer()->m_id.m_id));

    const bool hasSpectators = ReadInt("create_Spectators") == 1;
    g_pGameData->m_unk150 = hasSpectators;
    properties.Set(properties.m_spectators, Properties::FIELD_SPECTATORS, static_cast<int32_t>(hasSpectators));
}

/** pongFrontendLive::ApplyProperties @ 0x822FCD48 | size: 0x4B8 — makes the settings of a match those of the game */
void pongFrontendLive::ApplyProperties(pongMatchProperties& properties, bool isJoined) {
    using Properties = pongMatchProperties;

    switch (properties.m_gameMode.m_value) {
    case Properties::GAME_MODE_TOURNAMENT: {
        g_pGameData->m_gameType = gdGameData::GAME_ONLINE_TOURNAMENT;
        if (!g_halfMaxPlayers.IsSet()) {
            const bool isSmall = static_cast<uint32_t>(properties.m_maxPlayers.m_value) <= kFewPlayers;
            properties.Set(properties.m_maxPlayers, Properties::FIELD_MAX_PLAYERS, isSmall ? kFewPlayers : kManyPlayers);
        }
        const int32_t playerCount = properties.m_maxPlayers.m_value;
        if (isJoined) {
            GetModes()->TakeOverFromProxy(pongnet::kRoundRobin);
            GetTournament()->Prepare(playerCount);
            g_pLiveManager->m_unk1C6C8 = 1;
        } else {
            GetModes()->Start(pongnet::kRoundRobin, NetworkClient::kHost);
            GetTournament()->Prepare(playerCount);
            g_pLiveManager->m_unk1C6C8 = 2;
        }
        if (!g_untimedRoundRobin.IsSet()) {
            g_pGameData->m_bTimedPoints = true;
            g_pGameData->m_timeLimit = static_cast<float>(static_cast<uint32_t>(properties.m_roundTime.m_value));
        }
        m_pMovie->SetInt("iCurrChooseModeSel", 1);
        break;
    }
    case Properties::GAME_MODE_EXHIBITION:
        g_pGameData->m_gameType = gdGameData::GAME_ONLINE_EXHIBITION;
        g_pGameData->m_bTimedPoints = false;
        if (isJoined) {
            GetModes()->TakeOverFromProxy(pongnet::kExhibition);
        } else {
            GetModes()->Start(pongnet::kExhibition, NetworkClient::kHost);
        }
        g_pLiveManager->m_unk1C6C8 = 1;
        m_pMovie->SetInt("iCurrChooseModeSel", 0);
        if (properties.m_roundTime.m_value != 0) {
            g_pGameData->m_bTimedPoints = true;
            g_pGameData->m_timeLimit = static_cast<float>(static_cast<uint32_t>(properties.m_roundTime.m_value));
        }
        break;
    default:
        rage_debugLog("Unsupported Game Mode = %d", properties.m_gameMode.m_value);
        break;
    }

    gdGameData* const settings = g_pGameData;
    m_pMovie->SetInt("numberPlayersOnline", properties.m_maxPlayers.m_value);

    if (!g_winningScore.IsSet()) {
        const int32_t points = properties.m_pointsPerGame.m_value;
        int setting = 0;
        while (setting < 4 && g_pointsToWin[setting] != points) {
            ++setting;
        }
        if (setting < 4) {
            settings->m_pointsSetting = setting;
            settings->m_pointsToWin = g_pointsToWin[setting];
        } else {
            rage_debugLog("Tried to set an invalid points per game = %d", points);
        }
    }

    int gamesSetting;
    switch (properties.m_gamesPerMatch.m_value) {
    case Properties::GAMES_2_OF_3:
        gamesSetting = 1;
        break;
    case Properties::GAMES_3_OF_5:
        gamesSetting = 2;
        break;
    case Properties::GAMES_1_OF_1:
        gamesSetting = 0;
        break;
    case Properties::GAMES_3:
        gamesSetting = 1;
        break;
    default:
        gamesSetting = 1;
        rage_debugLog("Unsupported Games Per Match enum value = %d", gamesSetting);
        break;
    }
    if (!g_gamesPerMatch.IsSet()) {
        settings->m_gamesSetting = gamesSetting;
        settings->m_gamesToWin = g_gamesToWin[gamesSetting];
    }

    int serveSetting = 0;
    if (properties.m_pointsPerServe.m_value == 5) {
        serveSetting = 1;
    } else if (properties.m_pointsPerServe.m_value != 2) {
        rage_debugLog("Unsupported points per serve enum value = %d", properties.m_pointsPerServe.m_value);
    }
    settings->m_serveSetting = serveSetting;
    settings->m_pointsPerServe = g_pointsPerServe[serveSetting];

    settings->m_unk144 = properties.m_gameMode.m_value == Properties::GAME_MODE_TOURNAMENT ? 1 : 2;
    pongnet::PongNet::Get()->SetClient(-1);
    pongnet::PongNet::Get()->AttachGameLogic();
}

// ─────────────────────────────────────────────────────────────────────────────
// Making and joining a match
// ─────────────────────────────────────────────────────────────────────────────

/** pongFrontendLive::StartQuickMatch @ 0x822FCA80 | size: 0x1F0 */
void pongFrontendLive::StartQuickMatch() {
    using Query = pongMatchQuery;

    rage_debugLog("Quick Match...");
    m_result = 0;
    m_deadline = GetTickCount() + kQuickMatchTime;
    ClearLobby();
    g_pGameData->m_unk154 = 0;
    g_pGameData->m_unk14D = false;

    pongMatchQuery query;
    query.Set(query.m_gameType, Query::FIELD_GAME_TYPE, IsRanked() ? Query::GAME_TYPE_RANKED : Query::GAME_TYPE_STANDARD);
    query.Set(query.m_gameMode, Query::FIELD_GAME_MODE,
              ReadInt("iCurrChooseModeSel") == 1 ? Query::GAME_MODE_TOURNAMENT : Query::GAME_MODE_EXHIBITION);
    query.Set(query.m_version, Query::FIELD_VERSION, GetNetworkVersion());
    query.Set(query.m_isSpectator, Query::FIELD_IS_SPECTATOR, 0);
    pongnet::SetGamerRole(GetMenuGamer(), pongnet::kRolePlayer);
    StartSearch(SEARCH_QUICK, query);
}

/** pongFrontendLive::HostMatch @ 0x822FCC70 | size: 0xD8 */
void pongFrontendLive::HostMatch() {
    rage_debugLog("hosting...");
    ClearLobby();
    g_pGameData->m_unk154 = 0;
    g_pGameData->m_unk14D = true;

    pongMatchProperties properties;
    FillProperties(properties);
    PublishCharacter();
    g_pGameData->m_level = kDefaultLevel;
    pongLiveManager_HostSession(g_pLiveManager, g_pInputDataMgr->m_activeIndex, properties);
    ApplyProperties(properties, false);
    EnterLimbo(LOBBY_JOINING);
    g_pShellContext->ShowStatus(-1, kStatusAnimation, "stxt_limbo_connecting");
    m_isQuickMatch = false;
}

/** pongFrontendLive::JoinResult @ 0x822FD200 | size: 0x110 */
void pongFrontendLive::JoinResult(int number) {
    g_pGameData->m_unk154 = 0;
    g_pGameData->m_unk14D = false;
    PublishCharacter();
    g_pGameData->m_level = kDefaultLevel;

    const int controller = g_pInputDataMgr->m_activeIndex;
    const int index = m_results[number].m_index;
    const LiveManagerUnlocks::FoundSession& found = g_pLiveManager->m_found[index];
    rage_debugLog("Joining game sessionIndex = %d, host = %s", index, found.m_hostName);
    const bool isRanked = IsRanked();
    pongLiveManager_JoinSession(g_pLiveManager, found.m_session, controller, false, isRanked, nullptr);
    EnterLimbo(LOBBY_JOINING);
    g_pShellContext->ShowStatus(-1, kStatusAnimation, "stxt_limbo_connecting");
    ClearLobby();
    GetModes()->Start(pongnet::kProxy, NetworkClient::kClient);
}

/** pongFrontendLive::WatchResult @ 0x822FD310 | size: 0xE0 */
void pongFrontendLive::WatchResult(int number) {
    g_pGameData->m_unk154 = 0;
    g_pGameData->m_unk14D = false;
    PublishCharacter();
    g_pGameData->m_level = kDefaultLevel;

    const LiveManagerUnlocks::FoundSession& found = g_pLiveManager->m_found[m_results[number].m_index];
    SinglesNetworkClient_D910_g(g_pLiveManager, &found.m_session, g_pInputDataMgr->m_activeIndex, false);
    EnterLimbo(LOBBY_JOINING);
    g_pShellContext->ShowStatus(-1, kStatusAnimation, "stxt_limbo_connecting");
    ClearLobby();
    GetModes()->Start(pongnet::kProxy, NetworkClient::kState3);
}

// ─────────────────────────────────────────────────────────────────────────────
// Search
// ─────────────────────────────────────────────────────────────────────────────

/** Shorter delays first. The original uses the shared code at 0x82329E68. */
int pongFrontendLive::Result::Compare(const void* a, const void* b) {
    const uint32_t first = static_cast<const Result*>(a)->m_ping;
    const uint32_t second = static_cast<const Result*>(b)->m_ping;
    return first < second ? -1 : first > second ? 1 : 0;
}

/** pongFrontendLive::StartSearch @ 0x822FD878 | size: 0xB8 */
void pongFrontendLive::StartSearch(int32_t kind, const pongMatchQuery& query) {
    m_searchState = SEARCH_RUNNING;
    m_searchKind = kind;
    m_areResultsSorted = false;
    g_pShellContext->ShowStatus(-1, kStatusAnimation, "stxt_searching");
    m_isQuickMatch = kind == SEARCH_QUICK;
    for (Result& result : m_results) {
        result = Result();
    }
    pongLiveManager_FindSessions(g_pLiveManager, g_pInputDataMgr->m_activeIndex, query);
}

/** pongFrontendLive::UpdateSearch @ 0x822FD930 | size: 0x288 */
void pongFrontendLive::UpdateSearch() {
    constexpr int kSearchCanceled = 10;     // values of onlineSearchMode
    constexpr int kBackToQuick = 11;
    constexpr int kBackToCustom = 12;

    if (m_searchState == SEARCH_NONE) {
        return;
    }
    int mode = 0;
    m_pMovie->ReadInt("onlineSearchMode", &mode);
    if (mode == kSearchCanceled) {
        const bool hasOwnPage = m_searchKind == SEARCH_CUSTOM || m_searchKind == SEARCH_SPECTATE;
        m_pMovie->SetInt("onlineSearchMode", hasOwnPage ? kBackToCustom : kBackToQuick);
        m_searchState = SEARCH_NONE;
        m_searchKind = SEARCH_NO_KIND;
        HideStatus();
    }

    const LiveManagerUnlocks* const live = g_pLiveManager;
    if (m_searchState == SEARCH_RUNNING && (live->m_searchState == 2 || live->m_searchState == 3)) {
        m_searchState = SEARCH_OVER;
    }
    if (m_searchState != SEARCH_OVER) {
        return;
    }
    if (live->m_foundCount > 0) {
        m_searchState = SEARCH_PINGS;
        return;
    }
    Fail(m_searchKind == SEARCH_SPECTATE ? FAILURE_NOTHING_TO_WATCH : FAILURE_NOTHING_FOUND);
    m_searchState = SEARCH_NONE;
    m_searchKind = SEARCH_NO_KIND;
    HideStatus();
}

/** pongFrontendLive::UpdatePings @ 0x822FDBB8 | size: 0x208 — shows the matches as soon as all delays are known */
void pongFrontendLive::UpdatePings() {
    constexpr int kSearchDone = 6;          // value of onlineSearchMode

    if (!HavePings()) {
        return;
    }
    if (!m_areResultsSorted) {
        qsort(m_results, kMaxFound, sizeof(Result), &Result::Compare);
        m_areResultsSorted = true;
    }
    if (m_searchKind == SEARCH_QUICK) {
        JoinResult(m_result);
        m_searchState = SEARCH_NONE;
        m_searchKind = SEARCH_NO_KIND;
        return;
    }

    int line = 0;
    for (const Result& result : m_results) {
        if (result.m_index >= 0) {
            ShowResult(result.m_index, line);
            ++line;
        }
    }
    const int count = g_pLiveManager->m_foundCount;
    m_pMovie->SetInt("maxOnlineResults", count > kMaxFound ? kMaxFound : count);
    m_pMovie->SetInt("onlineSearchMode", kSearchDone);
    HideStatus();
    m_searchState = SEARCH_NONE;
    m_searchKind = SEARCH_NO_KIND;
}

/** pongFrontendLive::HavePings @ 0x822FDDC0 | size: 0x150 — measures the delays of all matches that were found */
bool pongFrontendLive::HavePings() {
    for (int i = 0; i < g_pLiveManager->m_foundCount; ++i) {
        rage::rlQosQuery& query = g_pLiveManager->m_pingQueries[i];
        if (!query.IsPending()) {
            const rage::rlSessionInfo& session = g_pLiveManager->m_found[i].m_session;
            query.Start(session.m_hostAddress.m_address, session.m_session);
        }
        query.Update();
    }
    for (int i = 0; i < g_pLiveManager->m_foundCount && !m_areResultsSorted; ++i) {
        const LiveManagerUnlocks::PingReport& report = g_pLiveManager->m_pingReports[i];
        if (!report.m_isDone) {
            return false;
        }
        m_results[i].m_index = i;
        m_results[i].m_ping = report.m_hasSucceeded ? report.m_report.m_medianRoundTripMs / 2 : kNoPing;
    }
    return true;
}

/** pongFrontendLive::UpdateResults @ 0x822FDF10 | size: 0x1B8 — the page with the matches that were found */
void pongFrontendLive::UpdateResults() {
    HavePings();
    const int found = g_pLiveManager->m_foundCount;
    const int count = found > kMaxFound ? kMaxFound : found;
    for (int i = 0; i < count; ++i) {
        const int icon = GetConnectionIcon(m_results[i].m_ping);
        if (m_pMovie->FindVariable("onlineConnections") != nullptr) {
            SetLine("onlineConnections", i, icon);
        }
    }

    if (ReadBool("SHOW_GAMER_TAG")) {
        const int selection = ReadInt("currentMatchSelection");
        if (selection >= 0 && selection < count) {
            pongMatchQueryResult values;
            CopyMatchValues(&values, &g_pLiveManager->m_found[m_results[selection].m_index].m_values);
            netGamerId host;
            host.m_id = static_cast<uint64_t>(values.m_hostId.m_value);
            ShowGamerCard(host);
        }
        SetBool("SHOW_GAMER_TAG", false);
    }
}

/** pongFrontendLive::ShowResult @ 0x82300848 | size: 0x240 — writes a match into a line of the list */
void pongFrontendLive::ShowResult(int found, int line) {
    pongMatchQueryResult values;
    CopyMatchValues(&values, &g_pLiveManager->m_found[found].m_values);

    rage_snprintf(m_foundNames[line], kTextSize, "%s", g_pLiveManager->m_found[found].m_hostName);
    SetLine("gamerTags", line, m_foundNames[line]);

    const char* games;
    switch (values.m_gamesPerMatch.m_value) {
    case pongMatchValues::GAMES_2_OF_3:
        games = g_liveTexts.m_threeGames;
        break;
    case pongMatchValues::GAMES_3_OF_5:
        games = g_liveTexts.m_fiveGames;
        break;
    case pongMatchValues::GAMES_1_OF_1:
        games = g_liveTexts.m_oneGame;
        break;
    default:
        games = g_liveTexts.m_threeGames;
        rage_debugLog("Invalid MatchQueryResult_MAIN_QUERY::GAMES_PER_MATCH = %d", values.m_gamesPerMatch.m_value);
        break;
    }
    SetLine("online_GPM", line, games);
    SetLine("online_PPG", line, values.m_pointsPerGame.m_value);
    SetLine("online_PPS", line, values.m_pointsPerServe.m_value);
    SetLine("online_NUM_PLYRS", line, values.m_maxPlayers.m_value);
    SetLine("online_ROUND_TIMER", line, static_cast<int32_t>(static_cast<uint32_t>(values.m_roundTime.m_value) / 60));
    SetLine("online_SPEC", line, values.m_spectators.m_value != 0 ? g_liveTexts.m_spectatorsOn : g_liveTexts.m_spectatorsOff);
}

/** pongFrontendLive::ShowGamerCard @ 0x82300F90 | size: 0x68 */
void pongFrontendLive::ShowGamerCard(const netGamerId& gamer) {
    SetBool("SHOW_GAMER_TAG", false);
    XShowGamerCardUI(static_cast<uint32_t>(g_pInputDataMgr->m_activeIndex), gamer.m_id);
}
