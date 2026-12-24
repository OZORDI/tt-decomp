/**
 * rl_qos_query.cpp — measures the connection to the host of a session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#include "rage/network/rl_qos_query.hpp"

extern "C" void rage_DebugLog(const char* format, ...);   // debug print, empty in retail

namespace rage {

/** rlQosQuery::Start @ 0x82426BA0 | size: 0xF4 */
bool rlQosQuery::Start(const XNADDR& address, const XSESSION_INFO& session) {
    constexpr uint32_t kProbeCount = 8;
    constexpr uint32_t kProbeBitsPerSecond = 0x4000;

    m_address = address;
    m_sessionId = session.sessionID;
    m_sessionKey = session.keyExchangeKey;
    m_pAddress = &m_address;
    m_pSessionId = &m_sessionId;
    m_pSessionKey = &m_sessionKey;
    return XNetQosLookup(1, &m_pAddress, &m_pSessionId, &m_pSessionKey, 0, nullptr, nullptr, kProbeCount,
                         kProbeBitsPerSecond, 0, nullptr, &m_pResults) == 0;
}

/** rlQosQuery::Update @ 0x82426C98 | size: 0xCC */
void rlQosQuery::Update() {
    if (m_pResults == nullptr || m_pResults->cxnqosPending != 0) {
        return;
    }
    const XNQOSINFO& info = m_pResults->axnqosinfo[0];
    if ((info.bFlags & XNET_XNQOSINFO_COMPLETE) != 0 && info.cProbesRecv != 0) {
        const Report report = {info.wRttMinInMsecs, info.wRttMedInMsecs, info.dwUpBitsPerSec,
                               info.dwDnBitsPerSec};
        rage_DebugLog("QOS query succeeded");
        m_notifier.Notify(this, kSucceeded, &report);
    } else {
        rage_DebugLog("QOS query failed");
        m_notifier.Notify(this, kFailed, nullptr);
    }
    XNetQosRelease(m_pResults);
    m_pResults = nullptr;
}

} // namespace rage
