/**
 * fiDeviceTcpIp.cpp — TCP connections as files
 * Rockstar Presents Table Tennis (Xbox 360, 2006)
 */

#include <cstdint>
#include <cstdlib>
#include <cstring>

#include "rage/fiDevice.hpp"
#include "xam/winsock.h"

extern "C" {
int _stricmp(const char* first, const char* second);        // @ 0x82433A40
void rage_DebugLog(const char* format, ...);                // empty in this build @ 0x8240E6D0
}

fiDeviceTcpIp g_deviceTcpIp;        // @ 0x825D06C4

namespace {

const int kInternetFamily = 2;
const int kStreamSocket = 1;
const int kWouldBlock = 10035;      // WSAEWOULDBLOCK

/**
 * Connects to a server from port 0x400. Without an address it looks up
 * "unknown", which fails. Returns the socket, or -1. @ 0x822E8CA8 | size: 0xD8
 */
int ConnectTo(const char* address, uint16_t port) {
    SOCKADDR_IN server = {};
    server.sin_addr = xinet_addr(address != nullptr ? address : "unknown");
    if (server.sin_addr == 0xFFFFFFFF) {
        return -1;
    }
    server.sin_family = kInternetFamily;
    server.sin_port = xhtons(port);

    const int socket = xsocket(kInternetFamily, kStreamSocket, 0);
    if (socket == -1) {
        return -1;
    }
    SOCKADDR_IN local = {};
    local.sin_family = kInternetFamily;
    local.sin_port = xhtons(0x400);
    xbind(socket, &local, sizeof(local));
    if (xconnect(socket, &server, sizeof(server)) < 0) {
        xclosesocket(socket);
        return -1;
    }
    return socket;
}

/** Makes a socket that listens on a port of this machine, or returns -1. */
int OpenServer(uint16_t port) {
    SOCKADDR_IN local;
    local.sin_family = kInternetFamily;
    local.sin_port = xhtons(port);
    local.sin_addr = 0;
    const int socket = xsocket(kInternetFamily, kStreamSocket, 0);
    if (socket != -1
        && (xbind(socket, &local, sizeof(local)) == -1 || xlisten(socket, 1) == -1)) {
        xclosesocket(socket);
        return -1;
    }
    return socket;
}

} // namespace

/** fiDeviceTcpIp::Open @ 0x822E8A18 | size: 0x1C0 — LISTEN waits for one client. */
int32_t fiDeviceTcpIp::Open(const char* name, bool /*isReadOnly*/) {
    if (strncmp(name, "tcpip:", 6) != 0) {
        return kInvalidHandle;
    }
    int port = 0;
    const char* text = name + 6;
    for (; *text != '\0' && *text != ':'; ++text) {
        port = port * 10 + *text - '0';
    }
    if (*text == '\0') {
        return kInvalidHandle;
    }
    const char* const address = text + 1;
    if (_stricmp(address, "LISTEN") != 0) {
        return ConnectTo(address, static_cast<uint16_t>(port));
    }

    const int server = OpenServer(static_cast<uint16_t>(port));
    if (server == -1) {
        rage_DebugLog("Unable to establish server on port %d, already in use?", port);
        return kInvalidHandle;
    }
    rage_DebugLog("Waiting for connection on port %d...", port);
    SOCKADDR_IN client;
    int32_t length = sizeof(client);
    xgetsockname(server, &client, &length);
    const int accepted = xaccept(server, &client, &length);
    Close(server);
    return accepted < 0 ? kInvalidHandle : accepted;
}

/** fiDeviceTcpIp::Create @ 0x822E8BD8 | size: 0x18 */
int32_t fiDeviceTcpIp::Create(const char* name) {
    return Open(name, false);
}

/** fiDeviceTcpIp::Read @ 0x822E8C48 | size: 0x58 */
int32_t fiDeviceTcpIp::Read(int32_t handle, void* buffer, int32_t size) {
    const int received = xrecv(handle, buffer, size, 0);
    return received == -1 && xWSAGetLastError() == kWouldBlock ? 0 : received;
}

/** fiDeviceTcpIp::Write @ 0x822E8BF0 | size: 0x58 */
int32_t fiDeviceTcpIp::Write(int32_t handle, const void* buffer, int32_t size) {
    const int sent = xsend(handle, buffer, size, 0);
    return sent == -1 && xWSAGetLastError() == kWouldBlock ? 0 : sent;
}

/** fiDeviceTcpIp::Close @ 0x822E8CA0 | size: 0x8 */
int32_t fiDeviceTcpIp::Close(int32_t handle) {
    return xclosesocket(handle);
}
