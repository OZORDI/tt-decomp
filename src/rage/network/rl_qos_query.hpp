/**
 * rl_qos_query.hpp — measures the connection to the host of a session
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 */
#pragma once

#include <cstdint>

#include "rage/network/rl_notifier.hpp"
#include "xam/network.h"
#include "xam/session.h"

namespace rage {

/**
 * One measurement, 0x68 bytes. The class has no RTTI; its name and QosResult are from the RTTI of its notifier. The
 * destructor of its list of handlers is 0x82426DC8 with the body 0x82426D68, that of the base class of the list
 * 0x82426E28.
 */
class rlQos {
public:
    enum NotifyCode : int32_t {
        kSucceeded = 1,   // the argument is a QosResult
        kFailed = 2,
    };
    struct QosResult {
        uint32_t m_minRoundTripMs;      // +0x00
        uint32_t m_medianRoundTripMs;   // +0x04
        uint32_t m_upBitsPerSecond;     // +0x08
        uint32_t m_downBitsPerSecond;   // +0x0C
    };
    using Notifier = rlNotifier<rlQos, NotifyCode, const QosResult>;

    bool IsPending() const { return m_pResults != nullptr; }
    Notifier& GetNotifier() { return m_notifier; }

    /** Starts to measure. False if that is not possible. @ 0x82426BA0 */
    bool Start(const XNADDR& address, const XSESSION_INFO& session);
    /** Tells the handlers the result when it is there. @ 0x82426C98 */
    void Update();
    /** Inlined in the original. */
    void Cancel() {
        if (IsPending()) {
            XNetQosRelease(m_pResults);
            m_pResults = nullptr;
        }
    }

private:
    Notifier     m_notifier;             // +0x00
    XNQOS*       m_pResults = nullptr;   // +0x1C  set while the query is running
    // The system takes arrays of pointers. These are arrays of one element.
    XNADDR       m_address;              // +0x20
    const XNADDR* m_pAddress;            // +0x44
    XNKID        m_sessionId;            // +0x48
    const XNKID* m_pSessionId;           // +0x50
    XNKEY        m_sessionKey;           // +0x54
    const XNKEY* m_pSessionKey;          // +0x64
};

} // namespace rage
