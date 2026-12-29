/**
 * pong_net_message.hpp — base classes of the network messages
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The class names and the hierarchy come from the RTTI of the original, with
 * two exceptions: PooledNetMessage and TimeOnlyNetMessage do not exist there.
 * They hold the code that the original repeats in every message class.
 */
#pragma once

#include <cfloat>
#include <cstdint>

#include "game/network/net_io_bit_buffer.hpp"
#include "game/network/pong_net_message_data.hpp"
#include "game/network/pong_net_message_pool.hpp"
#include "platform/platform.h"

/** For a number that was read. There are two players, and nobody asks later whether the number names one of them. */
inline void CheckPlayerIndex(uint8_t& playerIndex) {
#if !TT_PLATFORM_XBOX360
    playerIndex = playerIndex == 0 ? 0 : 1;
#else
    (void)playerIndex;
#endif
}

/**
 * PongNetMessage — vtable @ 0x8206C304
 *
 * Messages are taken from a pool, filled, written to a buffer and returned to
 * the pool. On the receiving side they are read from a buffer and used, either
 * at once or when their time has come.
 */
class PongNetMessage {
public:
    using Buffer = rage::datBitBuffer;

    virtual ~PongNetMessage() = default;        // [0] @ 0x823BC0A8
    virtual void Read(Buffer& buffer) = 0;      // [1]
    virtual void Write(Buffer& buffer) = 0;     // [2]
    virtual void Print() {}                     // [3] debug output
    virtual void Use() = 0;                     // [4] applies a received message
    virtual void ReturnToPool() = 0;            // [5]
    virtual int32_t GetTypeId() const = 0;      // [6] -1 until the type is registered
    virtual const char* GetTypeName() const = 0;  // [7]

    static void operator delete(void* block) { rage_free(block); }
    static void* operator new(size_t, void* place) { return place; }
    static void operator delete(void*, void*) {}

    float m_time = -FLT_MAX;                    // +0x04  when the event happened

protected:
    void ReadTime(Buffer& buffer) { buffer.ReadFloat(&m_time); }
    void WriteTime(Buffer& buffer) const { buffer.AppendFloat(m_time); }
};

/** Adds the message pool and the type record of `Message`. */
template <class Message, class Base, int Count>
class PooledNetMessage : public Base {
public:
    using Holder = pongNetMessageHolder<Message, Count>;

    // Returns null when all messages are in use.
    static Message* Allocate() { return s_holder.m_pPool->Allocate(); }

    void ReturnToPool() override { s_holder.m_pPool->Free(static_cast<Message*>(this)); }
    int32_t GetTypeId() const override { return s_type.m_id; }
    const char* GetTypeName() const override { return Message::kTypeName; }

    static netMessageType s_type;
    static Holder s_holder;
};

template <class Message, class Base, int Count>
netMessageType PooledNetMessage<Message, Base, Count>::s_type{Message::kTypeName};

template <class Message, class Base, int Count>
typename PooledNetMessage<Message, Base, Count>::Holder
    PooledNetMessage<Message, Base, Count>::s_holder;

/** Message whose only content is its time. Read @ 0x823BDD98, Write @ 0x823BBB40. */
template <class Message, int Count>
class TimeOnlyNetMessage : public PooledNetMessage<Message, PongNetMessage, Count> {
public:
    void Read(PongNetMessage::Buffer& buffer) override { this->ReadTime(buffer); }
    void Write(PongNetMessage::Buffer& buffer) override { this->WriteTime(buffer); }
};

/** PlayerTimedMessage — sent by one player, used at a given time. */
class PlayerTimedMessage : public PongNetMessage {
public:
    void Read(Buffer& buffer) override;                      // @ 0x823B5FE0
    void Write(Buffer& buffer) override;                     // @ 0x823BA5F0
    virtual void Set(uint8_t playerIndex, float time);       // [8] @ 0x823B5FD0

    uint8_t m_playerIndex = 0xFF;                            // +0x08
};

/** PlayerActionMessage — sent by one player, stamped with the current time. */
class PlayerActionMessage : public PongNetMessage {
public:
    void Read(Buffer& buffer) override;                      // @ 0x823B5FE0
    void Write(Buffer& buffer) override;                     // @ 0x823BA5F0
    virtual void Set(uint8_t playerIndex);                   // [8] @ 0x823B86E8

    uint8_t m_playerIndex = 0xFF;                            // +0x08
};

/** A message of the pool that goes back at the end of the scope. */
template <class Message>
class PooledMessage {
public:
    PooledMessage() : m_pMessage(Message::Allocate()) {}
    ~PooledMessage() {
        if (m_pMessage != nullptr) {
            m_pMessage->ReturnToPool();
        }
    }
    PooledMessage(const PooledMessage&) = delete;
    PooledMessage& operator=(const PooledMessage&) = delete;

    Message* operator->() const { return m_pMessage; }
    Message& operator*() const { return *m_pMessage; }

private:
    Message* m_pMessage;
};
