/**
 * lists.cpp - lists of the online service that the game reads with XEnumerate
 * Rockstar Presents Table Tennis
 */
#include "xam/live/lists.h"

#include <algorithm>
#include <arpa/inet.h>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <functional>
#include <memory>
#include <vector>

#include "xam/input.h"
#include "xam/kernel_object.h"
#include "xam/live/service.hpp"
#include "xam/live/stats.hpp"
#include "xam/session.h"
#include "xam/user.h"

namespace xlive {
namespace {

using requests::Outcome;

constexpr uint32_t kErrorNoMoreFiles = 18;
constexpr uint32_t kErrorNoMemory = 14;
constexpr uint32_t kErrorFunctionFailed = 1627;

/** Has the results written into a buffer of the game; the outcome is the number of items. */
using Reader = std::function<Outcome(void* buffer, uint32_t bufferSize)>;

struct List {
    Reader m_read;
    std::atomic<bool> m_isRead{false};
};
using ListPointer = std::shared_ptr<List>;

uint32_t Open(Reader read, void** enumerator) {
    const auto list = std::make_shared<List>();
    list->m_read = std::move(read);
    const auto destroy = [](void* pData) { delete static_cast<ListPointer*>(pData); };
    return KernelObject_Open(KERNEL_OBJECT_LIVE_LIST, new ListPointer(list), destroy, enumerator) >= 0 ? 0 : kErrorNoMemory;
}

// ── Friends ─────────────────────────────────────────────────────────────────

void WriteFriend(const json& source, XONLINE_FRIEND& entry) {
    enum : uint32_t { kOnline = 0x01, kPlaying = 0x02, kJoinable = 0x10 };      // XONLINE_FRIENDSTATE_FLAG_*

    entry = {};
    entry.xuid = FromHex(source.value("xuid", ""));
    std::snprintf(entry.szGamertag, sizeof(entry.szGamertag), "%s", source.value("gamertag", "").c_str());
    if (source.value("is_online", false)) {
        const XEX_EXECUTION_ID* title;
        XamGetExecutionId(&title);
        entry.dwFriendState = kOnline | kPlaying | (source.value("is_joinable", false) ? kJoinable : 0);
        entry.dwTitleID = title->dwTitleId;
    }
    if (const json session = source.value("session", json()); session.is_string()) {
        ReadBytes(session.get<std::string>(), entry.sessionID.ab, sizeof(entry.sessionID.ab));
    }
    const std::string presence = source.value("presence", "");
    const size_t length = std::min(presence.size(), std::size(entry.wszRichPresence) - 1);
    for (size_t i = 0; i < length; ++i) {
        entry.wszRichPresence[i] = static_cast<uint8_t>(presence[i]);
    }
    entry.cchRichPresence = static_cast<uint32_t>(length);
}

Outcome ReadFriends(uint32_t first, uint32_t count, void* buffer, uint32_t bufferSize) {
    const Reply reply = Call("GET", "friends");
    if (!reply.IsOk()) {
        return {kErrorFunctionFailed, 0, nullptr};
    }
    std::vector<XONLINE_FRIEND> friends;
    const size_t most = std::min<size_t>(count, bufferSize / sizeof(XONLINE_FRIEND));
    for (const json& source : reply.m_body.value("friends", json::array())) {
        if (source.value("friend", "") != "friend") {
            continue;                   // has only been asked, or asks
        }
        if (first > 0) {
            --first;
        } else if (friends.size() < most) {
            WriteFriend(source, friends.emplace_back());
        }
    }
    if (friends.empty()) {
        return {kErrorNoMoreFiles, 0, nullptr};
    }
    const auto found = static_cast<uint32_t>(friends.size());
    return {0, found, [=] { std::memcpy(buffer, friends.data(), found * sizeof(XONLINE_FRIEND)); }};
}

// ── Achievements ────────────────────────────────────────────────────────────

/** Those of the player are on this console. Nobody reads the texts, so there are none. */
Outcome ReadAchievements(uint32_t first, uint32_t count, void* buffer, uint32_t bufferSize) {
    constexpr uint32_t kFirstId = 3, kAchievementCount = 29;
    constexpr uint32_t kIsAchieved = 0x20000;                   // XACHIEVEMENT_DETAILS_ACHIEVED
    static const uint16_t s_noText[1] = {};

    uint32_t achieved[64];
    const uint32_t achievedCount = std::min<uint32_t>(User_GetAchievements(achieved, std::size(achieved)), std::size(achieved));
    std::vector<XACHIEVEMENT_DETAILS> list;
    const size_t most = std::min<size_t>(count, bufferSize / sizeof(XACHIEVEMENT_DETAILS));
    // The ids of the title are 3 and 7 to 34, see tools/tt-server/titles/table-tennis.json.
    for (uint32_t i = first; i < kAchievementCount && list.size() < most; ++i) {
        XACHIEVEMENT_DETAILS details = {};
        details.dwId = i == 0 ? kFirstId : kFirstId + 3 + i;
        details.pwszLabel = details.pwszDescription = details.pwszUnachieved = s_noText;
        details.dwFlags = std::count(achieved, achieved + achievedCount, details.dwId) != 0 ? kIsAchieved : 0;
        list.push_back(details);
    }
    if (list.empty()) {
        return {kErrorNoMoreFiles, 0, nullptr};
    }
    const auto found = static_cast<uint32_t>(list.size());
    return {0, found, [=] { std::memcpy(buffer, list.data(), found * sizeof(XACHIEVEMENT_DETAILS)); }};
}

}  // namespace
}  // namespace xlive

using namespace xlive;

bool LiveList_Enumerate(void* enumerator, void* buffer, uint32_t bufferSize, uint32_t* itemCount, XOVERLAPPED* overlapped,
                        uint32_t* error) {
    void* object;
    const auto* const pointer =
        static_cast<const ListPointer*>(KernelObject_GetData(enumerator, KERNEL_OBJECT_LIVE_LIST, &object));
    if (pointer == nullptr) {
        return false;
    }
    const ListPointer list = *pointer;
    ObDereferenceObject(object);
    if (itemCount != nullptr) {
        *itemCount = 0;
    }
    const bool isFirst = !list->m_isRead.exchange(true);
    *error = requests::Start(requests::Queue::kReads, overlapped, [=]() -> Outcome {
        if (!isFirst) {
            return {kErrorNoMoreFiles, 0, nullptr};
        }
        Outcome outcome = list->m_read(buffer, bufferSize);
        if (itemCount != nullptr) {
            outcome.m_deliver = [deliver = outcome.m_deliver, count = outcome.m_result, itemCount] {
                if (deliver) {
                    deliver();
                }
                *itemCount = count;
            };
        }
        return outcome;
    });
    return true;
}

uint32_t XFriendsCreateEnumerator(uint32_t, uint32_t first, uint32_t count, uint32_t* bufferSize, void** enumerator) {
    if (!IsOnline()) {
        return kErrorFunctionFailed;
    }
    *bufferSize = count * static_cast<uint32_t>(sizeof(XONLINE_FRIEND));
    return Open([=](void* buffer, uint32_t size) { return ReadFriends(first, count, buffer, size); }, enumerator);
}

uint32_t XamUserCreateAchievementEnumerator(uint32_t, uint32_t user, uint64_t xuid, uint32_t, uint32_t first,
                                            uint32_t count, uint32_t* bufferSize, void** enumerator) {
    uint64_t own = 0;
    if (XamUserGetXUID(user, 0, &own) != 0) {
        return ERROR_NO_SUCH_USER;
    }
    if (xuid != 0 && xuid != own) {
        return ERROR_NOT_SUPPORTED;     // the game asks only for its own player
    }
    *bufferSize = count * static_cast<uint32_t>(sizeof(XACHIEVEMENT_DETAILS));
    return Open([=](void* buffer, uint32_t size) { return ReadAchievements(first, count, buffer, size); }, enumerator);
}

uint32_t XamUserCreateStatsEnumerator(uint32_t, int32_t isByRank, uint64_t start, uint32_t rowCount, uint32_t specCount,
                                      const XUSER_STATS_SPEC* specs, uint32_t* resultSize, void** enumerator) {
    if (specCount != 1) {
        return ERROR_NOT_SUPPORTED;     // the game reads one leaderboard at a time
    }
    const stats::Range range = {isByRank != 0, start, rowCount, specs[0]};
    *resultSize = stats::GetSize(range);
    return Open([=](void* buffer, uint32_t size) { return stats::Read(range, buffer, size); }, enumerator);
}
