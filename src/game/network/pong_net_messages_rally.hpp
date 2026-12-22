/**
 * pong_net_messages_rally.hpp — ball, serve and player movement messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original (32-bit vtable pointer).
 * Print() is only declared where the original overrides it. "[8]" marks
 * functions that are virtual in the original but not overridden anywhere.
 */
#pragma once

#include "game/network/pong_net_message.hpp"
#include "game/network/pong_network_helpers.hpp"

struct SwingPlan;

// ── ball hits ───────────────────────────────────────────────────────────────

/** HitDataMessage — vtable @ 0x8206F500. Predicted hit of the sending player. */
class HitDataMessage final : public PooledNetMessage<HitDataMessage, PongNetMessage, 50> {
public:
    static constexpr const char* kTypeName = "HitDataMessage";

    HitDataMessage();                      // @ 0x823B59F8

    void Read(Buffer& buffer) override;     // @ 0x823B5B58
    void Write(Buffer& buffer) override;    // @ 0x823B5BD8
    void Print() override;                  // @ 0x823B5C40
    void Use() override;                    // @ 0x823B5CA0

    void Set(uint8_t playerIndex);          // @ 0x823B5A50
    bool CanUse() const;                    // @ 0x823B5E50

    netBallHitData m_hit;                   // +0x10
    float   m_estimatedHitTime = -1.0f;     // +0xD0
    uint8_t m_playerIndex = 0xFF;           // +0xD4
};

/** HitMessage — vtable @ 0x8206F528 */
class HitMessage final : public PooledNetMessage<HitMessage, PlayerTimedMessage, 10> {
public:
    static constexpr const char* kTypeName = "HitMessage";

    void Use() override;                    // @ 0x823B6128
};

/** BallHitMessage — vtable @ 0x8206FA9C */
class BallHitMessage final : public PooledNetMessage<BallHitMessage, PlayerTimedMessage, 10> {
public:
    static constexpr const char* kTypeName = "BallHitMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B65F8
    void Write(Buffer& buffer) override;    // @ 0x823B6660
    void Use() override;                    // @ 0x823B6588
    void Set(uint8_t playerIndex, float time) override;   // @ 0x823B6508

    bool CanUse() const;                    // @ 0x823B66E8

    alignas(4) uint16_t m_rallyCount = 0;   // +0x0C
    uint8_t  m_gameCount = 0;               // +0x0E
    int16_t  m_servesThisGame = -1;            // +0x10
};

/** SpectatorBallHitMessage — vtable @ 0x8206FAC8 */
class SpectatorBallHitMessage final
    : public PooledNetMessage<SpectatorBallHitMessage, PlayerTimedMessage, 40> {
public:
    static constexpr const char* kTypeName = "SpectatorBallHitMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B6B00
    void Write(Buffer& buffer) override;    // @ 0x823B6B48
    void Use() override;                    // @ 0x823B6950
    void Set(uint8_t playerIndex, float time) override;   // @ 0x823B68F0

    netBallHitData m_hit;                   // +0x10
};

// ── serve ───────────────────────────────────────────────────────────────────

/** ServeUnlockMessage — vtable @ 0x8206FAF4 */
class ServeUnlockMessage final
    : public PooledNetMessage<ServeUnlockMessage, PlayerTimedMessage, 4> {
public:
    static constexpr const char* kTypeName = "ServeUnlockMessage";

    void Print() override;                  // @ 0x823B6C90
    void Use() override;                    // @ 0x823B6CD0
};

/** RemoteServeReadyMessage — vtable @ 0x8206FB20 */
class RemoteServeReadyMessage final
    : public PooledNetMessage<RemoteServeReadyMessage, PlayerTimedMessage, 4> {
public:
    static constexpr const char* kTypeName = "RemoteServeReadyMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B6ED8
    void Write(Buffer& buffer) override;    // @ 0x823B6F20
    void Print() override;                  // @ 0x823B6E98
    void Use() override {}
    void Set(uint8_t playerIndex, float time) override;   // @ 0x823B6E50

    alignas(4) uint16_t m_unk0C = 0;        // +0x0C
};

/** SignalReadyToServeMessage — vtable @ 0x8206F6BC */
class SignalReadyToServeMessage final
    : public PooledNetMessage<SignalReadyToServeMessage, PlayerActionMessage, 10> {
public:
    static constexpr const char* kTypeName = "SignalReadyToServeMessage";

    void Use() override;                    // @ 0x823B8808
};

/** ServeReadyMessage — vtable @ 0x8206F6E8 */
class ServeReadyMessage final
    : public PooledNetMessage<ServeReadyMessage, PlayerActionMessage, 4> {
public:
    static constexpr const char* kTypeName = "ServeReadyMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B8B10
    void Write(Buffer& buffer) override;    // @ 0x823B8B78
    void Use() override;                    // @ 0x823B8AA0
    void Set(uint8_t playerIndex) override;   // @ 0x823B8A00

    float m_positionX = 0.0f;               // +0x0C  the height is not sent
    float m_positionZ = 0.0f;               // +0x10
};

/** ServeAbortMessage — vtable @ 0x8206F714 */
class ServeAbortMessage final
    : public PooledNetMessage<ServeAbortMessage, PlayerActionMessage, 4> {
public:
    static constexpr const char* kTypeName = "ServeAbortMessage";

    void Use() override;                    // @ 0x823B8CC8
};

/** ServeStartedMessage — vtable @ 0x8206F740 */
class ServeStartedMessage final
    : public PooledNetMessage<ServeStartedMessage, PongNetMessage, 4> {
public:
    static constexpr const char* kTypeName = "ServeStartedMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B8F68
    void Write(Buffer& buffer) override;    // @ 0x823B9050
    void Use() override;                    // @ 0x823B9100

    void Set(uint8_t playerIndex);          // @ 0x823B8E10

    netBallHitData m_hit;                   // +0x10
    float   m_positionX = 0.0f;             // +0xD0
    float   m_positionZ = 0.0f;             // +0xD4
    float   m_unkD8 = 0.0f;                 // +0xD8  X of a second position
    float   m_unkDC = 0.0f;                 // +0xDC  Z of a second position
    uint8_t m_playerIndex = 0xFF;           // +0xE0
    uint8_t m_unkE1 = 0;                    // +0xE1
    uint8_t m_unkE2 = 0xFF;                 // +0xE2
};

/** ServeFaultMessage — vtable @ 0x8206FB9C */
class ServeFaultMessage final : public PooledNetMessage<ServeFaultMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "ServeFaultMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B93C0
    void Write(Buffer& buffer) override;    // @ 0x823B9430
    void Use() override;                    // @ 0x823B9498
    void Set(uint8_t eventArgument);        // [8] @ 0x823B9378

    uint8_t m_eventArgument = 0xFF;         // +0x08  passed on with game event 0x824
    int16_t m_servesThisGame = -1;             // +0x0A  the fault is ignored if this is outdated
};

/** ServeLetMessage — vtable @ 0x8206FBC8 */
class ServeLetMessage final : public PooledNetMessage<ServeLetMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "ServeLetMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B9658
    void Write(Buffer& buffer) override;    // @ 0x823B96C8
    void Use() override;                    // @ 0x823B9730
    void Set(int8_t playerIndex);           // [8] @ 0x823B9610

    int8_t  m_playerIndex = -1;             // +0x08
    int16_t m_servesThisGame = -1;             // +0x0A  the let is ignored if this is outdated
};

// ── player ──────────────────────────────────────────────────────────────────

/** PlayerUpdateMessage — vtable @ 0x8206F644 */
class PlayerUpdateMessage final
    : public PooledNetMessage<PlayerUpdateMessage, PongNetMessage, 200> {
public:
    static constexpr const char* kTypeName = "PlayerUpdateMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B7DD8
    void Write(Buffer& buffer) override;    // @ 0x823B7E58
    void Use() override;                    // @ 0x823B7EB8

    netDataBlock m_state;                   // +0x008
    uint8_t      m_playerIndex = 0xFF;      // +0x206
};

/**
 * PlayerMovementMessage — vtable @ 0x8206F66C
 * Components that are zero are not sent. The height is never sent.
 */
class PlayerMovementMessage final
    : public PooledNetMessage<PlayerMovementMessage, PongNetMessage, 200> {
public:
    static constexpr const char* kTypeName = "PlayerMovementMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B8110
    void Write(Buffer& buffer) override;    // @ 0x823B8240
    void Use() override;                    // @ 0x823B8358

    void Set(uint8_t playerIndex);          // @ 0x823B8020

    struct Vector { float x = 0.0f, y = 0.0f, z = 0.0f; };

    alignas(16) Vector m_position;          // +0x10
    alignas(16) Vector m_unk20;             // +0x20
    alignas(16) uint8_t m_playerIndex = 0xFF;   // +0x30
    bool m_unk31 = false;                   // +0x31
};

/** PlayerStopMessage — vtable @ 0x8206F694 */
class PlayerStopMessage final
    : public PooledNetMessage<PlayerStopMessage, PongNetMessage, 200> {
public:
    static constexpr const char* kTypeName = "PlayerStopMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B84D0
    void Write(Buffer& buffer) override;    // @ 0x823B85A8
    void Use() override;                    // @ 0x823B8658

    alignas(16) PlayerMovementMessage::Vector m_position;   // +0x10
    alignas(16) uint8_t m_playerIndex = 0xFF;   // +0x20
    bool m_unk21 = false;                   // +0x21
};

// ── swing ───────────────────────────────────────────────────────────────────

/**
 * Swing plan of a player, copied from the selected swing slot (+0x20) of the
 * player state. The plan itself belongs to the swing code (SwingPlan in
 * anim/pcr_swing.hpp); only what the message changes has a name here. Pointers
 * inside it are 32-bit guest addresses.
 */
struct alignas(16) netSwingPlan {
    static constexpr int kClipCount = 3;

    netSwingPlan();                                 // calls SwingPlan::Construct
    void Read(PongNetMessage::Buffer& buffer);      // inlined in the original
    void Write(PongNetMessage::Buffer& buffer);     // inlined in the original
    bool IsReady();                                 // calls 0x820D6AA0

    SwingPlan& Plan() { return *reinterpret_cast<SwingPlan*>(m_plan); }
    uint32_t* Clips() { return reinterpret_cast<uint32_t*>(m_plan + 0x10); }
    float& StartTime() { return *reinterpret_cast<float*>(m_plan + 0x80); }
    float& Time84() { return *reinterpret_cast<float*>(m_plan + 0x84); }

    alignas(16) uint8_t m_plan[0x140];              // +0x000
    int16_t m_clipIndices[kClipCount] = {-1, -1, -1};   // +0x140  clips of the plan, -1 for none
    bool    m_isSwinging;                           // +0x146  not initialised
};
static_assert(sizeof(netSwingPlan) == 0x150, "wrong netSwingPlan layout");

/** SwingStartedMessage — vtable @ 0x8206F4D8. Start of a swing of the sending player. */
class SwingStartedMessage final
    : public PooledNetMessage<SwingStartedMessage, PongNetMessage, 20> {
public:
    static constexpr const char* kTypeName = "SwingStartedMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B9EA8
    void Write(Buffer& buffer) override;    // @ 0x823BA018
    void Use() override;                    // @ 0x823BA118

    void Set(uint8_t playerIndex);          // @ 0x823B9B60

    netSwingPlan m_swing;                   // +0x010
    float    m_hitTime = 0.0f;              // +0x160  when the ball will be hit; -1 or -FLT_MAX if unknown
    float    m_positionX = 0.0f;            // +0x164  of the character; the height is not sent
    float    m_positionZ = 0.0f;            // +0x168
    float    m_unk16C = 0.0f;               // +0x16C  X of a second position
    float    m_unk170 = 0.0f;               // +0x170  Z of a second position
    int16_t  m_updateCount = -1;            // +0x174  of the hit data the plan is based on
    uint8_t  m_playerIndex = 0xFF;          // +0x176
    pongnet_misc::TimedBitSet m_predictionBits;           // +0x178
    uint8_t  m_swingSlot = 0xFF;            // +0x184  of the player state, 0..4
    uint8_t  m_unk185 = 0xFF;               // +0x185  +0xAC of the player state
    bool     m_hasPredictionBits = false;   // +0x186  never set by the code found so far

private:
    void MergePrediction(void* player);     // inlined in the original
};

/** JunkSwingStartedMessage — vtable @ 0x8206F768 */
class JunkSwingStartedMessage final
    : public PooledNetMessage<JunkSwingStartedMessage, PongNetMessage, 20> {
public:
    static constexpr const char* kTypeName = "JunkSwingStartedMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B5FE0
    void Write(Buffer& buffer) override;    // @ 0x823BA5F0
    void Use() override;                    // @ 0x823BA640

    uint8_t m_playerIndex = 0xFF;           // +0x08
    uint8_t m_unk09;                        // +0x09  not initialised and not sent
};
