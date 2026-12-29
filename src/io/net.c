/* SPDX-License-Identifier: EUPL-1.2 */
#include "net.h"
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#define MSG_NOSIGNAL 0
#define SOCK_CLOEXEC 0
void net_close(int fd) { closesocket((SOCKET)fd); }
static bool again(void) { int e = WSAGetLastError(); return e == WSAEWOULDBLOCK || e == WSAEINTR; }
static bool no_wait(int fd) { u_long on = 1; return !ioctlsocket((SOCKET)fd, FIONBIO, &on); }
bool net_ready(void) { static int ready = -1; WSADATA w; if (ready < 0) ready = !WSAStartup(MAKEWORD(2, 2), &w); return ready; }
#else
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
void net_close(int fd) { close(fd); }
static bool again(void) { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
static bool no_wait(int fd) { return !fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK); }
bool net_ready(void) { return true; }
#endif

enum { TIMEOUT = 15 };

int net_connect(const char *host, const char *port, bool *resolved)
{
    struct addrinfo hints = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM}, *list = NULL;
    int fd = -1;
    bool found = !getaddrinfo(host, port, &hints, &list);
    if (resolved) *resolved = found;
    if (!found) return -1;
    for (struct addrinfo *a = list; a && fd < 0; a = a->ai_next) {
        int now = 1;
        fd = (int)socket(a->ai_family, a->ai_socktype | SOCK_CLOEXEC, a->ai_protocol);
        if (fd < 0) continue;
#ifndef _WIN32                             /* Windows garde son propre délai de connexion */
        struct timeval t = {TIMEOUT, 0};
        setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &t, sizeof t);
#endif
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const char *)&now, sizeof now);          /* à 75 bauds, ne pas attendre pour grouper */
        if (connect(fd, a->ai_addr, a->ai_addrlen) || !no_wait(fd)) { net_close(fd); fd = -1; }
    }
    freeaddrinfo(list);
    return fd;
}

int net_recv(int fd, void *d, size_t n)
{
    int k = (int)recv(fd, d, n, 0);
    return k >= 0 ? k : again() ? NET_WAIT : NET_ERROR;
}

int net_send(int fd, const void *d, size_t n)
{
    int k = (int)send(fd, d, n, MSG_NOSIGNAL);
    return k >= 0 ? k : again() ? NET_WAIT : NET_ERROR;
}
