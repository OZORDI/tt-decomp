/**
 * network.h - Xbox 360 network imports, implemented for the host
 * Rockstar Presents Table Tennis
 *
 * The NetDll functions are the imports. They take the caller's identity first;
 * the game always passes 1. The XNet functions are the game's own wrappers,
 * without that parameter. Xbox Live is a server that runs tools/tt-server, see
 * docs/ONLINE.md; without one only the local network works.
 */

#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef ERROR_SUCCESS
#define ERROR_SUCCESS                0
#endif
#ifndef ERROR_NOT_SUPPORTED
#define ERROR_NOT_SUPPORTED          50
#endif
#ifndef ERROR_INVALID_PARAMETER
#define ERROR_INVALID_PARAMETER      87
#endif
#define WSAEACCES                    10013
#define WSAEINVAL                    10022
#define WSAEWOULDBLOCK               10035
#define WSAEINPROGRESS               10036
#define WSAENOTSOCK                  10038
#define WSAEMSGSIZE                  10040
#define WSAEAFNOSUPPORT              10047
#define WSAEADDRNOTAVAIL             10049
#define WSAENETDOWN                  10050
#define WSAECONNRESET                10054
#define WSAENOBUFS                   10055
#define WSAENOTCONN                  10057
#define WSAESHUTDOWN                 10058
#define WSAETIMEDOUT                 10060
#define WSAEHOSTUNREACH              10065
#define WSANOTINITIALISED            10093

/** Address of a console, 36 bytes. */
typedef struct _XNADDR {
    uint32_t ina;                /* +0x00  local address */
    uint32_t inaOnline;          /* +0x04  address on the internet */
    uint16_t wPortOnline;        /* +0x08 */
    uint8_t  abEnet[6];          /* +0x0A  MAC address */
    uint8_t  abOnline[20];       /* +0x10 */
} XNADDR;

typedef struct _XNKID {
    uint8_t ab[8];               /* session ID */
} XNKID;

typedef struct _XNKEY {
    uint8_t ab[16];              /* session key */
} XNKEY;

/** Quality of the connection to one host. */
typedef struct XNQOSINFO {
    uint8_t  bFlags;             /* +0x00  XNET_XNQOSINFO_* */
    uint8_t  bReserved;
    uint16_t cProbesXmit;        /* +0x02 */
    uint16_t cProbesRecv;        /* +0x04 */
    uint16_t cbData;             /* +0x06 */
    uint8_t* pbData;             /* +0x08 */
    uint16_t wRttMinInMsecs;     /* +0x0C */
    uint16_t wRttMedInMsecs;     /* +0x0E */
    uint32_t dwUpBitsPerSec;     /* +0x10 */
    uint32_t dwDnBitsPerSec;     /* +0x14 */
} XNQOSINFO;

#define XNET_XNQOSINFO_COMPLETE      0x01

/** Results of a quality of service query. */
typedef struct _XNQOS {
    uint32_t  cxnqos;            /* +0x00  number of hosts */
    uint32_t  cxnqosPending;     /* +0x04 */
    XNQOSINFO axnqosinfo[1];     /* +0x08  one per host */
} XNQOS;

/** What XNetGetTitleXnAddr returns when the console has no address. */
#define XNET_GET_XNADDR_PENDING      0       /* not yet */
#define XNET_GET_XNADDR_NONE         1
#define XNET_GET_XNADDR_TROUBLESHOOT 0x8000  /* the network does not work */

/** Settings of XNetStartup. The game sets none of them. */
typedef struct XNetStartupParams {
    uint8_t cfgSizeOfStruct;     /* +0x00 */
    uint8_t cfgOptions[12];      /* +0x01  0 for the usual value */
} XNetStartupParams;

/* ── XNet ────────────────────────────────────────────────────────────────── */

int NetDll_XNetStartup(int caller, void* params);                 /* @ 0x8258603C */
uint32_t XNetStartup(void* params);                               /* @ 0x82481C60 */
uint32_t XNetCleanup(void);                                       /* @ 0x82481C70 */

/** Returns XNET_GET_XNADDR bits. @ 0x82481D40 */
uint32_t XNetGetTitleXnAddr(XNADDR* pAddr);
/* These two return an error for a console that cannot be reached. */
uint32_t XNetXnAddrToInAddr(const XNADDR* pxna, const XNKID* pxnkid,
                            uint32_t* pina);                      /* @ 0x82481C78 */
uint32_t XNetInAddrToXnAddr(uint32_t ina, XNADDR* pxna, XNKID* pxnkid);   /* @ 0x82481C90 */

/** Whether this console answers those who measure the way to its session. */
uint32_t XNetQosListen(const XNKID* pxnkid, const uint8_t* pb, uint32_t cb,
                       uint32_t dwBitsPerSec, uint32_t dwFlags);  /* @ 0x82481CA8 */
/** The first three are arrays of pointers. @ 0x82481CC8 */
uint32_t XNetQosLookup(uint32_t cxna, const XNADDR* const* apxna, const XNKID* const* apxnkid,
                       const XNKEY* const* apxnkey, uint32_t cina, const uint32_t* aina,
                       const uint32_t* ainaService, uint32_t cProbes,
                       uint32_t dwBitsPerSec, uint32_t dwFlags, void** phEvent,
                       XNQOS** pxnqos);
uint32_t XNetQosRelease(XNQOS* pxnqos);                           /* @ 0x82481D30 */

/* ── Sockets ─────────────────────────────────────────────────────────────── */

/** sockaddr_in. Port and address are in network order. */
typedef struct SOCKADDR_IN {
    uint16_t sin_family;        /* +0x00  2 = AF_INET, the only one */
    uint16_t sin_port;          /* +0x02 */
    uint32_t sin_addr;          /* +0x04 */
    uint8_t  sin_zero[8];       /* +0x08 */
} SOCKADDR_IN;

/** The library's version and its description (0x190 bytes). */
typedef struct WSADATA {
    uint16_t wVersion;          /* +0x000  minor << 8 | major */
    uint16_t wHighVersion;      /* +0x002 */
    char szDescription[257];    /* +0x004 */
    char szSystemStatus[129];   /* +0x105 */
    uint16_t iMaxSockets;       /* +0x186 */
    uint16_t iMaxUdpDg;         /* +0x188 */
    char* lpVendorInfo;         /* +0x18C */
} WSADATA;

/* Winsock with the kind of caller in front, see xam/winsock.h. */
int NetDll_WSAStartup(int caller, int32_t version, WSADATA* data);  /* @ 0x82585F2C */
int NetDll_WSACleanup(int caller);  /* @ 0x82585F3C */
int32_t NetDll_socket(int caller, int32_t family, int32_t type, int32_t protocol);  /* @ 0x82585F4C */
int NetDll_closesocket(int caller, int32_t s);  /* @ 0x82585F5C */
int NetDll_ioctlsocket(int caller, int32_t s, int32_t command, uint32_t* argument);  /* @ 0x82585F6C */
int NetDll_setsockopt(int caller, int32_t s, int32_t level, int32_t name,
                      const void* value, int32_t length);  /* @ 0x82585F7C */
int NetDll_getsockname(int caller, int32_t s, SOCKADDR_IN* name, int32_t* length);  /* @ 0x82585F8C */
int NetDll_bind(int caller, int32_t s, const SOCKADDR_IN* name, int32_t length);  /* @ 0x82585F9C */
int NetDll_connect(int caller, int32_t s, const SOCKADDR_IN* name, int32_t length);  /* @ 0x82585FAC */
int NetDll_listen(int caller, int32_t s, int32_t backlog);  /* @ 0x82585FBC */
int32_t NetDll_accept(int caller, int32_t s, SOCKADDR_IN* address, int32_t* length);  /* @ 0x82585FCC */
int NetDll_recv(int caller, int32_t s, void* buffer, int32_t length, int32_t flags);  /* @ 0x82585FDC */
int NetDll_recvfrom(int caller, int32_t s, void* buffer, int32_t length, int32_t flags,
                    SOCKADDR_IN* from, int32_t* fromLength);  /* @ 0x82585FEC */
int NetDll_send(int caller, int32_t s, const void* buffer, int32_t length, int32_t flags);  /* @ 0x82585FFC */
int NetDll_sendto(int caller, int32_t s, const void* buffer, int32_t length,
                  int32_t flags, const SOCKADDR_IN* to, int32_t toLength);  /* @ 0x8258600C */
uint32_t NetDll_inet_addr(const char* text);                      /* @ 0x8258601C */
int32_t NetDll_WSAGetLastError(void);                             /* @ 0x8258602C */

#ifdef __cplusplus
}
#endif
