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
#include <string.h>
#include <sys/socket.h>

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

uint32_t XNetQosLookup(uint32_t cxna, const XNADDR* axna, const XNKID* axnkid,
                       const XNKEY* axnkey, uint32_t cina, const uint32_t* aina,
                       const uint32_t* ainaService, uint32_t cProbes,
                       uint32_t dwBitsPerSec, uint32_t dwFlags, void** phEvent,
                       XNQOS** pxnqos)
{
    (void)cxna;
    (void)axna;
    (void)axnkid;
    (void)axnkey;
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

/* Start of WSADATA. The rest describes the library in text. */
typedef struct WsaData {
    uint16_t m_version;         /* +0x00 */
    uint16_t m_highVersion;     /* +0x02 */
} WsaData;

int NetDll_WSAStartup(int version, void* wsaData)
{
    if (wsaData != NULL) {
        WsaData* const data = (WsaData*)wsaData;
        data->m_version = (uint16_t)version;
        data->m_highVersion = 0x0202;
    }
    return 0;
}

int NetDll_WSACleanup(int caller)
{
    (void)caller;
    return 0;
}

typedef struct ConsoleSockAddr {
    uint16_t m_family;          /* +0x00  2 = AF_INET */
    uint16_t m_port;            /* +0x02  network order */
    uint32_t m_address;         /* +0x04  network order */
    uint8_t  m_zero[8];         /* +0x08 */
} ConsoleSockAddr;

int NetDll_sendto(int caller, int32_t s, const void* buf, int32_t len, int32_t flags,
                  const void* to, int32_t tolen)
{
    (void)caller;

    if (to == NULL) {
        return (int)send(s, buf, (size_t)len, flags);
    }
    if (tolen < (int32_t)sizeof(ConsoleSockAddr)) {
        errno = EFAULT;
        return -1;
    }
    const ConsoleSockAddr* const address = (const ConsoleSockAddr*)to;
    struct sockaddr_in host = {0};
    host.sin_family = AF_INET;
    host.sin_port = address->m_port;
    host.sin_addr.s_addr = address->m_address;
    return (int)sendto(s, buf, (size_t)len, flags, (const struct sockaddr*)&host, sizeof(host));
}

int NetDll_recvfrom(int caller, int32_t s, void* buf, int32_t len, int32_t flags,
                    void* from, int32_t* fromlen)
{
    (void)caller;

    struct sockaddr_in host = {0};
    socklen_t hostLength = sizeof(host);
    const int received = (int)recvfrom(s, buf, (size_t)len, flags,
                                       (struct sockaddr*)&host, &hostLength);
    if (received >= 0 && from != NULL && fromlen != NULL &&
        *fromlen >= (int32_t)sizeof(ConsoleSockAddr)) {
        const ConsoleSockAddr address = {
            .m_family = 2, .m_port = host.sin_port, .m_address = host.sin_addr.s_addr,
        };
        memcpy(from, &address, sizeof(address));
        *fromlen = (int32_t)sizeof(address);
    }
    return received;
}

int32_t NetDll_inet_addr(int caller, const char* cp)
{
    (void)caller;
    return (int32_t)inet_addr(cp);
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
