/**
 * pong_net_state_machine.hpp — the two state machines of the network game
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * NetDataQuery asks the other machine for a block of data and waits for it.
 * NetStateSync brings both machines to the same state at the same time.
 *
 * Class and state names come from the RTTI and from the text that GetName
 * returns ("Syncronization" is spelled like that in the original).
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_message_data.hpp"
#include "rage/core/fsm_machine.hpp"

/** NetDataQuery — vtable @ 0x8207116C, destructor @ 0x823D15C8 */
class NetDataQuery final : public fsmMachine {
public:
    class stateBase;
    class stateInit;
    class stateRequestData;
    class stateReceiveData;
    class stateFinish;

    enum StateIndex : int {
        kInit = 0,
        kRequestData = 1,
        kReceiveData = 2,
        kFinish = 3,
        kStateCount = 4,
    };

    // Values of m_result. The other values have not been found in this class.
    enum Result : int32_t {
        kNoResult = 0,
        kWaiting = 1,
        kReceived = 2,   // m_onReceived is called
        kFailed = 3,     // the name is a guess from what happens: m_onFailed is called
    };

    /** Asks the other machine for a block of data. The callback gets it, unless Reset is called before. @ 0x823D18B0 */
    void Request(uint16_t tag, const netCallback& onReceived);

    NetDataQuery();                           // @ 0x823D1530

    void CreateStates(void* argument) override;             // @ 0x823D1628
    void onReset() override;                  // @ 0x823D17C8
    bool onIsStateChangeOK(int state) override;  // @ 0x823D1850

    netDataBlock m_block;                     // +0x014  the tag is the id of the data wanted
    int32_t      m_requestState = 0;          // +0x214  2 while waiting for the data
    int32_t      m_result = kNoResult;        // +0x218
    netCallback  m_onReceived;                // +0x21C  gets a pointer to the received bytes
    netCallback  m_onFailed;                  // +0x22C
    bool         m_wasRequested = false;      // +0x23C
};

/** NetStateSync — vtable @ 0x820713BC, destructor @ 0x823D1A70 */
class NetStateSync final : public fsmMachine {
public:
    class stateBase;
    class stateInit;
    class stateWaitForSyncState;
    class stateEnterState;
    class stateRequestSyncronization;
    class stateSendSyncronization;
    class stateReceiveSyncronization;
    class stateWaitTime;

    enum StateIndex : int {
        kInit = 0,
        kWaitForSyncState = 1,
        kEnterState = 2,
        kRequestSyncronization = 3,
        kSendSyncronization = 4,
        kReceiveSyncronization = 5,
        kWaitTime = 6,
        kStateCount = 7,
    };

    void CreateStates(void* argument) override;             // @ 0x823D1AD8
    void onReset() override;                  // @ 0x823D1D70
    bool onIsStateChangeOK(int state) override;  // @ 0x823D1DD0

    /**
     * Brings the other machine to `state`, too, `extraTime` seconds later. False if
     * the machines are being synchronised already. Another wait ends. @ 0x823D1E38
     */
    bool StartSync(const netCallback& getCurrentState, const netCallback& getConnection, int state,
                   float extraTime, const char* stateName);

    /** Seconds to stay in kWaitTime; also sent to the other machine. */
    float GetWaitTime() const { return m_hasExtraTime ? m_extraTime + m_waitTime : m_waitTime; }

    netCallback m_getCurrentState;   // +0x14  writes an int32_t, compared with m_syncState
    netCallback m_getConnection;     // +0x24  writes the int32_t number of the connection
    int32_t     m_syncState = -1;    // +0x34
    float       m_waitTime = 0.0f;   // +0x38
    int32_t     m_syncMode = 0;      // +0x3C
    float       m_extraTime = 0.0f;  // +0x40  added when m_hasExtraTime is set
    bool        m_wasRequested = false;   // +0x44
    bool        m_wasAnswered = false;    // +0x45  set outside this class
    bool        m_hasExtraTime = false;   // +0x46
    uint8_t     m_wasSyncReceived = 0;    // +0x47
};
