/**
 * rl_stats_writer.cpp — rage::rlStatsWriter
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/rl_stats_writer.hpp"

#include <cstring>

#include "game/network/live_leaderboard.hpp"
#include "game/network/pong_net_game_access.hpp"

extern "C" {
void nop_8240E6D0(const char* format, ...);   // @ 0x8240E6D0 — debug print, empty in retail
bool xam_F4A0_g(const void* session);         // @ 0x8236F4A0 — true if the session has started
int32_t xam_2030_g(const void* row, uint32_t id);        // @ 0x82372030  index of a value, or -1
bool xam_1F78_g(const void* row, int32_t index);         // @ 0x82371F78  true if it is not set
const void* xam_2560_g(const void* row, int32_t index);  // @ 0x82372560  a value, or null
uint32_t CreateEventA(void* attributes, int manualReset, int initialState, const char* name);   // @ 0x82566C88
uint32_t sysThread_WaitTimeout(void* handle, int timeout) __asm__("_sysThread_WaitTimeout");   // @ 0x8242C3B8
void sysIpcHandle_Close(void* handle) __asm__("_sysIpcHandle_Close");                          // @ 0x82566F10
}
uint32_t XSessionWriteStats(uint32_t hSession, uint64_t xuid, uint32_t viewCount, const void* views,
                            void* overlapped);                                                 // @ 0x8256A5D8
uint32_t XGetOverlappedResult(void* overlapped, uint32_t* result, int wait);                   // @ 0x8242BF18
void XUserSetContext(uint32_t userIndex, uint32_t contextId, uint32_t value);                  // @ 0x8257B0E0

using pongnet::Field;
using pongnet::FromGuest;
using pongnet::Pointer;
using pongnet::ToGuest;

namespace rage {

namespace {

// Results of the system functions
constexpr uint32_t kSuccess = 0;            // ERROR_SUCCESS
constexpr uint32_t kIoIncomplete = 0x3E4;   // ERROR_IO_INCOMPLETE
constexpr uint32_t kIoPending = 0x3E5;      // ERROR_IO_PENDING

// Properties and contexts of the Xbox SDK
constexpr uint32_t kRelativeScore = 0x1000800A;   // X_PROPERTY_RELATIVE_SCORE
constexpr uint32_t kSessionTeam = 0x1000800B;     // X_PROPERTY_SESSION_TEAM
constexpr uint32_t kContextGameType = 0x800A;     // X_CONTEXT_GAME_TYPE
constexpr uint32_t kContextGameMode = 0x800B;     // X_CONTEXT_GAME_MODE
constexpr uint32_t kSkillLeaderboard = 0xFFFF0000;   // X_STATS_VIEW_SKILL
constexpr uint8_t  kTypeInt32 = 1;                // XUSER_DATA_TYPE_INT32

bool IsPendingResult(uint32_t result) {
    return result == kIoPending || result == kIoIncomplete;
}

/** The function 0x823724B0, which is private to xam_utils.c. -1 for a type a row cannot hold. */
int GetTypeSize(uint8_t type) {
    switch (type) {
    case 0: case 1: case 5:
        return 4;
    case 2: case 7:
        return 8;
    default:
        return -1;
    }
}

/**
 * SetGameContexts @ 0x82424418 | size: 0xD4
 * Tells the system the type and the mode of the game that the session was made for.
 */
void SetGameContexts(void* session) {
    constexpr int kAttributes = 0xB4;   // a LeaderboardRow with the contexts
    constexpr int kOwner = 0x44, kUserIndex = 0x24;

    const void* attributes = &Field<uint8_t>(session, kAttributes);
    const auto read = [attributes](uint32_t contextId) {
        const int32_t index = xam_2030_g(attributes, contextId);
        const void* value = xam_1F78_g(attributes, index) ? nullptr : xam_2560_g(attributes, index);
        const auto* attribute = static_cast<const live::LeaderboardValue*>(value);
        uint32_t result = 0;   // the original reads address 0 if the context is not set
        if (attribute != nullptr) {
            std::memcpy(&result, &attribute->m_value, sizeof(result));
        }
        return result;
    };
    const uint32_t gameType = read(kContextGameType);
    const uint32_t gameMode = read(kContextGameMode);
    const uint32_t user = Field<uint32_t>(Pointer(session, kOwner), kUserIndex);
    XUserSetContext(user, kContextGameType, gameType);
    XUserSetContext(user, kContextGameMode, gameMode);
}

} // namespace

/** rlStatsWriter::~rlStatsWriter @ 0x82423D98 | size: 0x70. Gives a write five seconds to end. */
rlStatsWriter::~rlStatsWriter() {
    constexpr uint32_t kTimeoutMs = 5000;
    if (IsPending()) {
        nop_8240E6D0("Destructor called while write is pending");
        sysThread_WaitTimeout(FromGuest(m_hEvent), kTimeoutMs);
        sysIpcHandle_Close(FromGuest(m_hEvent));
    }
    // The destructor of the list, 0x824244F0, takes the remaining iterators off it.
    while (m_handlers.m_pFirstIterator != nullptr) {
        m_handlers.m_pFirstIterator->Detach();
    }
}

void rlStatsWriter::SetStatus(Status status) {
    if (status != m_status) {
        m_status = status;
        rlNotifier_Notify(&m_handlers, this, 0, nullptr);   // the copy 0x82373368
    }
}

void rlStatsWriter::PrepareOverlapped() {
    m_overlapped = {};
    if (m_hEvent == 0) {
        m_hEvent = CreateEventA(nullptr, 0, 0, nullptr);
    }
    m_overlapped.m_hEvent = m_hEvent;
}

rlStatsWriter::Status rlStatsWriter::StartWrite(void* session, const netGamerId& gamer, int viewCount) {
    constexpr int kHandle = 0x6E0, kArbitrationHandle = 0x6E4;   // the second one is used if it exists
    constexpr int kXuid = 0x10;                                  // in a netGamerId
    SetGameContexts(session);
    uint32_t handle = Field<uint32_t>(session, kArbitrationHandle);
    if (handle == 0) {
        handle = Field<uint32_t>(session, kHandle);
    }
    const uint64_t xuid = Field<uint64_t>(const_cast<netGamerId*>(&gamer), kXuid);
    const uint32_t result = XSessionWriteStats(handle, xuid, static_cast<uint32_t>(viewCount), m_views, &m_overlapped);
    if (result == kSuccess) {
        return kSucceeded;
    }
    if (IsPendingResult(result)) {
        return kPending;
    }
    // The original also prints the extended error and its name.
    nop_8240E6D0("%s:%d", "XSessionWriteStats()", result);
    return kIdle;
}

/** rlStatsWriter::Write @ 0x82423E08 | size: 0x338 */
bool rlStatsWriter::Write(void* session, const netGamerId& gamer, rlStatsRow* const* rows, int count) {
    constexpr int kPropertySize = 8;
    Status status = kIdle;
    if (!xam_F4A0_g(session)) {
        nop_8240E6D0("Cannot write stats - session is not in progress");
    } else if (IsPending()) {
        nop_8240E6D0("Attempt to write stats while another write is pending");
    } else {
        PrepareOverlapped();
        Property* property = m_properties;
        for (int i = 0; i < count; ++i) {
            const void* values = rows[i]->m_pValues;
            nop_8240E6D0("Writing to leaderboard:0x%08x for gamer:\"%s\"...", rows[i]->m_leaderboard, &gamer);
            View& view = m_views[i];
            view.m_leaderboard = rows[i]->m_leaderboard;
            view.m_propertyCount = 0;
            view.m_pProperties = ToGuest(property);

            const int32_t valueCount = values != nullptr ? *static_cast<const int32_t*>(values) : 0;
            for (int32_t k = 0; k < valueCount; ++k) {
                if (xam_1F78_g(values, k)) {
                    continue;
                }
                ++view.m_propertyCount;
                const auto* value = static_cast<const live::LeaderboardValue*>(xam_2560_g(values, k));
                property->m_id = value != nullptr ? value->m_columnId : 0xFFFFFFFF;
                property->m_type = value != nullptr ? value->m_type : 0xFF;
                if (value != nullptr && GetTypeSize(value->m_type) <= kPropertySize) {
                    std::memcpy(property->m_value, &value->m_value, kPropertySize);
                }
                ++property;
            }
        }
        status = StartWrite(session, gamer, count);
    }
    SetStatus(status);
    return status != kIdle;
}

/** rlStatsWriter::WriteRelativeScore @ 0x82424140 | size: 0x1EC */
bool rlStatsWriter::WriteRelativeScore(void* session, const netGamerId& gamer, int32_t score, int32_t team) {
    nop_8240E6D0("Writing score - gamer:\"%s\", score:%d, teamId:%d...", &gamer, score, team);
    Status status = kIdle;
    if (!xam_F4A0_g(session)) {
        nop_8240E6D0("Cannot write stats - session is not in progress");
    } else if (IsPending()) {
        nop_8240E6D0("Attempt to write stats while another write is pending");
    } else {
        PrepareOverlapped();
        const auto set = [](Property& property, uint32_t id, int32_t value) {
            property.m_id = id;
            property.m_type = kTypeInt32;
            std::memcpy(property.m_value, &value, sizeof(value));
        };
        set(m_properties[0], kRelativeScore, score);
        set(m_properties[1], kSessionTeam, team);
        m_views[0] = {kSkillLeaderboard, 2, ToGuest(m_properties)};
        status = StartWrite(session, gamer, 1);
    }
    SetStatus(status);
    return status != kIdle;
}

/** rlStatsWriter::Update @ 0x82424330 | size: 0xE4 */
void rlStatsWriter::Update() {
    if (!IsPending()) {
        return;
    }
    uint32_t unused;
    const uint32_t result = XGetOverlappedResult(&m_overlapped, &unused, 0);
    if (IsPendingResult(result)) {
        return;
    }
    if (result != kSuccess) {
        // The original also prints the extended error and its name.
        nop_8240E6D0("%s:%d", "XGetOverlappedResult()", result);
    }
    SetStatus(result == kSuccess ? kSucceeded : kFailed);
}

} // namespace rage
