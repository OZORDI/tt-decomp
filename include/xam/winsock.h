/**
 * winsock.h - the console's socket library
 * Rockstar Presents Table Tennis (Xbox 360)
 *
 * The Winsock functions, with an "x" in front because the host has functions
 * of the same names. They pass their arguments to the kernel together with the
 * kind of caller: 1 for a game.
 */

#pragma once

#include "xam/network.h"

#ifdef __cplusplus
extern "C" {
#endif

/* All return -1 on failure, except xWSAStartup, which returns an error. */
int xWSAStartup(int32_t version, WSADATA* data);                                                /* @ 0x82481AF8 */
int xWSACleanup(void);                                                                          /* @ 0x82481B08 */
int32_t xsocket(int32_t family, int32_t type, int32_t protocol);                                /* @ 0x82481B10 */
int xclosesocket(int32_t s);                                                                    /* @ 0x82481B28 */
int xioctlsocket(int32_t s, int32_t command, uint32_t* argument);                               /* @ 0x82481B38 */
int xsetsockopt(int32_t s, int32_t level, int32_t name, const void* value, int32_t length);     /* @ 0x82481B50 */
int xgetsockname(int32_t s, SOCKADDR_IN* name, int32_t* length);                                /* @ 0x82481B70 */
int xbind(int32_t s, const SOCKADDR_IN* name, int32_t length);                                  /* @ 0x82481B88 */
int xconnect(int32_t s, const SOCKADDR_IN* name, int32_t length);                               /* @ 0x82481BA0 */
int xlisten(int32_t s, int32_t backlog);                                                        /* @ 0x82481BB8 */
int32_t xaccept(int32_t s, SOCKADDR_IN* address, int32_t* length);                              /* @ 0x82481BC8 */
int xrecv(int32_t s, void* buffer, int32_t length, int32_t flags);                              /* @ 0x82481BE0 */
int xrecvfrom(int32_t s, void* buffer, int32_t length, int32_t flags, SOCKADDR_IN* from,
              int32_t* fromLength);                                                             /* @ 0x82481BF8 */
int xsend(int32_t s, const void* buffer, int32_t length, int32_t flags);                        /* @ 0x82481C18 */
int xsendto(int32_t s, const void* buffer, int32_t length, int32_t flags, const SOCKADDR_IN* to,
            int32_t toLength);                                                                  /* @ 0x82481C30 */
uint32_t xinet_addr(const char* text);                                                          /* @ 0x82481C50 */
int32_t xWSAGetLastError(void);                                                                 /* @ 0x82481C58 */

/** htons: does nothing on the console, whose own order is the network's. */
static inline uint16_t xhtons(uint16_t value)
{
    union { uint8_t bytes[2]; uint16_t value; } order;
    order.bytes[0] = (uint8_t)(value >> 8);
    order.bytes[1] = (uint8_t)value;
    return order.value;
}

#ifdef __cplusplus
}
#endif
