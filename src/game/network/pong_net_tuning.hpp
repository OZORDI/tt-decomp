/**
 * pong_net_tuning.hpp — settings of the network code, tune/net/PongNet
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The names of the values are those of the file.
 */
#pragma once

#include <cstdint>

#include "game/network/pong_net_message_data.hpp"

/** Settings of a connection. Times are in milliseconds. */
class snConnectionPolicies {
public:
    virtual ~snConnectionPolicies() = default;   // [0] @ 0x823083F8, shared

    struct Values {
        int32_t m_retransTimeout = 200;      // +0x00
        int32_t m_connectTimeout = 1000;     // +0x04
        int32_t m_maxRetries = 10;           // +0x08
        int32_t m_keepAliveInterval = 1000;  // +0x0C
        int32_t m_qosInterval = 1000;        // +0x10
        uint8_t m_unk14Bit7 : 1;             // +0x14  set
        uint8_t m_unk14Bit6 : 1;             //        clear
        uint8_t m_unk14Rest : 6;             //        never written

        Values() : m_unk14Bit7(1), m_unk14Bit6(0) {}
    };

    Values m_values;                         // +0x04
};

/** Connection settings of one part of the game — vtable @ 0x820710FC */
class netPoliciesDerived : public snConnectionPolicies {
public:
    explicit netPoliciesDerived(const char* name);   // @ 0x823D0A50
    void RegisterFields(void* parser);               // @ 0x823D0AE8
    /** Sets the callback and calls it. Inlined in the original. */
    void SetOnChanged(const netCallback& callback);

    bool        m_notifyAcks = true;         // +0x1C
    bool        m_isCompressed = false;      // +0x1D
    const char* m_name;                      // +0x20  first part of the names in the file
    netCallback m_onChanged;                 // +0x24
};

/**
 * Object whose values are read from <directory>/<name>, vtable @ 0x82037450. The
 * cameras and pongHairData derive from it as well. Its own name is not known.
 */
class pongTuningFile {
public:
    virtual ~pongTuningFile();                       // [0] @ 0x82177630
    virtual void Save();                             // [1] @ 0x82177688
    virtual bool Load();                             // [2] @ 0x82177760
    virtual void RegisterFields(void* parser) = 0;   // [3]
    virtual void PostLoad() {}                       // [4]
    virtual void PreSave() {}                        // [5]
    virtual const char* GetDirectory() const = 0;    // [6]
    virtual const char* GetFileType() const = 0;     // [7]

    void SetName(const char* name);                  // inlined in the original

    char* m_name = nullptr;                          // +0x04  "default" is used without one
};

/** NetTuningData — vtable @ 0x82071108 */
class NetTuningData : public pongTuningFile {
public:
    NetTuningData();                                 // @ 0x823D0C98
    ~NetTuningData() override = default;             // [0] @ 0x823D0E30
    void RegisterFields(void* parser) override;      // [3] @ 0x823D0FF0
    const char* GetDirectory() const override;       // [6] @ 0x823D0FD0
    const char* GetFileType() const override;        // [7] @ 0x823D0FE0

    /** Function to call when a connection policy changes. It is called at once, too. @ 0x823D0EA8 */
    void SetOnPoliciesChanged(const netCallback& callback);

    int32_t            m_unk08 = 0;                  // +0x008
    netPoliciesDerived m_initialPolicies{"initial"};                    // +0x00C
    netPoliciesDerived m_loadingPolicies{"loading"};                    // +0x040
    netPoliciesDerived m_inGamePolicies{"inGame"};                      // +0x074
    netPoliciesDerived m_spectatorPolicies{"spectator"};                // +0x0A8
    netPoliciesDerived m_spectatorLoadingPolicies{"spectatorLoading"};  // +0x0DC

    float   m_mergeTime = 0.16f;                     // +0x110
    float   m_timeSyncLimit = 0.5f;                  // +0x114
    float   m_introWaitWarningLimit = 0.1f;          // +0x118
    float   m_serveTimeDelay = 0.1f;                 // +0x11C
    float   m_hitSamplesPerSecond = 8.0f;            // +0x120
    float   m_junkSwingSpeedUp = 0.1f;               // +0x124
    float   m_spectatorJoinCutoff = 30.0f;           // +0x128
    float   m_maxMoveWithoutClothErr = 0.075f;       // +0x12C
    float   m_ballRollingTimeout = 10.0f;            // +0x130
    float   m_maxSpectatorJoinWindow = 0.5f;         // +0x134
    bool    m_allowSpectatorJoinOnTie = false;       // +0x138
    float   m_lobbyCountdownSeconds = 10.99f;        // +0x13C
    float   m_frameRateStallThreshold = 2.0f;        // +0x140
    float   m_latencyToStartFrameDrop = 1.0f / 600.0f;   // +0x144
    float   m_latencyToFrameDropFactor = 5.0f / 6.0f;    // +0x148
    float   m_loadingLockQueryResendTime = 1.0f;     // +0x14C
    float   m_playerMovementSamplesPerSecond = 15.0f;    // +0x150
    float   m_remotePlayerMaxVelocity = 4.0f;        // +0x154
    float   m_remoteGoalTolerance = 0.5f;            // +0x158
    float   m_serverReadyRemoteGoalTolerance = 0.25f;    // +0x15C
    int32_t m_maxSamplesForHelperVelocity = 0;       // +0x160
    float   m_remoteServeReadyVelocity = 4.0f;       // +0x164
};
