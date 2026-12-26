/**
 * console_network.h - packets between consoles, through the relay of the online service or in the local network
 * Rockstar Presents Table Tennis
 *
 * The console has XNet for this: it translates between addresses of consoles (XNADDR) and those of sockets, and hides how
 * the packets get there. Here a console on the online service has a made-up address from 240.0.0.0 up, and what is sent to
 * it goes to the relay (tools/tt-server/src/relay.h). In the local network every packet starts with the number of the
 * machine that has sent it, because an address of a socket has to lead back to the console. src/xam/network.c uses these
 * functions.
 *
 * Addresses are in network order.
 */
#pragma once

#include <netinet/in.h>
#include <stdbool.h>
#include <stdint.h>

#include "xam/network.h"

#ifdef __cplusplus
extern "C" {
#endif

/** The port that the game has asked for, in host order, even if it got another one. */
void ConsoleNetwork_OnBind(int socket, uint16_t port);
void ConsoleNetwork_OnClose(int socket);
/** As sendto and recvfrom. */
int ConsoleNetwork_Send(int socket, const void* data, int32_t size, int32_t flags, const struct sockaddr_in* to);
int ConsoleNetwork_Receive(int socket, void* data, int32_t size, int32_t flags, struct sockaddr_in* from);

/** Address of this console. Returns XNET_GET_XNADDR_* bits. */
uint32_t ConsoleNetwork_GetOwnAddress(XNADDR* address);
bool ConsoleNetwork_FindIp(const XNADDR* console, const XNKID* session, uint32_t* ip);
/** Of a console that has sent something. */
bool ConsoleNetwork_FindConsole(uint32_t ip, XNADDR* console);

#ifdef __cplusplus
}

#include <array>
#include <string>

/** The part for the client of the online service. */
namespace xlive::network {

using Machine = std::array<uint8_t, 6>;

constexpr uint8_t kLiveSessionKind = 0xAE;      // first byte of the ids that the online service gives out

struct RelayAccess {
    std::string m_host;
    uint16_t m_port = 0;
    uint32_t m_address = 0;         // of this console, 240.0.0.0 or above
    std::array<uint8_t, 8> m_tag{};
    std::array<uint8_t, 16> m_key{};
};

void SetMachine(const Machine& machine);
/** Waits until the relay has answered, but not for ever. False: it has not, and goes on trying. */
bool OpenRelay(const RelayAccess& access);
void CloseRelay();

/** `payload` comes back in an answer. */
constexpr int kProbeSize = 8;
using Probe = std::array<uint8_t, kProbeSize>;
bool SendProbe(const XNADDR& console, const XNKID& session, const Probe& payload);

}  // namespace xlive::network

/** In quality.cpp. */
namespace xlive::quality {

bool IsListening(const XNKID& session);
void OnAnswer(const network::Probe& payload);

}  // namespace xlive::quality
#endif
