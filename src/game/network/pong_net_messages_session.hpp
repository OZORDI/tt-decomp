/**
 * pong_net_messages_session.hpp — connection, spectator and gamer messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original (32-bit vtable pointer).
 */
#pragma once

#include "game/network/pong_net_message.hpp"
#include "rage/network/rl_session.hpp"

// ── connecting ──────────────────────────────────────────────────────────────

/** SinglesConnectRequest — vtable @ 0x8206F830 */
class SinglesConnectRequest final : public TimeOnlyNetMessage<SinglesConnectRequest, 1> {
public:
    static constexpr const char* kTypeName = "SinglesConnectRequest";

    void Use() override {}
};

/** SpectatorConnectRequest — vtable @ 0x8206F858 */
class SpectatorConnectRequest final : public TimeOnlyNetMessage<SpectatorConnectRequest, 1> {
public:
    static constexpr const char* kTypeName = "SpectatorConnectRequest";

    void Use() override {}
};

/** Body of AcceptMessage. Sent as raw bytes; nothing reads the fields, their purpose is unknown. */
struct netAcceptInfo {
    int32_t m_reservedAtStart = -1;         // +0x000
    int32_t m_reservedAfterStart = -1;      // +0x004
    int32_t m_reservedBeforeZeros = -1;     // +0x008
    uint8_t m_reservedZeros[12] = {};       // +0x00C
    uint8_t m_reservedNotInitialised[0xF4];  // +0x018  not initialised
    int32_t m_reservedAfterGap = 0;         // +0x10C
    uint8_t m_reservedAtEnd[8] = {};        // +0x110
};
static_assert(sizeof(netAcceptInfo) == 0x118, "wrong netAcceptInfo layout");

/** AcceptMessage — vtable @ 0x8206F880 */
class AcceptMessage final : public PooledNetMessage<AcceptMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "AcceptMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BB350
    void Write(Buffer& buffer) override;    // @ 0x823BB3B0
    void Use() override {}

    alignas(8) netAcceptInfo m_info;        // +0x08
};

/** DisconnectingSinglesClientMessage — vtable @ 0x8206F920 */
class DisconnectingSinglesClientMessage final
    : public TimeOnlyNetMessage<DisconnectingSinglesClientMessage, 2> {
public:
    static constexpr const char* kTypeName = "DisconnectingSinglesClientMessage";

    void Use() override {}
};

// ── spectators ──────────────────────────────────────────────────────────────

/** AcceptSpectatorMessage — vtable @ 0x8206F8A8 */
class AcceptSpectatorMessage final
    : public PooledNetMessage<AcceptSpectatorMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "AcceptSpectatorMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BB718
    void Write(Buffer& buffer) override;    // @ 0x823BB7B8
    void Print() override;                  // @ 0x823BB9D8
    void Use() override;                    // @ 0x823BB848
    /** Describes the match of this machine. @ 0x823BB528 */
    void SetFromMatch();

    netMatchSetup m_setup;                  // +0x08
    netGamerId    m_gamers[2];              // +0x10
    int32_t       m_tournamentMatch = -1;   // +0x40  number of the match

private:
    void Apply();                           // @ 0x823BB888
};

/** DenySpectatorMessage — vtable @ 0x8206FC94 */
class DenySpectatorMessage final : public TimeOnlyNetMessage<DenySpectatorMessage, 2> {
public:
    static constexpr const char* kTypeName = "DenySpectatorMessage";

    void Use() override {}
};

/** RemoveSpectatorMessage — vtable @ 0x8206FCBC */
class RemoveSpectatorMessage final : public TimeOnlyNetMessage<RemoveSpectatorMessage, 2> {
public:
    static constexpr const char* kTypeName = "RemoveSpectatorMessage";

    void Use() override {}
};

/** DropSpectatorConnection — vtable @ 0x8206FC44 */
class DropSpectatorConnection final
    : public PooledNetMessage<DropSpectatorConnection, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "DropSpectatorConnection";

    void Read(Buffer& buffer) override;     // @ 0x823BD010
    void Write(Buffer& buffer) override;    // @ 0x823BD088
    void Use() override {}

    bool m_viaForfeit;                      // +0x08  not initialised
};

/** SpectatorQuitMessage — vtable @ 0x8206FC6C */
class SpectatorQuitMessage final
    : public PooledNetMessage<SpectatorQuitMessage, PongNetMessage, 30> {
public:
    static constexpr const char* kTypeName = "SpectatorQuitMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BB210
    void Write(Buffer& buffer) override;    // @ 0x823BB270
    void Use() override {}

    int32_t m_spectatorIndex = -1;          // +0x08
};

/**
 * JoinSpectatorSessionMessage — vtable @ 0x8206FCE4
 * The time is not sent.
 */
class JoinSpectatorSessionMessage final
    : public PooledNetMessage<JoinSpectatorSessionMessage, PongNetMessage, 2> {
public:
    static constexpr const char* kTypeName = "JoinSpectatorSessionMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BBD80
    void Write(Buffer& buffer) override;    // @ 0x823BBD98
    void Use() override;                    // @ 0x823BBDB0

    rage::rlSessionInfo m_sessionInfo;   // +0x08
};

/** LeaveSpectatorSessionMessage — vtable @ 0x8206FD0C */
class LeaveSpectatorSessionMessage final
    : public TimeOnlyNetMessage<LeaveSpectatorSessionMessage, 2> {
public:
    static constexpr const char* kTypeName = "LeaveSpectatorSessionMessage";

    void Use() override;                    // @ 0x823BBEF8
};

// ── gamers ──────────────────────────────────────────────────────────────────

/** GamerReadyMessage — vtable @ 0x8206FEEC */
class GamerReadyMessage final : public PooledNetMessage<GamerReadyMessage, PongNetMessage, 31> {
public:
    static constexpr const char* kTypeName = "GamerReadyMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BE630
    void Write(Buffer& buffer) override;    // @ 0x823BE690
    void Print() override;                  // @ 0x823BE768
    void Use() override;                    // @ 0x823BE6E0

    netGamerId m_gamer;                     // +0x08
};

/** GamerUpdateMessage — vtable @ 0x8206FF14 */
class GamerUpdateMessage final : public PooledNetMessage<GamerUpdateMessage, PongNetMessage, 31> {
public:
    static constexpr const char* kTypeName = "GamerUpdateMessage";

    void Read(Buffer& buffer) override;     // @ 0x823BE928
    void Write(Buffer& buffer) override;    // @ 0x823BE9A8
    void Print() override;                  // @ 0x823BEA68
    void Use() override;                    // @ 0x823BEA08

    netGamerId   m_gamer;                   // +0x08
    netDataBlock m_data;                    // +0x20
};

/** PlayerCacheMessage — vtable @ 0x82070054 */
class PlayerCacheMessage final : public PooledNetMessage<PlayerCacheMessage, PongNetMessage, 1> {
public:
    static constexpr const char* kTypeName = "PlayerCacheMessage";

    PlayerCacheMessage() { m_cache.Clear(); }   // inlined in 0x823C4548
    void Read(Buffer& buffer) override;     // @ 0x823BF8D8
    void Write(Buffer& buffer) override;    // @ 0x823BF9E8
    void Use() override {}

    netPlayerCache m_cache;                 // +0x08
};

// ── lobby ───────────────────────────────────────────────────────────────────

/** StartLobbyCountdownMessage — vtable @ 0x82070004 */
class StartLobbyCountdownMessage final : public TimeOnlyNetMessage<StartLobbyCountdownMessage, 1> {
public:
    static constexpr const char* kTypeName = "StartLobbyCountdownMessage";

    void Use() override;                    // @ 0x823BF658
};

/** CancelLobbyCountdownMessage — vtable @ 0x8207002C */
class CancelLobbyCountdownMessage final
    : public TimeOnlyNetMessage<CancelLobbyCountdownMessage, 1> {
public:
    static constexpr const char* kTypeName = "CancelLobbyCountdownMessage";

    void Use() override;                    // @ 0x823BF7C0
};
