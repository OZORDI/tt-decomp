/**
 * network.c - Xbox 360 network imports on BSD sockets
 * Rockstar Presents Table Tennis
 *
 * See include/xam/network.h.
 */

#include "xam/network.h"

#include <arpa/inet.h>
#include <errno.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>

/* ── XNet ────────────────────────────────────────────────────────────────── */

/* Nothing has to be started on the host. */

int NetDll_XNetStartup(int caller, void* params)
{
    (void)caller;
    (void)params;
    return ERROR_SUCCESS;
}

uint32_t XNetStartup(void* params)
{
    return (uint32_t)NetDll_XNetStartup(1, params);
}

uint32_t XNetCleanup(void)
{
    return ERROR_SUCCESS;
}

uint32_t XNetGetTitleXnAddr(XNADDR* pAddr)
{
    memset(pAddr, 0, sizeof(*pAddr));
    return XNET_GET_XNADDR_NONE;
}

uint32_t XNetXnAddrToInAddr(const XNADDR* pxna, const XNKID* pxnkid, uint32_t* pina)
{
    (void)pxna;
    (void)pxnkid;
    *pina = 0;
    return WSAEINVAL;
}

uint32_t XNetInAddrToXnAddr(uint32_t ina, XNADDR* pxna, XNKID* pxnkid)
{
    (void)ina;
    if (pxna != NULL) {
        memset(pxna, 0, sizeof(*pxna));
    }
    if (pxnkid != NULL) {
        memset(pxnkid, 0, sizeof(*pxnkid));
    }
    return WSAEINVAL;
}

uint32_t XNetQosListen(const XNKID* pxnkid, const uint8_t* pb, uint32_t cb,
                       uint32_t dwBitsPerSec, uint32_t dwFlags)
{
    (void)pxnkid;
    (void)pb;
    (void)cb;
    (void)dwBitsPerSec;
    (void)dwFlags;
    return ERROR_NOT_SUPPORTED;
}

uint32_t XNetQosLookup(uint32_t cxna, const XNADDR* const* apxna, const XNKID* const* apxnkid,
                       const XNKEY* const* apxnkey, uint32_t cina, const uint32_t* aina,
                       const uint32_t* ainaService, uint32_t cProbes,
                       uint32_t dwBitsPerSec, uint32_t dwFlags, void** phEvent,
                       XNQOS** pxnqos)
{
    (void)cxna;
    (void)apxna;
    (void)apxnkid;
    (void)apxnkey;
    (void)cina;
    (void)aina;
    (void)ainaService;
    (void)cProbes;
    (void)dwBitsPerSec;
    (void)dwFlags;
    if (phEvent != NULL) {
        *phEvent = NULL;
    }
    if (pxnqos != NULL) {
        *pxnqos = NULL;
    }
    return ERROR_NOT_SUPPORTED;
}

uint32_t XNetQosRelease(XNQOS* pxnqos)
{
    (void)pxnqos;       /* XNetQosLookup never hands one out */
    return ERROR_SUCCESS;
}

/* ── Sockets ─────────────────────────────────────────────────────────────── */

int NetDll_WSAStartup(int caller, int32_t version, WSADATA* data)
{
    (void)caller;

    if (data != NULL) {
        memset(data, 0, sizeof(*data));
        data->wVersion = (uint16_t)version;
        data->wHighVersion = 0x0202;
    }
    return 0;
}

int NetDll_WSACleanup(int caller)
{
    (void)caller;
    return 0;
}

static struct sockaddr_in ToHostAddress(const SOCKADDR_IN* address)
{
    struct sockaddr_in host = {0};
    host.sin_family = AF_INET;
    host.sin_port = address->sin_port;
    host.sin_addr.s_addr = address->sin_addr;
    return host;
}

/** Stores an address if there is room for it. */
static void FromHostAddress(const struct sockaddr_in* host, SOCKADDR_IN* address, int32_t* length)
{
    if (address != NULL && length != NULL && *length >= (int32_t)sizeof(SOCKADDR_IN)) {
        memset(address, 0, sizeof(*address));
        address->sin_family = 2;
        address->sin_port = host->sin_port;
        address->sin_addr = host->sin_addr.s_addr;
        *length = (int32_t)sizeof(*address);
    }
}

/** False, with the error set, if an address is too short. */
static int IsAddressLength(int32_t length)
{
    if (length < (int32_t)sizeof(SOCKADDR_IN)) {
        errno = EFAULT;
        return 0;
    }
    return 1;
}

int32_t NetDll_socket(int caller, int32_t family, int32_t type, int32_t protocol)
{
    (void)caller;

    enum { kVoiceProtocol = 254 };      /* UDP with voice data on the console */
    if (family != 2) {
        errno = EINVAL;
        return -1;
    }
    /* 1 is a stream and 2 a datagram socket on both systems. */
    return socket(AF_INET, type, protocol == kVoiceProtocol ? IPPROTO_UDP : protocol);
}

int NetDll_closesocket(int caller, int32_t s)
{
    (void)caller;
    return close(s);
}

int NetDll_ioctlsocket(int caller, int32_t s, int32_t command, uint32_t* argument)
{
    (void)caller;

    int value = 0;
    int result = -1;
    switch ((uint32_t)command) {
    case 0x8004667Eu:                   /* FIONBIO: do not wait */
        value = *argument != 0;
        result = ioctl(s, FIONBIO, &value);
        break;
    case 0x4004667Fu:                   /* FIONREAD: bytes that have arrived */
        result = ioctl(s, FIONREAD, &value);
        *argument = (uint32_t)value;
        break;
    default:
        errno = EINVAL;
        break;
    }
    return result;
}

int NetDll_setsockopt(int caller, int32_t s, int32_t level, int32_t name, const void* value,
                      int32_t length)
{
    (void)caller;

    static const struct { int32_t m_name; int m_host; } kOptions[] = {
        { 0x0004, SO_REUSEADDR }, { 0x0008, SO_KEEPALIVE }, { 0x0020, SO_BROADCAST },
        { 0x1001, SO_SNDBUF },    { 0x1002, SO_RCVBUF },
    };
    enum { kSocketLevel = 0xFFFF, kTcpNoDelay = 1 };

    if (level == IPPROTO_TCP && name == kTcpNoDelay) {
        return setsockopt(s, IPPROTO_TCP, TCP_NODELAY, value, (socklen_t)length);
    }
    for (size_t i = 0; level == kSocketLevel && i < sizeof(kOptions) / sizeof(kOptions[0]); ++i) {
        if (kOptions[i].m_name == name) {
            return setsockopt(s, SOL_SOCKET, kOptions[i].m_host, value, (socklen_t)length);
        }
    }
    /* Encryption (0x5801) and other options of the console have no counterpart. */
    return 0;
}

int NetDll_getsockname(int caller, int32_t s, SOCKADDR_IN* name, int32_t* length)
{
    (void)caller;

    struct sockaddr_in host = {0};
    socklen_t hostLength = sizeof(host);
    const int result = getsockname(s, (struct sockaddr*)&host, &hostLength);
    if (result == 0) {
        FromHostAddress(&host, name, length);
    }
    return result;
}

int NetDll_bind(int caller, int32_t s, const SOCKADDR_IN* name, int32_t length)
{
    (void)caller;

    if (!IsAddressLength(length)) {
        return -1;
    }
    struct sockaddr_in host = ToHostAddress(name);
    int result = bind(s, (const struct sockaddr*)&host, sizeof(host));
    if (result != 0 && errno == EADDRINUSE && host.sin_port != 0) {
        /* On the console the ports belong to the game alone, and it does not expect this to fail. */
        fprintf(stderr, "[host] port %u belongs to another program: a free port is used, "
                        "other computers will not find this game\n", (unsigned)ntohs(host.sin_port));
        host.sin_port = 0;
        result = bind(s, (const struct sockaddr*)&host, sizeof(host));
    }
    return result;
}

int NetDll_connect(int caller, int32_t s, const SOCKADDR_IN* name, int32_t length)
{
    (void)caller;

    if (!IsAddressLength(length)) {
        return -1;
    }
    const struct sockaddr_in host = ToHostAddress(name);
    return connect(s, (const struct sockaddr*)&host, sizeof(host));
}

int NetDll_listen(int caller, int32_t s, int32_t backlog)
{
    (void)caller;
    return listen(s, backlog);
}

int32_t NetDll_accept(int caller, int32_t s, SOCKADDR_IN* address, int32_t* length)
{
    (void)caller;

    struct sockaddr_in host = {0};
    socklen_t hostLength = sizeof(host);
    const int accepted = accept(s, (struct sockaddr*)&host, &hostLength);
    if (accepted >= 0) {
        FromHostAddress(&host, address, length);
    }
    return accepted;
}

int NetDll_send(int caller, int32_t s, const void* buffer, int32_t length, int32_t flags)
{
    (void)caller;
    return (int)send(s, buffer, (size_t)length, flags);
}

int NetDll_recv(int caller, int32_t s, void* buffer, int32_t length, int32_t flags)
{
    (void)caller;
    return (int)recv(s, buffer, (size_t)length, flags);
}

int NetDll_sendto(int caller, int32_t s, const void* buffer, int32_t length, int32_t flags,
                  const SOCKADDR_IN* to, int32_t toLength)
{
    if (to == NULL) {
        return NetDll_send(caller, s, buffer, length, flags);
    }
    if (!IsAddressLength(toLength)) {
        return -1;
    }
    const struct sockaddr_in host = ToHostAddress(to);
    return (int)sendto(s, buffer, (size_t)length, flags, (const struct sockaddr*)&host,
                       sizeof(host));
}

int NetDll_recvfrom(int caller, int32_t s, void* buffer, int32_t length, int32_t flags,
                    SOCKADDR_IN* from, int32_t* fromLength)
{
    (void)caller;

    struct sockaddr_in host = {0};
    socklen_t hostLength = sizeof(host);
    const int received = (int)recvfrom(s, buffer, (size_t)length, flags,
                                       (struct sockaddr*)&host, &hostLength);
    if (received >= 0) {
        FromHostAddress(&host, from, fromLength);
    }
    return received;
}

uint32_t NetDll_inet_addr(const char* text)
{
    return inet_addr(text);
}

int32_t NetDll_WSAGetLastError(void)
{
    static const struct { int m_host; int32_t m_winsock; } kErrors[] = {
        { 0,             0 },
        { EINTR,         10004 },
        { EBADF,         10009 },
        { EACCES,        10013 },
        { EFAULT,        10014 },
        { EINVAL,        WSAEINVAL },
        { EWOULDBLOCK,   WSAEWOULDBLOCK },
        { EINPROGRESS,   10036 },
        { ENOTSOCK,      10038 },
        { EMSGSIZE,      10040 },
        { EADDRINUSE,    10048 },
        { EADDRNOTAVAIL, 10049 },
        { ENETUNREACH,   10051 },
        { ECONNRESET,    10054 },
        { ENOBUFS,       10055 },
        { ENOTCONN,      10057 },
        { ETIMEDOUT,     10060 },
        { ECONNREFUSED,  10061 },
        { EHOSTUNREACH,  10065 },
    };

    for (size_t i = 0; i < sizeof(kErrors) / sizeof(kErrors[0]); ++i) {
        if (kErrors[i].m_host == errno) {
            return kErrors[i].m_winsock;
        }
    }
    return 10107;   /* WSASYSCALLFAILURE: some other host error */
}
