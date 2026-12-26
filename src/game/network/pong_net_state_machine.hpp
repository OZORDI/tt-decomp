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
#include "rage/data/dat_base.hpp"

class fsmMachine;

/** One state of a fsmMachine. */
class fsmState : public rage::datBase {
public:
    ~fsmState() override = default;                                // [0]
    virtual void Create(fsmMachine* machine, void* argument); // [1]  @ 0x82222D48
    virtual void Destroy() { onDestroy(); }                     // [2]  @ 0x82222D68
    virtual void Reset() { onReset(); }                         // [3]  @ 0x82222D78
    virtual void Update() { onUpdate(); }                       // [4]  @ 0x82222D88
    virtual void Enter(int previousState) { onEnterState(previousState); }  // [5]  @ 0x82228BD8
    virtual void Exit(int nextState) { onExitState(nextState); }  // [6]  @ 0x82494130
    virtual void onCreate(void* /*argument*/) {}                // [7]
    virtual void onDestroy() {}                                 // [8]
    virtual void onReset() {}                                   // [9]
    virtual void onUpdate() {}                                  // [10]
    virtual void onEnterState(int /*previousState*/) {}         // [11]
    virtual void onExitState(int /*nextState*/) {}              // [12]
    virtual const char* GetName() const = 0;                    // [13]

    fsmMachine* m_pMachine = nullptr;   // +0x04
};

/** vtable @ 0x8204DD14 */
class fsmMachine : public rage::datBase {
public:
    static constexpr int kNoState = -1;

    ~fsmMachine() override;                     // [0]  @ 0x822227A8 (deleting: 0x82222758)
    virtual void Start(void* argument);           // [1]  @ 0x82222930
    virtual void Stop();                          // [2]  @ 0x822229C0
    virtual void Reset();                         // [3]  @ 0x82222A78
    virtual void Update();                        // [4]  @ 0x82222B20, through 0x823D1AD0 in NetDataQuery and NetStateSync
    virtual bool CanEnter(int state);             // [5]  @ 0x82222BA0
    virtual bool IsValidState(int state) const;   // [6]  @ 0x82222BF0
    virtual void ApplyTransition();               // [7]  @ 0x82222C18
    virtual void CreateStates(void* /*argument*/) {}            // [8]
    virtual void DestroyStates();                 // [9]  @ 0x82222CC8
    virtual void onReset() {}                     // [10]
    virtual void OnBeforeUpdate() {}              // [11]
    virtual void OnAfterUpdate() {}               // [12]
    virtual bool onIsStateChangeOK(int /*state*/) { return false; }  // [13]
    virtual void OnTransition() {}                // [14]

    /** Asks for another state. It is entered at the next Update. @ 0x82222800 */
    void SetNextState(int state);
    const char* GetStateName(int state) const;    // @ 0x822228B8

    int32_t m_stateCount = 0;              // +0x04
    fsmState** m_pStates = nullptr;           // +0x08
    int32_t m_currentState = kNoState;     // +0x0C
    int32_t m_requestedState = kNoState;   // +0x10

protected:
    /** The state the machine is in, null if there is none. */
    fsmState* GetCurrentState() const;
};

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
