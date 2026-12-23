/**
 * rl_stats_writer.cpp — rage::rlStatsWriter
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/rl_stats_writer.hpp"

#include <cstring>

#include "rage/network/rl_session.hpp"
#include "rage/network/rl_session_internal.hpp"
#include "xam/session.h"
#include "xam/xapi.h"

namespace rage {

namespace {

// Results of the system functions
constexpr uint32_t kSuccess = 0;            // ERROR_SUCCESS

// Properties and contexts of the Xbox SDK
constexpr uint32_t kRelativeScore = 0x1000800A;   // X_PROPERTY_RELATIVE_SCORE
constexpr uint32_t kSessionTeam = 0x1000800B;     // X_PROPERTY_SESSION_TEAM
constexpr uint32_t kContextGameType = 0x800A;     // X_CONTEXT_GAME_TYPE
constexpr uint32_t kContextGameMode = 0x800B;     // X_CONTEXT_GAME_MODE
constexpr uint32_t kSkillLeaderboard = 0xFFFF0000;   // X_STATS_VIEW_SKILL

bool IsPendingResult(uint32_t result) {
    return result == kErrorIoPending || result == kErrorIoIncomplete;
}

} // namespace

/**
 * rlStatsWriter::SetGameContexts @ 0x82424418 | size: 0xD4
 * Tells the system the type and the mode of the game that the session was made for.
 */
void rlStatsWriter::SetGameContexts(const rlSession& session) {
    const rlSchema& attributes = session.GetConfig().m_attributes;
    const auto read = [&attributes](uint32_t contextId) {
        uint32_t value = 0;   // the original reads address 0 if the context is not set
        attributes.GetValue(contextId, &value);
        return value;
    };
    const uint32_t gameType = read(kContextGameType);
    const uint32_t gameMode = read(kContextGameMode);
    const uint32_t user = session.GetOwner()->GetLocalIndex();
    XUserSetContext(user, kContextGameType, gameType);
    XUserSetContext(user, kContextGameMode, gameMode);
}

/** rlStatsWriter::~rlStatsWriter @ 0x82423D98 | size: 0x70. Gives a write five seconds to end. */
rlStatsWriter::~rlStatsWriter() {
    constexpr uint32_t kTimeoutMs = 5000;
    if (IsPending()) {
        nop_8240E6D0("Destructor called while write is pending");
        sysThread_WaitTimeout(m_hEvent, kTimeoutMs);
        sysIpcHandle_Close(m_hEvent);
    }
}

void rlStatsWriter::SetStatus(Status status) {
    if (status != m_status) {
        m_status = status;
        m_notifier.Notify(this, kStatusChanged, nullptr);   // the copy 0x82373368
    }
}

void rlStatsWriter::PrepareOverlapped() {
    m_overlapped = {};
    if (m_hEvent == nullptr) {
        m_hEvent = xam_CreateEvent(nullptr, 0, 0, nullptr);
    }
    m_overlapped.hEvent = m_hEvent;
}

rlStatsWriter::Status rlStatsWriter::StartWrite(void* session, const netGamerId& gamer, int viewCount) {
    const auto& liveSession = *static_cast<const rlSession*>(session);
    SetGameContexts(liveSession);
    const uint32_t result = XSessionWriteStats(liveSession.GetStatsHandle(), gamer.m_id,
                                               static_cast<uint32_t>(viewCount), m_views, &m_overlapped);
    if (result == kSuccess) {
        return kSucceeded;
    }
    if (IsPendingResult(result)) {
        return kPending;
    }
    LogSessionError("XSessionWriteStats()", result, &m_overlapped);
    return kIdle;
}

/** rlStatsWriter::Write @ 0x82423E08 | size: 0x338 */
bool rlStatsWriter::Write(void* session, const netGamerId& gamer, rlStatsRow* const* rows, int count) {
    constexpr int kPropertySize = 8;
    Status status = kIdle;
    if (!static_cast<const rlSession*>(session)->IsInProgress()) {
        nop_8240E6D0("Cannot write stats - session is not in progress");
    } else if (IsPending()) {
        nop_8240E6D0("Attempt to write stats while another write is pending");
    } else {
        PrepareOverlapped();
        Property* property = m_properties;
        for (int i = 0; i < count; ++i) {
            const rlSchema* values = static_cast<const rlSchema*>(rows[i]->m_pValues);
            nop_8240E6D0("Writing to leaderboard:0x%08x for gamer:\"%s\"...", rows[i]->m_leaderboard, &gamer);
            View& view = m_views[i];
            view.m_leaderboard = rows[i]->m_leaderboard;
            view.m_propertyCount = 0;
            view.m_pProperties = property;

            const int32_t valueCount = values != nullptr ? values->GetFieldCount() : 0;
            for (int32_t k = 0; k < valueCount; ++k) {
                if (values->IsNil(k)) {
                    continue;
                }
                ++view.m_propertyCount;
                const rlSchema::Field* value = values->GetField(k);
                property->m_id = value != nullptr ? value->m_id : 0xFFFFFFFF;
                property->m_type = value != nullptr ? value->m_type : 0xFF;
                if (value != nullptr && rlSchema::GetTypeSize(value->m_type) <= kPropertySize) {
                    std::memcpy(property->m_value, value->m_value, kPropertySize);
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
    if (!static_cast<const rlSession*>(session)->IsInProgress()) {
        nop_8240E6D0("Cannot write stats - session is not in progress");
    } else if (IsPending()) {
        nop_8240E6D0("Attempt to write stats while another write is pending");
    } else {
        PrepareOverlapped();
        const auto set = [](Property& property, uint32_t id, int32_t value) {
            property.m_id = id;
            property.m_type = rlSchema::kInt32;
            std::memcpy(property.m_value, &value, sizeof(value));
        };
        set(m_properties[0], kRelativeScore, score);
        set(m_properties[1], kSessionTeam, team);
        m_views[0] = {kSkillLeaderboard, 2, m_properties};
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
        LogSessionError("XGetOverlappedResult()", result, &m_overlapped);
    }
    SetStatus(result == kSuccess ? kSucceeded : kFailed);
}

} // namespace rage
