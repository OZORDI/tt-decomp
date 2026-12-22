/**
 * network.h - Xbox 360 network imports, implemented for the host
 * Rockstar Presents Table Tennis
 *
 * The NetDll functions are the imports. They take the caller's identity first;
 * the game always passes 1. The XNet functions are the game's own wrappers,
 * without that parameter. There is no Xbox Live on the host: sockets work,
 * everything that needs the service fails.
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
#define WSAEINVAL                    10022
#define WSAEWOULDBLOCK               10035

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

/** Results of a quality of service query, followed by one record per host. */
typedef struct _XNQOS {
    uint32_t cxnqos;
    uint32_t cxnqosPending;
} XNQOS;

/** What XNetGetTitleXnAddr returns when the console has no address. */
#define XNET_GET_XNADDR_NONE         1

/* ── XNet ────────────────────────────────────────────────────────────────── */

int NetDll_XNetStartup(int caller, void* params);                 /* @ 0x8258603C */
uint32_t XNetStartup(void* params);                               /* @ 0x82481C60 */
uint32_t XNetCleanup(void);                                       /* @ 0x82481C70 */

/** Reports that there is no address and clears *pAddr. @ 0x82481D40 */
uint32_t XNetGetTitleXnAddr(XNADDR* pAddr);
/* These two fail: there is no session to translate addresses for. */
uint32_t XNetXnAddrToInAddr(const XNADDR* pxna, const XNKID* pxnkid,
                            uint32_t* pina);                      /* @ 0x82481C78 */
uint32_t XNetInAddrToXnAddr(uint32_t ina, XNADDR* pxna, XNKID* pxnkid);   /* @ 0x82481C90 */

/* Not implemented: both fail. */
uint32_t XNetQosListen(const XNKID* pxnkid, const uint8_t* pb, uint32_t cb,
                       uint32_t dwBitsPerSec, uint32_t dwFlags);  /* @ 0x82481CA8 */
/** The first three arrays hold pointers on the console. @ 0x82481CC8 */
uint32_t XNetQosLookup(uint32_t cxna, const XNADDR* axna, const XNKID* axnkid,
                       const XNKEY* axnkey, uint32_t cina, const uint32_t* aina,
                       const uint32_t* ainaService, uint32_t cProbes,
                       uint32_t dwBitsPerSec, uint32_t dwFlags, void** phEvent,
                       XNQOS** pxnqos);
uint32_t XNetQosRelease(XNQOS* pxnqos);                           /* @ 0x82481D30 */

/* ── Sockets ─────────────────────────────────────────────────────────────── */

/**
 * The import takes the caller first, like the others. This keeps the two
 * parameters that main.c passes. @ 0x82585F2C
 */
int NetDll_WSAStartup(int version, void* wsaData);
int NetDll_WSACleanup(int caller);                                /* @ 0x82585F3C */

/* Addresses are in the console's 16-byte layout: family, then port and IPv4
 * address in network order. */
int NetDll_sendto(int caller, int32_t s, const void* buf, int32_t len, int32_t flags,
                  const void* to, int32_t tolen);                 /* @ 0x8258600C */
int NetDll_recvfrom(int caller, int32_t s, void* buf, int32_t len, int32_t flags,
                    void* from, int32_t* fromlen);                /* @ 0x82585FEC */
/** On the console the text is the only parameter. @ 0x8258601C */
int32_t NetDll_inet_addr(int caller, const char* cp);
int32_t NetDll_WSAGetLastError(void);                             /* @ 0x8258602C */

#ifdef __cplusplus
}
#endif
