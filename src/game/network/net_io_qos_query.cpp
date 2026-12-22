/**
 * net_io_qos_query.cpp — connection quality probe of one remote console
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * SinglesNetworkClient::ProcessSessions starts one query per listed session
 * and polls it every frame. The class has no RTTI, its name is unknown.
 */
#include <cstdint>
#include <cstring>

#include "game/network/net_io_notifier.hpp"
#include "xam/network.h"

namespace {

constexpr uint32_t kProbeCount = 8;
constexpr uint32_t kProbeBitsPerSecond = 0x4000;

enum QosEvent : int32_t {
    kQosSucceeded = 1,  // event data: QosReport
    kQosFailed = 2,     // no event data
};

struct QosReport {
    uint32_t m_minRoundTripMs;    // +0x00
    uint32_t m_medianRoundTripMs; // +0x04
    uint32_t m_upBitsPerSecond;   // +0x08
    uint32_t m_downBitsPerSecond; // +0x0C
};

// XNQOS with its single XNQOSINFO entry. xam/network.h declares only the first
// two members.
struct QosResults {
    uint32_t m_entryCount;         // +0x00
    uint32_t m_pendingCount;       // +0x04
    uint8_t  m_flags;              // +0x08
    uint8_t  m_reserved;           // +0x09
    uint16_t m_probesSent;         // +0x0A
    uint16_t m_probesReceived;     // +0x0C
    uint16_t m_dataSize;           // +0x0E
    uint32_t m_pData;              // +0x10
    uint16_t m_minRoundTripMs;     // +0x14
    uint16_t m_medianRoundTripMs;  // +0x16
    uint32_t m_upBitsPerSecond;    // +0x18
    uint32_t m_downBitsPerSecond;  // +0x1C

    static constexpr uint8_t kComplete = 0x01;
};

// Laid out as in the original, because ProcessSessions steps through the array
// with raw offsets. Pointers are 32-bit guest addresses.
struct QosQuery {
    uint8_t  m_notifier[0x1C];  // +0x00  rage::rlNotifier, see NotifyHandlers
    uint32_t m_pResults;        // +0x1C  XNQOS*, set while a query is running
    uint8_t  m_address[36];     // +0x20  XNADDR; xam/network.h declares it too short
    uint32_t m_pAddress;        // +0x44  XNADDR*
    XNKID    m_sessionId;       // +0x48
    uint32_t m_pSessionId;      // +0x50  XNKID*
    XNKEY    m_sessionKey;      // +0x54
    uint32_t m_pSessionKey;     // +0x64  XNKEY*
};
static_assert(sizeof(QosQuery) == 0x68, "QosQuery is overlaid on guest memory");

uint32_t ToGuest(const void* pointer) {
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(pointer));
}

// TODO: rage::rlNotifier holds host pointers and is wider than m_notifier on a
// 64-bit host. This works while no handler is attached; attaching one needs
// ProcessSessions to use a typed array first.
void NotifyHandlers(QosQuery* query, QosEvent event, const QosReport* report) {
    rage::rlNotifier_Notify(reinterpret_cast<rage::rlNotifier*>(query->m_notifier), query, event,
                            report);
}

} // namespace

/**
 * net_6BA0_fw @ 0x82426BA0 | size: 0xF4
 *
 * Starts the query. `address` is an XNADDR; `sessionInfo` holds the XNKID at
 * +0x00 and the XNKEY at +0x2C. Returns whether the lookup was started.
 */
bool net_6BA0_fw(void* queryPtr, void* address, void* sessionInfo) {
    auto* query = static_cast<QosQuery*>(queryPtr);
    const auto* info = static_cast<const uint8_t*>(sessionInfo);

    std::memcpy(query->m_address, address, sizeof(query->m_address));
    std::memcpy(&query->m_sessionId, info, sizeof(query->m_sessionId));
    std::memcpy(&query->m_sessionKey, info + 0x2C, sizeof(query->m_sessionKey));
    query->m_pAddress = ToGuest(query->m_address);
    query->m_pSessionId = ToGuest(&query->m_sessionId);
    query->m_pSessionKey = ToGuest(&query->m_sessionKey);

    const uint8_t* addresses[] = {query->m_address};
    const XNKID* sessionIds[] = {&query->m_sessionId};
    const XNKEY* sessionKeys[] = {&query->m_sessionKey};
    XNQOS* results = nullptr;

    // The console function takes arrays of pointers; xam/network.h declares
    // these parameters one level of indirection short.
    const uint32_t error = XNetQosLookup(
        1, reinterpret_cast<const XNADDR*>(addresses), reinterpret_cast<const XNKID*>(sessionIds),
        reinterpret_cast<const XNKEY*>(sessionKeys), 0, nullptr, nullptr, kProbeCount,
        kProbeBitsPerSecond, 0, nullptr, &results);
    query->m_pResults = ToGuest(results);
    return error == ERROR_SUCCESS;
}

/**
 * snSession_Detach @ 0x82426C98 | size: 0xCC
 *
 * Polls the query. Once no probe is pending it reports the outcome to the
 * handlers and releases the results. It does not detach anything.
 */
void snSession_Detach(void* queryPtr) {
    auto* query = static_cast<QosQuery*>(queryPtr);
    auto* results = reinterpret_cast<QosResults*>(static_cast<uintptr_t>(query->m_pResults));
    if (results == nullptr || results->m_pendingCount != 0) {
        return;
    }

    if ((results->m_flags & QosResults::kComplete) != 0 && results->m_probesReceived != 0) {
        const QosReport report = {results->m_minRoundTripMs, results->m_medianRoundTripMs,
                                  results->m_upBitsPerSecond, results->m_downBitsPerSecond};
        NotifyHandlers(query, kQosSucceeded, &report);
    } else {
        NotifyHandlers(query, kQosFailed, nullptr);
    }
    XNetQosRelease(reinterpret_cast<XNQOS*>(results));
    query->m_pResults = 0;
}
