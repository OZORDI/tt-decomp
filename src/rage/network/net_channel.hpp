/**
 * net_channel.hpp — the part of a connection that sends and receives
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * Reliable messages are repeated until the other console has acknowledged them, and are only
 * accepted in their order. Unreliable ones are sent once. The names of the classes are ours.
 */
#pragma once

#include <cstdint>

#include "game/network/net_io_bit_buffer.hpp"
#include "rage/at_pool.hpp"
#include "rage/intrusive_list.hpp"
#include "rage/network/net_address.hpp"
#include "rage/network/net_packet.hpp"

namespace rage {

class netSocket;

/** Settings of a channel, from the file tune/net/PongNet. Times are in milliseconds. */
struct netChannelPolicies {
    int32_t m_retransTimeout = 200;      // +0x00
    int32_t m_connectTimeout = 1000;     // +0x04
    int32_t m_maxRetries = 10;           // +0x08
    int32_t m_keepAliveInterval = 1000;  // +0x0C  0: never
    int32_t m_qosInterval = 1000;        // +0x10  of the pings, 0: never
    // +0x14, a whole word: the original copies all six words of the policies.
    uint32_t m_notifyAcks : 1;           // there is a message for each acknowledgement
    uint32_t m_isCompressed : 1;
    uint32_t m_reservedFlags : 30;       // never written, purpose unknown

    netChannelPolicies() : m_notifyAcks(1), m_isCompressed(0) {}
};

/** A message in a queue, size 0x44 */
struct netQueuedMessage {
    explicit netQueuedMessage(const netBitBuffer& message);   // @ 0x82416DD0
    ~netQueuedMessage() { m_message.Clear(); }
    netQueuedMessage(const netQueuedMessage&) = delete;
    /** Also copies the links. Inlined in the original. */
    netQueuedMessage& operator=(const netQueuedMessage& other);

    int32_t m_sendCount = 0;                 // +0x00
    uint32_t m_time = 0;                     // +0x04  when it was queued; then, when it is sent again
    uint16_t m_sequence = 0;                 // +0x08
    netAddress m_address;                    // +0x0C
    ListLinks<netQueuedMessage> m_links;     // +0x14
    netBitBuffer m_message;                  // +0x1C
};

/** The messages of all channels. */
class netMessagePool {
public:
    netMessagePool() = default;
    netMessagePool(const netMessagePool&) = delete;
    netMessagePool& operator=(const netMessagePool&) = delete;
    ~netMessagePool() { Destroy(); }

    void Create(int count);                      // @ 0x82416E58
    void Destroy();                              // @ 0x82416EC0
    /** Null if there is no room. Inlined in the original. */
    netQueuedMessage* Allocate(const netBitBuffer& message);
    void Free(netQueuedMessage* message);        // @ 0x82416F20

private:
    atPoolBase* m_pPool = nullptr;
};

/** Gets to know what a channel does; the game has none. vtable unknown */
class netChannelListener {
public:
    virtual ~netChannelListener() = default;                                  // [0]
    virtual void OnReservedAtStart() = 0;                                     // [1] no caller found, purpose unknown
    virtual void OnSecondReservedAtStart() = 0;                               // [2] no caller found, purpose unknown
    virtual void OnReservedBeforeListenerSet() = 0;                           // [3] no caller found, purpose unknown
    virtual void OnListenerSet(int channel, uint32_t time) = 0;               // [4]
    virtual void OnUpdate(uint32_t time) = 0;                                 // [5]
    virtual void OnReservedAfterUpdate() = 0;                                 // [6] no caller found, purpose unknown
    virtual void OnPacketReceived(int channel, const netPacket& packet) = 0;  // [7]
    virtual void OnPacketSent(int channel, const netPacket& packet) = 0;      // [8]
};

/** Size 0xD0 */
class netChannel {
public:
    enum State : int32_t {
        kClosed = 0,
        kOpening = 1,   // waits for the first reliable message of the other console
        kOpen = 2,
        kClosing = 3,   // sends what is left in the queues
    };
    /** Kinds of messages, for Queue() and Send(). */
    enum Kinds : uint32_t { kReliable = 0x01, kUnreliable = 0x02 };
    /** The messages that ChangeAddress() changes. */
    enum Queues : uint32_t { kNewMessages = 0x01, kUnacknowledgedMessages = 0x02, kAllQueues = 0x03 };

    /** The travel times of the last pings. */
    struct Statistics {
        static constexpr int kMaxSamples = 16;

        void Clear();
        void Add(uint32_t sample);
        /** 0 without samples. */
        uint32_t GetAverage() const { return m_count > 0 ? m_sum / static_cast<uint32_t>(m_count) : 0; }

        int32_t m_count = 0;                   // +0x00
        int32_t m_last = 0;                    // +0x04  index
        uint32_t m_sum = 0;                    // +0x08
        uint32_t m_samples[kMaxSamples] = {};  // +0x0C
        alignas(8) uint64_t m_total = 0;       // +0x50  number of all samples
    };

    netChannel();                                                // @ 0x82416F80
    netChannel(const netChannel&) = delete;
    netChannel& operator=(const netChannel&) = delete;
    ~netChannel() { Reset(); }

    /** Drops all messages and closes the channel. @ 0x82418398 */
    void Reset();
    /** After Reset(). Inlined in the original. */
    void Init(int id, uint16_t protocolId, netMessagePool* messages) {
        m_id = id;
        m_protocolId = protocolId;
        m_pMessages = messages;
    }
    /** As if the channel were new, but it keeps what Init() has set. Inlined in the original. */
    void Restart() {
        const int id = m_id;
        const uint16_t protocolId = m_protocolId;
        netMessagePool* const messages = m_pMessages;
        Reset();
        Init(id, protocolId, messages);
    }
    /** Starts to wait for the answer of the other console. Inlined in the original. */
    void Open(const netAddress& address) {
        m_address = address;
        m_state = kOpening;
    }
    /** Also starts the timers and the statistics anew. @ 0x824170A0 */
    void SetPolicies(const netChannelPolicies& policies);
    const netChannelPolicies& GetPolicies() const { return m_policies; }
    void SetListener(netChannelListener* listener);              // @ 0x82417158
    netChannelListener* GetListener() const { return m_pListener; }
    /** Also changes the messages that are waiting in queues. True. @ 0x824171C0 */
    bool ChangeAddress(const netAddress& address, uint32_t queues);

    int GetId() const { return m_id; }
    const netAddress& GetAddress() const { return m_address; }
    /** How often the message has been sent that the other console does not acknowledge. */
    int GetMaxSendCount() const { return m_maxSendCount; }
    const Statistics& GetStatistics() const { return m_statistics; }

    void SetState(State state) { m_state = state; }
    bool IsClosed() const { return m_state == kClosed; }
    bool IsOpening() const { return m_state == kOpening; }
    bool IsOpen() const { return m_state == kOpen; }
    bool IsClosing() const;                                      // @ 0x824172B8
    /** Is open or is being opened. @ 0x824172D8 */
    bool CanSend() const;
    /** Whether messages wait in the queues, or for an acknowledgement. @ 0x824175B8 */
    bool HasMessages() const;
    /** Whether the other console has yet to hear that a reliable message has arrived. */
    bool OwesAcknowledgement() const { return static_cast<int16_t>(m_nextReceived - m_lastReceived) > 1; }

    /** Writes the number of the message to `sequence` unless that is null. @ 0x82417328 */
    bool Queue(netBitBuffer& message, uint32_t flags, uint16_t* sequence);
    /** Sends the queues of these kinds. False if the channel is closed and after an error. @ 0x82417628 */
    bool Send(netSocket& socket, uint32_t kinds);

    /** What to do with a message that was received; false if it has to be dropped. */
    bool ReceiveReliable(netBitBuffer& message);                 // @ 0x82417ED8
    bool ReceiveUnreliable(netBitBuffer& message);               // @ 0x82418020
    /** Forgets the messages that the other console has got. True. @ 0x82418260 */
    bool ReceiveAcknowledgement(const netPacket& packet);

private:
    using MessageQueue = IntrusiveList<netQueuedMessage, &netQueuedMessage::m_links>;

    static void SetAddresses(MessageQueue& queue, const netAddress& address);   // inlined in the original
    void RestartKeepAlive();
    /** Adds what is due: a sign of life, a ping, the answer to a ping. Inlined in the original. */
    void QueueServiceMessages(uint32_t now);
    /**
     * Adds a message to the packet. Sends the packet first if there is no room, or if it has
     * messages for another address. False if that fails. Inlined in the original.
     */
    bool AddOrSend(netPacket& packet, netSocket& socket, netAddress& address, netQueuedMessage& message,
                   bool isReliable);
    void FreeAll(MessageQueue& queue);
    bool SendPacket(netPacket& packet, netSocket& socket, const netAddress& address);   // @ 0x82417DE8
    void AddToPacket(netPacket& packet, netQueuedMessage& message, bool isReliable);    // @ 0x824186A0
    void OnPong(netBitBuffer& message);                                                 // @ 0x824185C8

    MessageQueue m_reliable;                       // +0x00
    MessageQueue m_unreliable;                     // +0x0C
    MessageQueue m_unacknowledged;                 // +0x18  reliable messages that were sent
    uint16_t m_lastQueued = 0;               // +0x24  numbers of reliable messages
    uint16_t m_nextReceived = 1;             // +0x26
    uint16_t m_lastReceived = 0;             // +0x28  as the other console has been told
    uint16_t m_lastAcknowledged = 0;         // +0x2A
    uint16_t m_lastQueuedUnreliable = 0;     // +0x2C  numbers of unreliable messages
    uint16_t m_nextReceivedUnreliable = 1;   // +0x2E
    uint16_t m_reservedAfterNextReceived = 0;   // +0x30  only cleared, purpose unknown
    uint16_t m_reservedBeforeMessages = 0;      // +0x32  the same
    netMessagePool* m_pMessages = nullptr;   // +0x34
    netChannelPolicies m_policies;           // +0x38
    int32_t m_id = -1;                       // +0x50
    netAddress m_address;                    // +0x54
    uint32_t m_nextKeepAlive = 0;            // +0x5C
    uint32_t m_nextPing = 0;                 // +0x60
    int32_t m_maxSendCount = 0;              // +0x64  of the messages in the last Send()
    Statistics m_statistics;                 // +0x68
    int32_t m_state = kClosed;               // +0xC0  State
    uint32_t m_pingTime = 0;                 // +0xC4  from the ping that has to be answered
    netChannelListener* m_pListener = nullptr;   // +0xC8
    uint16_t m_protocolId = 0;               // +0xCC
    uint8_t m_hasQueuedReliable : 1;         // +0xCE
    uint8_t m_mustSendPong : 1;
};

} // namespace rage
