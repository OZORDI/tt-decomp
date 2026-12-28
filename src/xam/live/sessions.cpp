/**
 * sessions.cpp - the requests that the console's libraries send to Xbox Live
 * Rockstar Presents Table Tennis
 *
 * src/crt/xapi_session.c packs the arguments of each function of the SDK into a structure and sends it with
 * XMsgStartIORequest. A session of a system link, or of this console alone, exists only here; one of the online service has
 * an id from the server.
 */
#include "xam/session.h"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "crt/crt_internal.h"
#include "platform/host_achievements.h"
#include "platform/host_log.h"
#include "xam/input.h"
#include "xam/kernel_object.h"
#include "xam/live/buffer.hpp"
#include "xam/live/console_network.h"
#include "xam/live/player.h"
#include "xam/live/requests.hpp"
#include "xam/live/service.hpp"
#include "xam/live/stats.hpp"
#include "xam/user.h"
#include "xam/winsock.h"

namespace xlive {
namespace {

using requests::Outcome;
using requests::Queue;

constexpr uint32_t kErrorFunctionFailed = 1627;
constexpr uint32_t kErrorInvalidHandle = 6;
constexpr int32_t kFailed = static_cast<int32_t>(0x80004005);               // E_FAIL
constexpr int32_t kResultsTooLarge = static_cast<int32_t>(0x80155207);      // XONLINE_E_SESSION_INSUFFICIENT_BUFFER

// ── Values of the player ────────────────────────────────────────────────────

/** What the game says about the player and the match. A new session gets it, and friends read it. */
struct Values {
    std::mutex m_mutex;
    std::map<uint32_t, uint32_t> m_contexts;
    std::map<uint32_t, int64_t> m_properties;
    bool m_isReported = true;           // the server gets the last values
};

Values& GetValues() {
    static Values& s_values = *new Values;
    return s_values;
}

std::string GetIdText(uint32_t id) { return ToHex(id).substr(8); }

json GetContexts() {
    json contexts = json::object();
    const std::lock_guard lock(GetValues().m_mutex);
    for (const auto& [id, value] : GetValues().m_contexts) {
        contexts[GetIdText(id)] = value;
    }
    return contexts;
}

json GetProperties() {
    json properties = json::object();
    const std::lock_guard lock(GetValues().m_mutex);
    for (const auto& [id, value] : GetValues().m_properties) {
        properties[GetIdText(id)] = value;
    }
    return properties;
}

/** Several values change together, so the report waits for a moment. */
void ReportPresence() {
    constexpr auto kWaitTime = std::chrono::milliseconds(300);
    {
        const std::lock_guard lock(GetValues().m_mutex);
        if (!GetValues().m_isReported) {
            return;
        }
        GetValues().m_isReported = false;
    }
    requests::Post(Queue::kReports, [kWaitTime] {
        std::this_thread::sleep_for(kWaitTime);
        {
            const std::lock_guard lock(GetValues().m_mutex);
            GetValues().m_isReported = true;
        }
        Call("POST", "presence", {{"contexts", GetContexts()}, {"properties", GetProperties()}});
    });
}

/** Only whole numbers: the game has no others that anybody else reads. */
bool ReadNumber(uint32_t id, const void* pValue, int64_t* pNumber) {
    enum : uint32_t { kInt32 = 1, kInt64 = 2 };
    const uint32_t type = id >> 28;
    if (type == kInt32) {
        int32_t number;
        std::memcpy(&number, pValue, sizeof(number));
        *pNumber = number;
    } else if (type == kInt64) {
        std::memcpy(pNumber, pValue, sizeof(*pNumber));
    }
    return type == kInt32 || type == kInt64;
}

// ── Sessions ────────────────────────────────────────────────────────────────

/** Only the thread of Queue::kSessions uses the fields. */
struct Session {
    std::string m_id;                   // empty if the server does not know it
    uint64_t m_nonce = 0;
    XSESSION_INFO m_info{};
};
using SessionPointer = std::shared_ptr<Session>;

Outcome GetOutcome(const Reply& reply, const char* pWhat) {
    if (!reply.IsOk()) {
        std::fprintf(stderr, "[live] %s: %s\n", pWhat, reply.GetMessage().c_str());
    }
    return {reply.IsOk() ? 0 : kErrorFunctionFailed, 0, nullptr};
}

Outcome CallSession(const Session& session, const char* pAction, const json& body = nullptr) {
    if (session.m_id.empty()) {
        return {};                      // of this console or the local network: nobody else has to know
    }
    return GetOutcome(Call("POST", "sessions/" + session.m_id + "/" + pAction, body), pAction);
}

void DestroySession(void* pData) {
    const std::unique_ptr<SessionPointer> pointer(static_cast<SessionPointer*>(pData));
    requests::Post(Queue::kSessions, [session = *pointer] {
        CallSession(*session, "detach");        // if XSessionDelete was not called
        session->m_id.clear();
    });
}

/** Null if `object` is no session. */
SessionPointer GetSession(void* object) {
    const auto* const pointer = object != nullptr ? static_cast<const SessionPointer*>(KernelObject_GetDataOf(object)) : nullptr;
    return pointer != nullptr ? *pointer : nullptr;
}

bool IsOnlineSession(uint32_t flags) {
    constexpr uint32_t kOnlyOnline =
        XSESSION_CREATE_USES_PRESENCE | XSESSION_CREATE_USES_STATS | XSESSION_CREATE_USES_MATCHMAKING;
    return (flags & XSESSION_CREATE_USES_PEER_NETWORK) != 0 && (flags & kOnlyOnline) != 0;
}

/** The first byte 0 stands for a system link. */
void MakeLocalInfo(XSESSION_INFO* info, uint64_t* nonce) {
    std::random_device random;
    *info = {};
    for (uint8_t& byte : info->sessionID.ab) {
        byte = static_cast<uint8_t>(random());
    }
    info->sessionID.ab[0] = 0;
    for (uint8_t& byte : info->keyExchangeKey.ab) {
        byte = static_cast<uint8_t>(random());
    }
    XNetGetTitleXnAddr(&info->hostAddress);
    *nonce = static_cast<uint64_t>(random()) << 32 | random() | 1;
}

struct CreateArguments {
    void* session;
    uint32_t flags, publicSlots, privateSlots, user;
    XSESSION_INFO* info;
    uint64_t* nonce;
};

uint32_t Create(const CreateArguments& arguments, XOVERLAPPED* overlapped) {
    const SessionPointer session = GetSession(arguments.session);
    ObDereferenceObject(arguments.session);     // XSessionCreate has added it for this request
    const bool isHost = (arguments.flags & XSESSION_CREATE_HOST) != 0;
    const XSESSION_INFO given = isHost ? XSESSION_INFO{} : *arguments.info;
    return requests::Start(Queue::kSessions, overlapped, [=]() -> Outcome {
        const bool isOnline =
            isHost ? IsOnlineSession(arguments.flags) : given.sessionID.ab[0] == network::kLiveSessionKind;
        if (!isOnline) {
            session->m_info = given;
            if (isHost) {
                MakeLocalInfo(&session->m_info, &session->m_nonce);
            }
        } else {
            uint64_t id;
            std::memcpy(&id, given.sessionID.ab, sizeof(id));
            const Reply reply =
                isHost ? Call("POST", "sessions", {{"flags", arguments.flags},
                                                   {"public_slots", arguments.publicSlots},
                                                   {"private_slots", arguments.privateSlots},
                                                   {"contexts", GetContexts()},
                                                   {"properties", GetProperties()}})
                       : Call("POST", "sessions/" + ToHex(__builtin_bswap64(id)) + "/attach");
            if (!reply.IsOk() || !ReadSessionInfo(reply.m_body, &session->m_info)) {
                return {GetOutcome(reply, "session").m_error | (reply.IsOk() ? kErrorFunctionFailed : 0), 0, nullptr};
            }
            session->m_id = Get(reply.m_body, "id", "");
            session->m_nonce = FromHex(Get(reply.m_body, "nonce", ""));
        }
        return {0, 0, [=] {
            if (isHost) {
                *arguments.info = session->m_info;
            }
            *arguments.nonce = session->m_nonce;
        }};
    });
}

struct ModifyArguments {
    void* session;
    uint32_t flags, publicSlots, privateSlots;
};

/** Without an overlapped the caller only prints an error: a slow server must not stop the picture for that. */
uint32_t Modify(const ModifyArguments& arguments, XOVERLAPPED* overlapped) {
    const auto work = [session = GetSession(arguments.session), arguments]() -> Outcome {
        return CallSession(*session, "modify", {{"flags", arguments.flags},
                                                {"public_slots", arguments.publicSlots},
                                                {"private_slots", arguments.privateSlots},
                                                {"contexts", GetContexts()},
                                                {"properties", GetProperties()}});
    };
    if (overlapped != nullptr) {
        return requests::Start(Queue::kSessions, overlapped, work);
    }
    requests::Post(Queue::kSessions, work);
    Crt_SetLastError(0);
    return 0;
}

struct SessionArguments {
    void* session;
    uint32_t flags;
    uint64_t nonce;
};

uint32_t SendAction(const SessionArguments& arguments, const char* pAction, XOVERLAPPED* overlapped) {
    return requests::Start(Queue::kSessions, overlapped, [session = GetSession(arguments.session), pAction] {
        return CallSession(*session, pAction);
    });
}

/** The caller may close the handle at once, and nothing can go wrong for him: so nobody has to wait. */
uint32_t Delete(const SessionArguments& arguments, XOVERLAPPED* overlapped) {
    const auto work = [session = GetSession(arguments.session)]() -> Outcome {
        CallSession(*session, "detach");
        session->m_id.clear();
        return {};
    };
    if (overlapped != nullptr) {
        return requests::Start(Queue::kSessions, overlapped, work);
    }
    requests::Post(Queue::kSessions, work);
    Crt_SetLastError(0);
    return 0;
}

struct MemberArguments {
    void* session;
    uint32_t count;
    const uint64_t* xuids;
    const uint32_t* users;
    const uint32_t* usePrivateSlots;
};

uint32_t ChangeMembers(const MemberArguments& arguments, const char* pAction, XOVERLAPPED* overlapped) {
    json players = json::array();
    for (uint32_t i = 0; i < arguments.count; ++i) {
        uint64_t xuid = 0;
        if (arguments.xuids != nullptr) {
            xuid = arguments.xuids[i];
        } else {
            XamUserGetXUID(arguments.users[i], 0, &xuid);
        }
        const bool isPrivate = arguments.usePrivateSlots != nullptr && arguments.usePrivateSlots[i] != 0;
        players.push_back({{"xuid", ToHex(xuid)}, {"is_private", isPrivate}});
    }
    return requests::Start(Queue::kSessions, overlapped, [=, session = GetSession(arguments.session)] {
        return CallSession(*session, pAction, {{"players", players}});
    });
}

struct ArbitrateArguments {
    void* session;
    uint32_t flags;
    uint64_t nonce;
    uint32_t timeout, resultSize;
    XSESSION_REGISTRATION_RESULTS* results;
};

uint32_t Arbitrate(const ArbitrateArguments& arguments, XOVERLAPPED* overlapped) {
    constexpr size_t kMostPlayersOfConsole = 4, kMostPlayers = 32;      // more has no place in the game

    return requests::Start(Queue::kSessions, overlapped, [=, session = GetSession(arguments.session)]() -> Outcome {
        if (session->m_id.empty()) {
            return {kErrorFunctionFailed, 0, nullptr};      // only the service can say who takes part
        }
        const Reply reply =
            Call("POST", "sessions/" + session->m_id + "/arbitrate", {{"nonce", ToHex(arguments.nonce)}});
        if (!reply.IsOk()) {
            return {GetOutcome(reply, "arbitration").m_error, 0, nullptr};
        }
        const json registrants = Get(reply.m_body, "registrants", json::array());
        size_t playerCount = 0;
        bool isPossible = true;
        for (const json& registrant : registrants) {
            const size_t count = Get(registrant, "players", json::array()).size();
            isPossible = isPossible && count <= kMostPlayersOfConsole;
            playerCount += count;
        }
        const size_t size = sizeof(XSESSION_REGISTRATION_RESULTS) + registrants.size() * sizeof(XSESSION_REGISTRANT) +
                            playerCount * sizeof(uint64_t);
        if (!isPossible || playerCount > kMostPlayers || size > arguments.resultSize) {
            return {ERROR_INVALID_PARAMETER, 0, nullptr};
        }
        return {0, 0, [=] {
            Buffer buffer(arguments.results, arguments.resultSize);
            auto* const results = buffer.Add<XSESSION_REGISTRATION_RESULTS>(1);
            results->wNumRegistrants = static_cast<uint32_t>(registrants.size());
            // The game writes a list of all players over this from the start while it reads: so the players come first.
            uint64_t* users = buffer.Add<uint64_t>(playerCount);
            results->rgRegistrants = buffer.Add<XSESSION_REGISTRANT>(registrants.size());
            for (size_t i = 0; i < registrants.size(); ++i) {
                const json players = Get(registrants[i], "players", json::array());
                XSESSION_REGISTRANT& registrant = results->rgRegistrants[i];
                registrant.qwMachineID = FromHex(Get(registrants[i], "machine", ""));
                registrant.bTrustworthiness = 1;
                registrant.bNumUsers = static_cast<uint32_t>(players.size());
                registrant.rgUsers = users;
                for (const json& player : players) {
                    *users++ = FromHex(ReadAs(player, std::string()));
                }
            }
        }};
    });
}

// ── Searching ───────────────────────────────────────────────────────────────

struct SearchArguments {
    uint32_t procedure, user, resultCount;
    uint16_t propertyCount, contextCount;
    const XUSER_PROPERTY* properties;
    const XUSER_CONTEXT* contexts;
    uint32_t resultSize;
    XSESSION_SEARCHRESULT_HEADER* results;
    uint32_t userCount;
};

std::u16string GetWideText(const std::string& text) {
    return {text.begin(), text.end()};      // gamertags are ASCII
}

void WriteResult(const json& found, Buffer& buffer, XSESSION_SEARCHRESULT& result) {
    constexpr uint32_t kHostName = 0x40008109;      // X_PROPERTY_GAMER_HOSTNAME
    constexpr uint8_t kText = 4;

    ReadSessionInfo(found, &result.info);
    result.dwOpenPublicSlots = Get(found, "open_public", 0u);
    result.dwOpenPrivateSlots = Get(found, "open_private", 0u);
    result.dwFilledPublicSlots = Get(found, "filled_public", 0u);
    result.dwFilledPrivateSlots = Get(found, "filled_private", 0u);

    const json contexts = Get(found, "contexts", json::object());
    auto* const pContexts = buffer.Add<XUSER_CONTEXT>(contexts.size());
    size_t count = 0;
    for (const auto& [id, value] : contexts.items()) {
        pContexts[count++] = {static_cast<uint32_t>(FromHex(id)), ReadAs(value, 0u)};
    }
    result.cContexts = static_cast<uint32_t>(count);
    result.pContexts = pContexts;

    const json properties = Get(found, "properties", json::object());
    auto* const pProperties = buffer.Add<XUSER_PROPERTY>(properties.size() + 1);
    count = 0;
    for (const auto& [id, value] : properties.items()) {
        XUSER_PROPERTY& property = pProperties[count++];
        property.dwPropertyId = static_cast<uint32_t>(FromHex(id));
        property.value.type = static_cast<uint8_t>(property.dwPropertyId >> 28);
        if (property.value.type == 1) {
            property.value.data.nData = ReadAs(value, 0);
        } else {
            property.value.data.i64Data = ReadAs(value, int64_t{0});
        }
    }
    const std::u16string name = GetWideText(Get(found, "host_name", ""));
    auto* const pName = buffer.Add<uint16_t>(name.size() + 1);
    std::copy(name.begin(), name.end(), pName);
    XUSER_PROPERTY& hostName = pProperties[count++];
    hostName.dwPropertyId = kHostName;
    hostName.value.type = kText;
    hostName.value.data.string.cbData = static_cast<uint32_t>((name.size() + 1) * sizeof(uint16_t));
    hostName.value.data.string.pwszData = pName;
    result.cProperties = static_cast<uint32_t>(count);
    result.pProperties = pProperties;
}

/** More than one result can need. */
size_t GetResultSize(const json& found) {
    constexpr size_t kSpare = 64;       // for alignment
    return sizeof(XSESSION_SEARCHRESULT) + Get(found, "contexts", json::object()).size() * sizeof(XUSER_CONTEXT) +
           (Get(found, "properties", json::object()).size() + 1) * sizeof(XUSER_PROPERTY) +
           (Get(found, "host_name", "").size() + 1) * sizeof(uint16_t) + kSpare;
}

uint32_t Search(const SearchArguments& arguments, XOVERLAPPED* overlapped) {
    json contexts = json::object(), properties = json::object();
    for (uint32_t i = 0; i < arguments.contextCount; ++i) {
        contexts[GetIdText(arguments.contexts[i].dwContextId)] = arguments.contexts[i].dwValue;
    }
    for (uint32_t i = 0; i < arguments.propertyCount; ++i) {
        const XUSER_PROPERTY& property = arguments.properties[i];
        if (int64_t number; ReadNumber(property.dwPropertyId, &property.value.data, &number)) {
            properties[GetIdText(property.dwPropertyId)] = number;
        }
    }
    // Finding matches must not wait for the sessions that are closed at the same time, or the other way round.
    return requests::Start(Queue::kReads, overlapped, [=]() -> Outcome {
        const Reply reply = Call("POST", "sessions/search",
                                 {{"contexts", contexts},
                                  {"properties", properties},
                                  {"count", arguments.resultCount},
                                  {"players", std::max(arguments.userCount, 1u)}});
        if (!reply.IsOk()) {
            return GetOutcome(reply, "search");
        }
        json sessions = Get(reply.m_body, "sessions", json::array());
        size_t size = sizeof(XSESSION_SEARCHRESULT_HEADER), count = 0;
        while (count < sessions.size() && count < arguments.resultCount &&
               size + GetResultSize(sessions[count]) <= arguments.resultSize) {
            size += GetResultSize(sessions[count++]);
        }
        return {0, 0, [=] {
            Buffer buffer(arguments.results, arguments.resultSize);
            auto* const header = buffer.Add<XSESSION_SEARCHRESULT_HEADER>(1);
            auto* const results = buffer.Add<XSESSION_SEARCHRESULT>(count);
            for (size_t i = 0; i < count; ++i) {
                WriteResult(sessions[i], buffer, results[i]);
            }
            header->pResults = results;
            header->dwSearchResults = static_cast<uint32_t>(count);
        }};
    });
}

// ── Results of a match ──────────────────────────────────────────────────────

struct StatsView {                      // XSESSION_VIEW_PROPERTIES
    uint32_t id;
    uint32_t propertyCount;
    const XUSER_PROPERTY* properties;
};

struct WriteStatsArguments {
    void* session;
    uint64_t xuid;
    uint32_t viewCount;
    const StatsView* views;
};

uint32_t WriteStats(const WriteStatsArguments& arguments, XOVERLAPPED* overlapped) {
    json views = json::array();
    for (uint32_t i = 0; i < arguments.viewCount; ++i) {
        const StatsView& view = arguments.views[i];
        json properties = json::object();
        for (uint32_t k = 0; k < view.propertyCount; ++k) {
            const XUSER_PROPERTY& property = view.properties[k];
            if (int64_t number; ReadNumber(property.dwPropertyId, &property.value.data, &number)) {
                properties[GetIdText(property.dwPropertyId)] = number;
            }
        }
        views.push_back({{"id", view.id}, {"properties", properties}});
    }
    return requests::Start(Queue::kSessions, overlapped,
                           [=, session = GetSession(arguments.session), xuid = arguments.xuid] {
        return CallSession(*session, "stats", {{"xuid", ToHex(xuid)}, {"views", views}});
    });
}

// ── The player ──────────────────────────────────────────────────────────────

struct ContextArguments {
    uint32_t user;
    uint64_t xuid;
    uint32_t context, value;
};

struct PropertyArguments {
    uint32_t user;
    uint64_t xuid;
    uint32_t property, size;
    const void* value;
};

struct AchievementArguments {
    uint32_t count;
    const XUSER_ACHIEVEMENT* achievements;
};

uint32_t WriteAchievements(const AchievementArguments& arguments, XOVERLAPPED* overlapped) {
    std::vector<uint32_t> ids;
    uint64_t xuid = 0;
    for (uint32_t i = 0; i < arguments.count; ++i) {
        if (XamUserGetXUID(arguments.achievements[i].dwUserIndex, 0, &xuid) == 0) {
            ids.push_back(arguments.achievements[i].dwAchievementId);
        }
    }
    const auto count = static_cast<uint32_t>(ids.size());
    if (count > 0) {
        User_AddAchievements(xuid, ids.data(), count);
        HostAchievements_Unlock(ids.data(), count);
        livePlayer_SendAchievements(ids.data(), count);
    }
    return requests::Start(Queue::kReports, overlapped, [] { return Outcome{}; });
}

template <class Arguments>
const Arguments& As(const void* arguments) {
    return *static_cast<const Arguments*>(arguments);
}

}  // namespace
}  // namespace xlive

// ── Imports ─────────────────────────────────────────────────────────────────

using namespace xlive;

int32_t XMsgStartIORequest(uint32_t app, uint32_t message, XOVERLAPPED* overlapped, void* arguments, uint32_t) {
    constexpr uint32_t kLiveApp = 0xFB;

    if (app != kLiveApp) {
        return kFailed;
    }
    uint32_t error = 0;
    switch (message) {
    case 0xB0006: {
        const std::lock_guard lock(GetValues().m_mutex);
        const auto& context = As<ContextArguments>(arguments);
        GetValues().m_contexts[context.context] = context.value;
        break;
    }
    case 0xB0007: {
        const std::lock_guard lock(GetValues().m_mutex);
        const auto& property = As<PropertyArguments>(arguments);
        if (int64_t number; ReadNumber(property.property, property.value, &number)) {
            GetValues().m_properties[property.property] = number;
        }
        break;
    }
    case 0xB0008: error = WriteAchievements(As<AchievementArguments>(arguments), overlapped); break;
    case 0xB0010: error = Create(As<CreateArguments>(arguments), overlapped); break;
    case 0xB0011: error = Delete(As<SessionArguments>(arguments), overlapped); break;
    case 0xB0012: error = ChangeMembers(As<MemberArguments>(arguments), "join", overlapped); break;
    case 0xB0013: error = ChangeMembers(As<MemberArguments>(arguments), "leave", overlapped); break;
    case 0xB0014: error = SendAction(As<SessionArguments>(arguments), "start", overlapped); break;
    case 0xB0015: error = SendAction(As<SessionArguments>(arguments), "end", overlapped); break;
    case 0xB0018: error = Modify(As<ModifyArguments>(arguments), overlapped); break;
    case 0xB001A: error = Arbitrate(As<ArbitrateArguments>(arguments), overlapped); break;
    case 0xB001C: {
        const auto& search = As<SearchArguments>(arguments);
        if (search.resultSize < sizeof(XSESSION_SEARCHRESULT_HEADER) + sizeof(XSESSION_SEARCHRESULT)) {
            return kResultsTooLarge;
        }
        error = Search(search, overlapped);
        break;
    }
    case 0xB0021: error = stats::Read(As<stats::ReadArguments>(arguments), overlapped); break;
    case 0xB0025: error = WriteStats(As<WriteStatsArguments>(arguments), overlapped); break;
    default:
        std::fprintf(stderr, "[live] the request 0x%X is not known\n", message);
        return kFailed;
    }
    if (message == 0xB0006 || message == 0xB0007) {
        ReportPresence();
    }
    (void)error;        // the caller finds it in the XOVERLAPPED or in GetLastError()
    return 0;
}

uint32_t XamSessionCreateHandle(uint32_t* handle) {
    HANDLE opened;
    if (KernelObject_Open(KERNEL_OBJECT_SESSION, new SessionPointer(std::make_shared<Session>()), DestroySession,
                          &opened) < 0) {
        return kErrorFunctionFailed;
    }
    *handle = static_cast<uint32_t>(reinterpret_cast<uintptr_t>(opened));
    return 0;
}

uint32_t XamSessionRefObjByHandle(uint32_t handle, void** object) {
    *object = nullptr;
    const HANDLE opened = reinterpret_cast<HANDLE>(static_cast<uintptr_t>(handle));
    return KernelObject_GetData(opened, KERNEL_OBJECT_SESSION, object) != nullptr ? 0 : kErrorInvalidHandle;
}

uint32_t XInviteGetAcceptedInfo(uint32_t, XINVITE_INFO* info) {
    const std::optional<Invite> invite = GetInvite();
    if (!invite) {
        return kErrorFunctionFailed;
    }
    const XEX_EXECUTION_ID* title;
    XamGetExecutionId(&title);
    *info = {};
    info->xuidInvitee = GetXuid();
    info->xuidInviter = invite->m_inviter;
    info->dwTitleID = title->dwTitleId;
    info->hostInfo = invite->m_info;
    info->fFromGameInvite = invite->m_isInvited;
    return 0;
}

uint32_t XUserMuteListQuery(uint32_t, uint64_t xuid, int32_t* isMuted) {
    *isMuted = IsMuted(xuid);
    return 0;
}

uint32_t XamWriteGamerTile(uint32_t, uint32_t, uint32_t, uint32_t, int32_t, XOVERLAPPED*) {
    HOST_NOT_IMPLEMENTED("pictures of players");
    return ERROR_NOT_SUPPORTED;
}

uint32_t XOnlineStartup(void) {
    WSADATA data;
    return static_cast<uint32_t>(xWSAStartup(2, &data));
}

uint32_t XOnlineCleanup(void) {
    xWSACleanup();
    return 0;
}

int32_t XamGetExecutionId(const XEX_EXECUTION_ID** id) {
    // From the header of default.xex.
    static const XEX_EXECUTION_ID s_id = {0x434C4803, 0x00000001, 0x00000001, 0x545407DF, 0, 0, 0, 0, 0};
    *id = &s_id;
    return 0;
}
