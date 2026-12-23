/**
 * winsock.c - the console's socket library
 * Rockstar Presents Table Tennis (Xbox 360)
 */

#include "xam/winsock.h"

enum { kGame = 1 };     /* the kind of caller */

/** WSAStartup @ 0x82481AF8 | size: 0xC */
int xWSAStartup(int32_t version, WSADATA* data)
{
    return NetDll_WSAStartup(kGame, version, data);
}

/** WSACleanup @ 0x82481B08 | size: 0x8 */
int xWSACleanup(void)
{
    return NetDll_WSACleanup(kGame);
}

/** socket @ 0x82481B10 | size: 0x14 */
int32_t xsocket(int32_t family, int32_t type, int32_t protocol)
{
    return NetDll_socket(kGame, family, type, protocol);
}

/** closesocket @ 0x82481B28 | size: 0xC */
int xclosesocket(int32_t s)
{
    return NetDll_closesocket(kGame, s);
}

/** ioctlsocket @ 0x82481B38 | size: 0x14 */
int xioctlsocket(int32_t s, int32_t command, uint32_t* argument)
{
    return NetDll_ioctlsocket(kGame, s, command, argument);
}

/** setsockopt @ 0x82481B50 | size: 0x1C */
int xsetsockopt(int32_t s, int32_t level, int32_t name, const void* value, int32_t length)
{
    return NetDll_setsockopt(kGame, s, level, name, value, length);
}

/** getsockname @ 0x82481B70 | size: 0x14 */
int xgetsockname(int32_t s, SOCKADDR_IN* name, int32_t* length)
{
    return NetDll_getsockname(kGame, s, name, length);
}

/** bind @ 0x82481B88 | size: 0x14 */
int xbind(int32_t s, const SOCKADDR_IN* name, int32_t length)
{
    return NetDll_bind(kGame, s, name, length);
}

/** connect @ 0x82481BA0 | size: 0x14 */
int xconnect(int32_t s, const SOCKADDR_IN* name, int32_t length)
{
    return NetDll_connect(kGame, s, name, length);
}

/** listen @ 0x82481BB8 | size: 0x10 */
int xlisten(int32_t s, int32_t backlog)
{
    return NetDll_listen(kGame, s, backlog);
}

/** accept @ 0x82481BC8 | size: 0x14 */
int32_t xaccept(int32_t s, SOCKADDR_IN* address, int32_t* length)
{
    return NetDll_accept(kGame, s, address, length);
}

/** recv @ 0x82481BE0 | size: 0x18 */
int xrecv(int32_t s, void* buffer, int32_t length, int32_t flags)
{
    return NetDll_recv(kGame, s, buffer, length, flags);
}

/** recvfrom @ 0x82481BF8 | size: 0x20 */
int xrecvfrom(int32_t s, void* buffer, int32_t length, int32_t flags, SOCKADDR_IN* from,
              int32_t* fromLength)
{
    return NetDll_recvfrom(kGame, s, buffer, length, flags, from, fromLength);
}

/** send @ 0x82481C18 | size: 0x18 */
int xsend(int32_t s, const void* buffer, int32_t length, int32_t flags)
{
    return NetDll_send(kGame, s, buffer, length, flags);
}

/** sendto @ 0x82481C30 | size: 0x20 */
int xsendto(int32_t s, const void* buffer, int32_t length, int32_t flags, const SOCKADDR_IN* to,
            int32_t toLength)
{
    return NetDll_sendto(kGame, s, buffer, length, flags, to, toLength);
}

/** inet_addr @ 0x82481C50 | size: 0x4 */
uint32_t xinet_addr(const char* text)
{
    return NetDll_inet_addr(text);
}

/** WSAGetLastError @ 0x82481C58 | size: 0x4 */
int32_t xWSAGetLastError(void)
{
    return NetDll_WSAGetLastError();
}
