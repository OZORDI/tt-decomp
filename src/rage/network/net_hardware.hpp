/**
 * net_hardware.hpp — sockets
 * RAGE engine — Rockstar Presents Table Tennis (Xbox 360, 2006)
 *
 * The name netHardware is from a debug text, netSocket is ours.
 */
#pragma once

#include <cstdint>

#include "rage/at_pool.hpp"
#include "rage/intrusive_list.hpp"
#include "rage/network/net_address.hpp"

namespace rage {

class netHardware;

/** A UDP socket that does not wait, size 0x30 */
class netSocket {
public:
    enum Error : int32_t {
        kNoError = 0,
        kNetworkDown = 1,
        kNoBuffers = 2,
        kMessageTooLong = 3,
        kHostUnreachable = 4,
        kConnectionReset = 5,
        kUnknownError = 6,
    };
    static constexpr int kReceiveBufferSize = 0x400;

    explicit netSocket(netHardware* hardware) : m_pHardware(hardware) { Reset(); }

    static const char* GetErrorText(int32_t error);   // @ 0x82419350

    bool IsOpen() const;                          // @ 0x824167C0
    /** For a new socket and for all sockets when the network is started. @ 0x824167E0 */
    bool Init();
    /** Also forgets the port. @ 0x824168B8 */
    void Close();
    /** Sets the port. Opens the socket at once if the network is started. Inlined in the original. */
    bool Bind(uint16_t port);

    bool SendTo(const netAddress& address, const void* data, int size);   // @ 0x82416A38
    /**
     * Writes up to kReceiveBufferSize bytes. Returns their number, 0 if nothing has come and -1
     * after an error. The sender is known after an error, too. @ 0x82416CE0
     */
    int ReceiveFrom(netAddress& from, void* buffer);

    /** Of the last operation. */
    int32_t GetError() const { return m_error; }
    const netAddress& GetBroadcastAddress() const { return m_broadcastAddress; }
    uint16_t GetPort() const { return m_address.m_port; }
    bool CanBroadcast() const { return IsOpen() && m_canBroadcast; }

private:
    enum Type : int32_t { kNoType = -1, kUdp = 0 };
    static constexpr int32_t kInvalidHandle = -1;

    void Reset();                                // inlined in the original
    bool Open();                                 // @ 0x82416B48
    bool OpenHandle();                           // inlined in the original
    static int32_t GetLastError();               // @ 0x82416940

    netAddress m_broadcastAddress;               // +0x00  of this port, for all consoles; set by Open()
    netAddress m_address;                        // +0x08  that of this console
    int32_t m_type = kNoType;                    // +0x10
    int32_t m_port = 0;                          // +0x14
    int32_t m_handle = kInvalidHandle;           // +0x18
    netHardware* m_pHardware;                    // +0x1C
    int32_t m_error = kNoError;                  // +0x20
public:
    ListLinks<netSocket> m_links;                // +0x24
private:
    uint8_t m_isInitialized : 1 = 0;             // +0x2C
    uint8_t m_shouldOpen : 1 = 0;
    uint8_t m_canBroadcast : 1 = 0;
};

/** The sockets of the game, size 0x1AC */
class netHardware {
public:
    netHardware() = default;
    netHardware(const netHardware&) = delete;
    netHardware& operator=(const netHardware&) = delete;
    ~netHardware();                              // @ 0x824190C8

    bool StartNetwork();                         // @ 0x82418F40
    /** Closes the sockets, but does not destroy them. True. @ 0x82419048 */
    bool StopNetwork();
    bool IsStarted() const { return m_state == kStarted; }

    /** Null if there are too many. @ 0x82419128 */
    netSocket* CreateSocket();
    void DestroySocket(netSocket* socket);       // @ 0x82419278

private:
    static constexpr int kMaxSockets = 8;
    enum State : int32_t { kStopped = 0, kStarted = 2 };

    atInlinePool<netSocket, kMaxSockets> m_pool;               // +0x000
    IntrusiveList<netSocket, &netSocket::m_links> m_sockets;   // +0x198
    int32_t m_state = kStopped;                                // +0x1A4
    [[maybe_unused]] int32_t m_unk1A8 = 0;                                     // +0x1A8  only the constructor writes it
};

} // namespace rage
