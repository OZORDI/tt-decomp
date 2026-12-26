/**
 * pong_live_manager.cpp — start, end and update of the live manager, and what the console tells about the users
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "game/network/pong_live_manager.hpp"

#include "game/data/gd_game_data.hpp"
#include "game/data/gd_options_data.hpp"
#include "game/match/pong_message_ids.hpp"
#include "game/network/pong_net.hpp"
#include "game/network/pong_net_events.hpp"
#include "game/network/pong_net_game_access.hpp"
#include "game/network/pong_net_game_modes.hpp"
#include "game/network/pong_net_gamer_data.hpp"
#include "game/network/pong_net_message_requester.hpp"
#include "game/pong_controls.hpp"
#include "rage/core/thread_pool.hpp"
#include "rage/network/rl_voice.hpp"
#include "rage/network/sn_events.hpp"
#include "xam/xapi.h"
#include "game/match/event_targets.hpp"

extern "C" void rage_DebugLog(const char* format, ...);   // debug output, empty in the shipped game

namespace {

constexpr int kMatchSession = 0;
constexpr int kSpectatorSession = 1;

// Both libraries are started by the first user of them and stopped by the last one.
int32_t s_onlineLibraryUsers = 0;    // @ 0x82606668
int32_t s_sessionLibraryUsers = 0;   // @ 0x826066C4

void StartOnlineLibrary() {
    if (s_onlineLibraryUsers++ == 0) {
        XOnlineStartup();
        const rage::sysThreadPoolBase::ThreadConfig configs[2] = {};
        rage::g_rlThreadPool.Init(configs);
    }
}

void StopOnlineLibrary() {
    if (--s_onlineLibraryUsers == 0) {
        rage::g_rlThreadPool.Shutdown();
        XOnlineCleanup();
    }
}

void StartSessionLibrary() {
    if (s_sessionLibraryUsers++ == 0) {
        rage::snEventTypeRegistry::AssignIds();
    }
}

void StopSessionLibrary() {
    if (--s_sessionLibraryUsers == 0) {
        rage::GetEventTypes().Clear();
    }
}

/** Tells the game that something about a user has been read. */
void PostUserEvent(int event, int controller) {
    int32_t argument = controller;
    PostGameMessage(event, kEventToEveryone, 1, &argument);
}

}  // namespace

// ── gamer pictures ──────────────────────────────────────────────────────────

/** Inlined in pongLiveManager::Update. */
void pongLiveManager::PictureWriter::Write(int controller, int32_t pictureId) {
    if (IsPending()) {
        rage_DebugLog("Tried to write a gamer picture, while another write is in progress!");
        return;
    }
    m_state = kIdle;
    m_overlapped = {};
    const uint32_t result = XUserAwardGamerPicture(static_cast<uint32_t>(controller),
                                                   static_cast<uint32_t>(pictureId), 0, &m_overlapped);
    if (result == kErrorIoPending) {
        m_state = kPending;
        rage_DebugLog("Started writing the gamer picture[ %d ] for user[ %d ]", pictureId, controller);
    } else {
        rage_DebugLog("Could not start writing the gamer picture[ %d ] for user[ %d ], ERROR[ %x ]", pictureId,
                      controller, result);
    }
}

/** Inlined in pongLiveManager::Update. */
void pongLiveManager::PictureWriter::Update() {
    if (m_state != kPending) {
        return;
    }
    const uint32_t result = XGetOverlappedResult(&m_overlapped, nullptr, 0);
    if (result == kErrorIoIncomplete) {
        return;
    }
    if (result == 0) {
        rage_DebugLog("Finished writing the gamer picture!");
    } else {
        rage_DebugLog("Could not write the gamer picture, ERROR[ %x ]", result);
    }
    m_state = kIdle;
}

// ── life ────────────────────────────────────────────────────────────────────

void pongLiveManager::SessionManager::Init(uint16_t port) {
    constexpr int kMaxRemoteGamers = 32;
    sysMemSimpleAllocator_BeginLayer(&m_allocator);
    m_pGamerPool = new rage::atPoolBase(sizeof(Gamer), kMaxRemoteGamers);
    m_gamerCount = 0;
    m_maxGamers = kMaxRemoteGamers;
    snSessionManager::Init(reinterpret_cast<sysMemAllocator*>(&m_allocator), port);
}

/** SessionManager::Shutdown @ 0x823A9DA8 | size: 0xE0 */
void pongLiveManager::SessionManager::Shutdown() {
    snSessionManager::Shutdown();
    delete m_pGamerPool;
    m_pGamerPool = nullptr;
    m_maxGamers = 0;
    m_gamerCount = 0;
    sysMemSimpleAllocator_EndLayer(&m_allocator, "pongLiveManager", nullptr);
    SetCallbacks(GamerCallback(), GamerCallback());
}

/** pongLiveManager::pongLiveManager @ 0x823AA128 | size: 0xD18 */
pongLiveManager::pongLiveManager() {}

/** pongLiveManager::~pongLiveManager [vtable slot 0] @ 0x823AAE40, body @ 0x823AAF98 | size: 0x608 */
pongLiveManager::~pongLiveManager() {}

void pongLiveManager::ResetSessions() {
    for (int i = 0; i < rage::snSessionManager::kSessionCount; ++i) {
        m_sessions[i].Reset();
        m_sessions[i].m_index = i;
    }
}

/** pongLiveManager::Init @ 0x823AB5A0 | size: 0xA20 */
void pongLiveManager::Init() {
    constexpr uint32_t kMessageGroups = 0x92;
    // XACHIEVEMENT_SIZE_FULL of the Xbox libraries: the texts have up to 32, 100 and 100 characters.
    constexpr size_t kAchievementSize = sizeof(XACHIEVEMENT_DETAILS) + (32 + 100 + 100) * sizeof(uint16_t);

    StartOnlineLibrary();
    StartSessionLibrary();
    m_sessionManager.Init(static_cast<uint16_t>(g_pGameData->m_networkVersion));
    m_pOnlineCheck = new OnlineCheck;
    m_sessionManager.SetCallbacks({this, &OnNewGamer}, {this, &OnDeleteGamer});
    m_finder.Init(&m_sessionManager.GetConnections());

    for (int i = 0; i < rage::snSessionManager::kSessionCount; ++i) {
        m_sessionHandlers[i].Bind<pongLiveManager, &pongLiveManager::OnSessionEvent>(this);
        GetNetSession(i)->AddHandler(&m_sessionHandlers[i]);
    }
    m_finderHandler.Bind<pongLiveManager, &pongLiveManager::OnFinderEvent>(this);
    m_finderHandler.Register(m_finder.GetNotifier());
    m_searchState = 0;
    ClearFoundSessions();
    for (int i = 0; i < kMaxFound; ++i) {
        m_pingHandlers[i].Bind<pongLiveManager, &pongLiveManager::OnPing>(this);
        m_pingHandlers[i].Register(m_pingQueries[i].GetNotifier());
    }

    for (int i = 0; i < kMaxGamers; ++i) {
        m_profileHandlers[i].Bind<pongLiveManager, &pongLiveManager::OnProfileRead>(this);
        m_profileHandlers[i].Register(m_profileReaders[i].GetNotifier());
        m_needsProfile[i] = false;
        m_hasNewSettings[i] = false;

        m_achievementHandlers[i].Bind<pongLiveManager, &pongLiveManager::OnAchievementsRead>(this);
        m_awardHandlers[i].Bind<pongLiveManager, &pongLiveManager::OnAchievementWritten>(this);
        m_achievementHandlers[i].Register(m_achievementReaders[i].GetNotifier());
        m_awardHandlers[i].Register(m_achievementWriters[i].GetNotifier());
        m_pAchievementBuffers[i] = new uint8_t[kAchievementCount * kAchievementSize];
        m_pendingAchievements[i].m_count = 0;
        m_needsAchievements[i] = false;

        m_friendsHandlers[i].Bind<pongLiveManager, &pongLiveManager::OnFriendsRead>(this);
        m_friendsHandlers[i].Register(m_friendsReaders[i].GetNotifier());
        m_needsFriends[i] = false;
        m_pendingPictures[i].m_count = 0;

        m_gamerHandlers[i].Bind<pongLiveManager, &pongLiveManager::OnGamerEvent>(this);
        m_gamerHandlers[i].Register(m_gamers[i].GetNotifier());
        m_gamers[i].InitLocal(i);
    }
    InitStatsReads();
    RegisterMessageSink(this, kMessageGroups);

    m_opponentPlayer = -1;
    m_hasJoinRequest = false;
    m_joinRequest.Clear();
    ResetSessions();
    m_gamerCache.m_playerCount = 0;
    m_spectatorCache.m_count = 0;
    m_hasSessionTime = false;
    m_pRequester = new SessionMessageRequester;
    m_pRequester->Start(nullptr);
    SetMemberPolicies();
}

/** pongLiveManager::Shutdown @ 0x823ABFC0 | size: 0x428. The manager stays in the list of message sinks. */
void pongLiveManager::Shutdown() {
    for (int i = 0; i < kMaxGamers; ++i) {
        m_gamers[i].GetNotifier().Remove(&m_gamerHandlers[i]);
        m_profileReaders[i].GetNotifier().Remove(&m_profileHandlers[i]);
        m_achievementReaders[i].GetNotifier().Remove(&m_achievementHandlers[i]);
        m_achievementWriters[i].GetNotifier().Remove(&m_awardHandlers[i]);
        m_friendsReaders[i].GetNotifier().Remove(&m_friendsHandlers[i]);
        delete[] m_pAchievementBuffers[i];
        m_pAchievementBuffers[i] = nullptr;
        m_gamers[i].Shutdown();
    }
    m_statsReader.m_notifier.Remove(&m_statsHandler);
    m_finder.GetNotifier().Remove(&m_finderHandler);
    for (int i = 0; i < rage::snSessionManager::kSessionCount; ++i) {
        GetNetSession(i)->GetNotifier().Remove(&m_sessionHandlers[i]);
    }
    for (int i = 0; i < kMaxFound; ++i) {
        m_pingQueries[i].GetNotifier().Remove(&m_pingHandlers[i]);
    }
    m_sessionManager.Shutdown();
    delete m_pOnlineCheck;
    m_pOnlineCheck = nullptr;
    StopSessionLibrary();
    StopOnlineLibrary();

    ResetSessions();
    m_opponentPlayer = -1;
    m_hasJoinRequest = false;
    m_joinRequest.Clear();
    m_hasSessionTime = false;
    delete m_pRequester;
    m_pRequester = nullptr;
    // The memory of m_tournamentReads is lost here in the original.
    delete[] static_cast<uint8_t*>(m_exhibitionReads.m_pBuffer);
    m_exhibitionReads.m_pBuffer = nullptr;
}

// ── update ──────────────────────────────────────────────────────────────────

void pongLiveManager::StartRequests(int controller) {
    constexpr int kMaxFriends = 10;

    Gamer& gamer = m_gamers[controller];
    rage::rlGamerProfileReader& profileReader = m_profileReaders[controller];
    rage::rlGamerProfileWriter& profileWriter = m_profileWriters[controller];
    if (!profileWriter.IsPending() && !profileReader.IsPending()) {
        if (m_needsProfile[controller] && gamer.IsSignedIn()) {
            m_needsProfile[controller] = false;
            profileReader.Read(&gamer, &gamer, &gamer.m_settings);
        } else if (m_hasNewSettings[controller]) {
            m_hasNewSettings[controller] = false;
            profileWriter.Write(&gamer, &gamer.m_settings);
        }
    }

    rage::rlAchievementReader& achievementReader = m_achievementReaders[controller];
    rage::rlAchievementWriter& achievementWriter = m_achievementWriters[controller];
    if (!achievementWriter.IsPending() && !achievementReader.IsPending()) {
        PendingAchievements& pending = m_pendingAchievements[controller];
        if (m_needsAchievements[controller]) {
            m_needsAchievements[controller] = false;
            achievementReader.Read(&gamer, &gamer,
                                   reinterpret_cast<XACHIEVEMENT_DETAILS*>(m_pAchievementBuffers[controller]),
                                   kAchievementCount);
        } else if (pending.m_count > 0) {
            --pending.m_count;
            achievementWriter.Write(&gamer, static_cast<uint32_t>(pending.m_ids[pending.m_count]));
        }
    }

    if (m_needsFriends[controller] && !m_friendsReaders[controller].IsPending()) {
        m_needsFriends[controller] = false;
        gamer.m_friendCount = 0;
        m_friendsReaders[controller].Read(&gamer, 0, gamer.m_friends, kMaxFriends);
    }

    PendingPictures& pictures = m_pendingPictures[controller];
    if (!m_pictureWriters[controller].IsPending() && pictures.m_count > 0) {
        --pictures.m_count;
        m_pictureWriters[controller].Write(controller, pictures.m_ids[pictures.m_count]);
    }
}

void pongLiveManager::StartStatsRead() {
    if (m_statsReadMode == kNoStatsRead || m_statsReader.IsPending()) {
        return;
    }
    netGamerId gamers[kMaxGamers];
    for (int i = 0; i < kMaxGamers; ++i) {
        gamers[i] = m_gamers[i].GetId();
    }
    if (m_statsReadMode == kExhibitionStats) {
        m_statsReader.ReadGamers(gamers, kMaxGamers, m_exhibitionReads.m_pViews, 6, m_exhibitionReads.m_pBuffer,
                                 static_cast<uint32_t>(m_exhibitionReads.m_bufferSize));
    } else if (m_statsReadMode == kTournamentStats) {
        m_statsReader.ReadGamers(gamers, kMaxGamers, m_tournamentReads.m_pViews, 8, m_tournamentReads.m_pBuffer,
                                 static_cast<uint32_t>(m_tournamentReads.m_bufferSize));
    }
}

/** Forgets the gamers of the sessions that do not exist any more, and the caches with the last session. */
void pongLiveManager::RemoveUnusedGamers() {
    bool hasSession = false;
    bool hasRemoved = false;
    for (int i = 0; i < rage::snSessionManager::kSessionCount; ++i) {
        Session& session = m_sessions[i];
        if (!session.m_isUsed) {
            continue;
        }
        if (GetNetSession(i)->Exists()) {
            hasSession = true;
            continue;
        }
        session.m_isUsed = false;
        for (Gamer*& gamer : session.m_pGamers) {
            gamer = nullptr;
        }
        hasRemoved = true;
    }
    if (!hasSession && hasRemoved) {
        rage_DebugLog("Gamer caches cleared!");
        m_gamerCache.m_playerCount = 0;
        m_spectatorCache.m_count = 0;
    }
}

/** pongLiveManager::Update @ 0x823AC3E8 | size: 0x750 */
void pongLiveManager::Update() {
    for (int i = 0; i < kMaxGamers; ++i) {
        StartRequests(i);
        StartStatsRead();
        m_gamers[i].Update();
        m_profileReaders[i].Update();
        m_profileWriters[i].Update();
        m_achievementReaders[i].Update();
        m_achievementWriters[i].Update();
        m_friendsReaders[i].Update();
        m_pictureWriters[i].Update();
    }
    m_statsReader.Update();

    const int time = static_cast<int>(GetTickCount());
    m_sessionManager.Update(time);
    m_finder.Update(time);
    m_presence.Update();
    RemoveUnusedGamers();
    if (m_pRequester->m_status == SessionMessageRequester::kWaiting) {
        m_pRequester->Update();
    }
    UpdateTalkers();
    UpdateSessionClock();
    g_pVoice->Update(GetTickCount());
}

// ── events of the game ──────────────────────────────────────────────────────

/** pongLiveManager::Process [vtable slot 1] @ 0x823B22B8 | size: 0x408 */
void pongLiveManager::Process(const pongMessage* message) {
    // Values of kGamerStep that this function uses.
    constexpr int kLoading = 5, kPlaying = 6, kMatchEnds = 7, kMatchOver = 8;

    Gamer* const gamer = GetGamer(g_pInputDataMgr->m_activeIndex);
    switch (message->m_id) {
    case msgGame::kEnterGameState:
        if (gamer != nullptr) {
            SetGamerStep(gamer, kPlaying);
        }
        break;
    case msgGame::kEnterLoadingState:
        if (gamer != nullptr) {
            SetGamerStep(gamer, kLoading);
        }
        break;
    case msgUI::kJoinFromHudCanceled:
        m_hasJoinRequest = false;
        break;
    case msgGame::kMatchComplete:
        if (PongNet::Get()->m_pGameModes != nullptr && PongNet::Get()->m_pGameModes->m_mode == 0 && gamer != nullptr) {
            SetGamerStep(gamer, kMatchEnds);
        }
        break;
    case msgGame::kTourneyComplete:
        if (gamer != nullptr) {
            SetGamerStep(gamer, kMatchEnds);
        }
        break;
    case msgGame::kEnterFrontend:
        if (gamer != nullptr && GetGamerStep(gamer) >= kLoading) {
            SetGamerStep(gamer, kMatchOver);
            SetTournamentMatch(gamer, -1);
            if (GetGamerRole(gamer) == kRoleSpectator) {
                SetGamerRole(gamer, kRolePlayer);
            }
        }
        break;
    case msgNet::kSpectatorCutOff:
        if (gamer != nullptr) {
            SetPlaying(gamer, false);
        }
        break;
    case msgUI::kVibChangedInGame: {
        int controller;
        message->ReadArguments("i", &controller);
        Gamer* const user = GetGamer(controller);
        if (user != nullptr && user->IsSignedIn()) {
            const bool isWanted = g_pOptionsData->m_profiles[controller].m_bVibration;
            if (user->m_settings.IsVibrationWanted() != isWanted) {
                user->m_settings.SetWantsVibration(isWanted);
                m_hasNewSettings[controller] = true;
            }
        }
        break;
    }
    }
}

// ── events of the console ───────────────────────────────────────────────────

/** pongLiveManager::OnFinderEvent @ 0x823B2D18 | size: 0x1D0, called by 0x823B3EC8 */
void pongLiveManager::OnFinderEvent(rage::snSessionFinder*, rage::snSessionFinder::NotifyCode code,
                                    rage::snNotifyBase* notification) {
    constexpr int kFound = 2, kFoundNothing = 3;

    switch (code) {
    case rage::snSessionFinder::kSyslinkRequest:
        rage_DebugLog("A system link request occurred!");
        if (GetNetSession(kMatchSession)->GetOnlineSession().GetConfig().m_type == rage::rlSession::kSystemLink) {
            rage_DebugLog("A system link request occurred - accepting it?");
            dynamic_cast<rage::snNotifySyslinkRequest*>(notification)->m_isAccepted = true;
        }
        break;
    case rage::snSessionFinder::kFoundSyslink: {
        m_searchState = kFound;
        rage_DebugLog("A system link session was found!!!");
        const auto* const found = dynamic_cast<rage::snNotifyFoundSyslink*>(notification);
        if (m_foundCount < kMaxFound) {
            m_found[m_foundCount++] = found->m_detail;
        }
        break;
    }
    case rage::snSessionFinder::kFoundOnline: {
        m_searchState = kFound;
        rage_DebugLog("An online session was found!");
        const auto* const found = dynamic_cast<rage::snNotifyFoundOnline*>(notification);
        if (m_foundCount < kMaxFound) {
            m_found[m_foundCount++] = found->m_detail;
        }
        break;
    }
    case rage::snSessionFinder::kFoundNothing:
        rage_DebugLog("No search results were found!");
        m_searchState = kFoundNothing;
        break;
    }
}

/** pongLiveManager::OnPing @ 0x823B2EE8 | size: 0xF0, called by 0x823B3ED0 */
void pongLiveManager::OnPing(rage::rlQos* query, rage::rlQos::NotifyCode code,
                             rage::rlQos::QosResult* report) {
    const int index = static_cast<int>(query - m_pingQueries);
    PingReport& result = m_pingReports[index];
    switch (static_cast<int>(code)) {
    case rage::rlQos::kSucceeded:
        result.m_hasSucceeded = true;
        result.m_report = *report;
        rage_DebugLog("latency for session %d = %d ms", index, report->m_medianRoundTripMs / 2);
        break;
    case -1:   // rlQos does not send these two
    case 0:
    case rage::rlQos::kFailed:
        result.m_hasSucceeded = false;
        break;
    }
    result.m_isDone = true;
}

/** pongLiveManager::OnProfileRead @ 0x823B0BB8 | size: 0x70, called by 0x823B3ED8 */
void pongLiveManager::OnProfileRead(rage::rlGamerProfileReader* reader, rage::rlGamerProfileReader::NotifyCode code,
                                    void*) {
    if (code == rage::rlGamerProfileReader::kStatusChanged &&
        reader->GetStatus() == rage::rlGamerProfileReader::kSucceeded) {
        PostUserEvent(msgUI::kProfileLoaded, static_cast<int>(reader - m_profileReaders));
    }
}

/** pongLiveManager::OnAchievementsRead @ 0x823B0C28 | size: 0x70, called by 0x823B3EE0 */
void pongLiveManager::OnAchievementsRead(rage::rlAchievementReader* reader,
                                         rage::rlAchievementReader::NotifyCode code, void*) {
    if (code == rage::rlAchievementReader::kStatusChanged &&
        reader->GetStatus() == rage::rlAchievementReader::kSucceeded) {
        PostUserEvent(msgUI::kAchievementsLoaded, static_cast<int>(reader - m_achievementReaders));
    }
}

/** pongLiveManager::OnFriendsRead @ 0x823B0C98 | size: 0xA0, called by 0x823B3EE8 */
void pongLiveManager::OnFriendsRead(rage::rlFriendsReader* reader, rage::rlFriendsReader::NotifyCode code, void*) {
    if (code == rage::rlFriendsReader::kStatusChanged && reader->GetStatus() == rage::rlFriendsReader::kSucceeded) {
        const int controller = static_cast<int>(reader - m_friendsReaders);
        PostUserEvent(msgUI::kFriendsLoaded, controller);
        m_gamers[controller].m_friendCount = m_friendsReaders[controller].GetCount();
    }
}

// ── who may play online ─────────────────────────────────────────────────────

/**
 * pongLiveManager_CheckOnline @ 0x823D3FF8 | size: 0x148
 * False if one of the users may not play online; `error` tells why.
 */
bool pongLiveManager_CheckOnline(pongLiveManager::OnlineCheck* check, int32_t* error) {
    enum { kNone = 0, kNoPrivilege = 1, kIsGuest = 2, kNotSignedIn = 3, kNotOnline = 4 };
    constexpr uint32_t kPrivilegeMultiplayer = 254;   // XPRIVILEGE_MULTIPLAYER_SESSIONS

    *error = kNone;
    for (int i = 0; i < pongLiveManager::kMaxGamers; ++i) {
        if (!check->m_users[i]) {
            continue;
        }
        const Gamer* const gamer = g_pLiveManager->GetGamer(i);
        if (!gamer->IsSignedIn()) {
            *error = kNotSignedIn;
            return false;
        }
        if (!check->m_needsLive) {
            continue;
        }
        if (!gamer->IsOnline()) {
            *error = kNotOnline;
        } else if (!gamer->HasPrivilege(kPrivilegeMultiplayer)) {
            *error = kNoPrivilege;
        } else if (gamer->GetId().IsGuest()) {
            *error = kIsGuest;
        } else {
            continue;
        }
        return false;
    }
    return true;
}
