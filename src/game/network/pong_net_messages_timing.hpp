/**
 * pong_net_messages_timing.hpp — clock synchronisation messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Offsets in comments are those of the original (32-bit vtable pointer).
 */
#pragma once

#include "game/network/pong_net_message.hpp"

/**
 * MatchTimeSyncMessage — vtable @ 0x8206F554
 * Answer to a MatchTimeSyncRequestMessage.
 * m_unk18 is multiplied by the frame rate when it is read. The sender stores the
 * divided value, clamped to 0..1.
 */
class MatchTimeSyncMessage final
    : public PooledNetMessage<MatchTimeSyncMessage, PongNetMessage, 10> {
public:
    static constexpr const char* kTypeName = "MatchTimeSyncMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B70A8
    void Write(Buffer& buffer) override;    // @ 0x823B7130
    void Use() override {}

    netClockTime m_requestTime;             // +0x08  copied from the request
    netClockTime m_senderTime;              // +0x10
    float    m_frameRate = 0.0f;            // +0x18  in frames; sent divided by the frame rate
    uint16_t m_pingMs = 0;                  // +0x1C  see MatchTimeSyncRequestMessageEx
};

/** MatchTimeSyncRequestMessage — vtable @ 0x8206F57C */
class MatchTimeSyncRequestMessage final
    : public PooledNetMessage<MatchTimeSyncRequestMessage, PongNetMessage, 10> {
public:
    static constexpr const char* kTypeName = "MatchTimeSyncRequestMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B72E0
    void Write(Buffer& buffer) override;    // @ 0x823B7928
    void Use() override {}

    netClockTime m_requestTime;             // +0x08
};

/**
 * MatchTimeSyncRequestMessageEx — vtable @ 0x8206FB4C
 * m_pingMs is the value returned by 0x8239A868 for the receiver. The receiver adds
 * its own value and multiplies by 0.0005, which gives seconds one way if the
 * values are round trips in milliseconds.
 */
class MatchTimeSyncRequestMessageEx final
    : public PooledNetMessage<MatchTimeSyncRequestMessageEx, PongNetMessage, 10> {
public:
    static constexpr const char* kTypeName = "MatchTimeSyncRequestMessageEx";

    void Read(Buffer& buffer) override;     // @ 0x823B73F0
    void Write(Buffer& buffer) override;    // @ 0x823B7470
    void Use() override {}

    netClockTime m_requestTime;             // +0x08
    float    m_frameRate = 0.0f;            // +0x10  same value as MatchTimeSyncMessage::m_frameRate
    uint16_t m_pingMs = 0;                  // +0x14
};

/** ForceMatchTimeSyncMessage — vtable @ 0x8206F5A4 */
class ForceMatchTimeSyncMessage final
    : public PooledNetMessage<ForceMatchTimeSyncMessage, PongNetMessage, 10> {
public:
    static constexpr const char* kTypeName = "ForceMatchTimeSyncMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B7AA0
    void Write(Buffer& buffer) override;    // @ 0x823B7AF0
    void Print() override;                  // @ 0x823B7608
    void Use() override {}

    netClockTime m_senderTime;              // +0x08
    uint16_t     m_pingMs = 0;              // +0x10
};

/**
 * SessionTimeSyncMessage — vtable @ 0x8206F5CC
 * Session clock version of MatchTimeSyncMessage. The field names are taken from
 * there because the layout is the same.
 */
class SessionTimeSyncMessage final
    : public PooledNetMessage<SessionTimeSyncMessage, PongNetMessage, 10> {
public:
    static constexpr const char* kTypeName = "SessionTimeSyncMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B7728
    void Write(Buffer& buffer) override;    // @ 0x823B7780
    void Use() override {}

    netClockTime m_requestTime;             // +0x08
    netClockTime m_senderTime;              // +0x10
    uint16_t     m_pingMs = 0;              // +0x18
};

/** SessionTimeSyncRequestMessage — vtable @ 0x8206F5F4 */
class SessionTimeSyncRequestMessage final
    : public PooledNetMessage<SessionTimeSyncRequestMessage, PongNetMessage, 10> {
public:
    static constexpr const char* kTypeName = "SessionTimeSyncRequestMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B72E0
    void Write(Buffer& buffer) override;    // @ 0x823B7928
    void Use() override {}

    netClockTime m_requestTime;             // +0x08
};

/** ForceSessionTimeSyncMessage — vtable @ 0x8206F61C */
class ForceSessionTimeSyncMessage final
    : public PooledNetMessage<ForceSessionTimeSyncMessage, PongNetMessage, 10> {
public:
    static constexpr const char* kTypeName = "ForceSessionTimeSyncMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B7AA0
    void Write(Buffer& buffer) override;    // @ 0x823B7AF0
    void Print() override;                  // @ 0x823B7B50
    void Use() override {}

    netClockTime m_senderTime;              // +0x08
    uint16_t     m_pingMs = 0;              // +0x10
};

/** TimedGameUpdateTimerMessage — vtable @ 0x8206FB74 */
class TimedGameUpdateTimerMessage final
    : public PooledNetMessage<TimedGameUpdateTimerMessage, PongNetMessage, 10> {
public:
    static constexpr const char* kTypeName = "TimedGameUpdateTimerMessage";

    void Read(Buffer& buffer) override;     // @ 0x823B7C00
    void Write(Buffer& buffer) override;    // @ 0x823B7C68
    void Use() override {}

    float m_timer = 0.0f;                   // +0x08  named after the message; nothing uses it
};
