/**
 * quality.cpp - how good the connection to another console is
 * Rockstar Presents Table Tennis
 *
 * A console measures the time that small packets need to the host of a session and back. The host answers while the game
 * allows it. The bandwidth is not measured: a match needs about 5 KB per second.
 */
#include "xam/live/console_network.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <vector>

namespace {

using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;

constexpr uint32_t kAssumedBitsPerSecond = 1000000;

struct Lookup {
    XNQOS m_results;                            // the game reads it at any time; first, see XNetQosRelease
    XNADDR m_console;
    XNKID m_session;
    std::vector<Clock::time_point> m_sent;
    std::vector<uint16_t> m_times;              // of the answers, in milliseconds
};

struct State {
    std::mutex m_mutex;                         // for everything here and in the lookups
    std::set<uint64_t> m_listening;
    std::map<uint32_t, std::shared_ptr<Lookup>> m_lookups;
    uint32_t m_nextNumber = 1;
};

State& GetState() {
    static State& s_state = *new State;
    return s_state;
}

uint64_t GetNumber(const XNKID& session) {
    uint64_t number;
    std::memcpy(&number, session.ab, sizeof(number));
    return number;
}

void Finish(Lookup& lookup, uint32_t probeCount) {
    XNQOSINFO& info = lookup.m_results.axnqosinfo[0];
    std::sort(lookup.m_times.begin(), lookup.m_times.end());
    info.cProbesXmit = static_cast<uint16_t>(probeCount);
    info.cProbesRecv = static_cast<uint16_t>(lookup.m_times.size());
    if (!lookup.m_times.empty()) {
        info.wRttMinInMsecs = lookup.m_times.front();
        info.wRttMedInMsecs = lookup.m_times[lookup.m_times.size() / 2];
        info.dwUpBitsPerSec = kAssumedBitsPerSecond;
        info.dwDnBitsPerSec = kAssumedBitsPerSecond;
    }
    info.bFlags = XNET_XNQOSINFO_COMPLETE;
    __atomic_store_n(&lookup.m_results.cxnqosPending, 0u, __ATOMIC_RELEASE);
}

void Run(const std::shared_ptr<Lookup> pLookup, uint32_t number, uint32_t probeCount) {
    constexpr auto kInterval = 40ms;
    constexpr auto kLongestAnswer = 1000ms;

    State& state = GetState();
    const auto hasAll = [&] {
        const std::lock_guard lock(state.m_mutex);
        return pLookup->m_times.size() >= probeCount;
    };
    for (uint32_t i = 0; i < probeCount; ++i) {
        {
            const std::lock_guard lock(state.m_mutex);
            pLookup->m_sent.push_back(Clock::now());
        }
        xlive::network::Probe payload;
        std::memcpy(payload.data(), &number, sizeof(number));
        std::memcpy(payload.data() + sizeof(number), &i, sizeof(i));
        xlive::network::SendProbe(pLookup->m_console, pLookup->m_session, payload);
        std::this_thread::sleep_for(kInterval);
    }
    for (const auto end = Clock::now() + kLongestAnswer; Clock::now() < end && !hasAll();) {
        std::this_thread::sleep_for(10ms);
    }
    const std::lock_guard lock(state.m_mutex);
    Finish(*pLookup, probeCount);
}

}  // namespace

namespace xlive::quality {

bool IsListening(const XNKID& session) {
    const std::lock_guard lock(GetState().m_mutex);
    return GetState().m_listening.count(GetNumber(session)) != 0;
}

void OnAnswer(const network::Probe& payload) {
    uint32_t number, index;
    std::memcpy(&number, payload.data(), sizeof(number));
    std::memcpy(&index, payload.data() + sizeof(number), sizeof(index));
    State& state = GetState();
    const std::lock_guard lock(state.m_mutex);
    const auto found = state.m_lookups.find(number);
    if (found == state.m_lookups.end() || index >= found->second->m_sent.size()) {
        return;
    }
    Clock::time_point& sent = found->second->m_sent[index];
    if (sent != Clock::time_point{}) {
        const auto time = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - sent).count();
        found->second->m_times.push_back(static_cast<uint16_t>(std::min<int64_t>(time, UINT16_MAX)));
        sent = {};                              // an answer may arrive twice
    }
}

}  // namespace xlive::quality

/** @ 0x82481CA8 */
uint32_t XNetQosListen(const XNKID* pxnkid, const uint8_t*, uint32_t, uint32_t, uint32_t dwFlags) {
    enum : uint32_t { kEnable = 0x01, kDisable = 0x02, kRelease = 0x10 };

    if (pxnkid == nullptr) {
        return WSAEINVAL;
    }
    const std::lock_guard lock(GetState().m_mutex);
    if ((dwFlags & kEnable) != 0) {
        GetState().m_listening.insert(GetNumber(*pxnkid));
    } else if ((dwFlags & (kDisable | kRelease)) != 0) {
        GetState().m_listening.erase(GetNumber(*pxnkid));
    }
    return ERROR_SUCCESS;
}

/** The game asks about one console at a time and polls for the end. @ 0x82481CC8 */
uint32_t XNetQosLookup(uint32_t cxna, const XNADDR* const* apxna, const XNKID* const* apxnkid, const XNKEY* const*,
                       uint32_t cina, const uint32_t*, const uint32_t*, uint32_t cProbes, uint32_t, uint32_t,
                       void** phEvent, XNQOS** pxnqos) {
    constexpr uint32_t kMostProbes = 16;

    if (cxna != 1 || cina != 0 || phEvent != nullptr || pxnqos == nullptr) {
        return ERROR_NOT_SUPPORTED;
    }
    const auto lookup = std::make_shared<Lookup>();
    lookup->m_results = {};
    lookup->m_results.cxnqos = 1;
    lookup->m_results.cxnqosPending = 1;
    lookup->m_console = *apxna[0];
    lookup->m_session = *apxnkid[0];
    uint32_t number;
    {
        const std::lock_guard lock(GetState().m_mutex);
        number = GetState().m_nextNumber++;
        GetState().m_lookups[number] = lookup;
    }
    *pxnqos = &lookup->m_results;
    std::thread(Run, lookup, number, std::clamp(cProbes, 1u, kMostProbes)).detach();
    return ERROR_SUCCESS;
}

/** The thread of a lookup that has not finished keeps the results a little longer. @ 0x82481D30 */
uint32_t XNetQosRelease(XNQOS* pxnqos) {
    const std::lock_guard lock(GetState().m_mutex);
    auto& lookups = GetState().m_lookups;
    for (auto entry = lookups.begin(); entry != lookups.end();) {
        entry = &entry->second->m_results == pxnqos ? lookups.erase(entry) : std::next(entry);
    }
    return ERROR_SUCCESS;
}
