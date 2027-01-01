/* SPDX-License-Identifier: EUPL-1.2 */
#include "net.h"
#ifdef __EMSCRIPTEN__
/* Dans un navigateur, pas de TCP. Une « connexion » vers le site de la page, et lui seul, comprend une chose : GET chemin, avec ou sans Range,
 * qu'elle confie à fetch. Assez pour N: ; tout autre serveur est refusé. */
#include <emscripten.h>
#include <string.h>
EM_JS(int, js_ouvre, (const char *hote), {
    const h = UTF8ToString(hote).toLowerCase();              /* le catalogue, adresse par défaut de NET, est demandé au site de la page : il en est l'hôte, ou le relaie (tools/serveur.py) */
    if (h !== location.hostname.toLowerCase() && h !== "prophet.3617.fr") return -1;
    const l = Module.lignes || (Module.lignes = []);
    let i = l.findIndex(x => !x);
    if (i < 0) i = l.length;
    l[i] = { q: "", r: [], suite: Promise.resolve() };
    return i;
});
EM_JS(void, js_ferme, (int i), { Module.lignes[i] = null; });
EM_JS(int, js_envoie, (int i, const void *d, int n), {
    const c = Module.lignes[i];
    c.q += String.fromCharCode(...HEAPU8.subarray(d, d + n));
    for (let f; (f = c.q.indexOf("\r\n\r\n")) >= 0; c.q = c.q.slice(f + 4)) {
        const l = c.q.slice(0, f).split("\r\n"), g = l[0].split(" "), p = l.find(x => x.startsWith("Range: bytes="));
        const juste = g.length === 3 && g[0] === "GET" && g[1][0] === "/" && new URL(g[1], location.origin).origin === location.origin;
        c.suite = c.suite.then(async () => {
            let tete = "HTTP/1.1 400 Bad Request", corps = new Uint8Array(0);
            if (juste) try {
                const r = await fetch(g[1], { headers: p ? { Range: p.slice(7) } : {}, credentials: "omit", redirect: "error", cache: "no-store" });
                tete = "HTTP/1.1 " + r.status + " X";
                corps = new Uint8Array(await r.arrayBuffer());
            } catch (e) { tete = "HTTP/1.1 502 X"; }
            c.r.push(...new TextEncoder().encode(tete + "\r\nContent-Length: " + corps.length + "\r\n\r\n"));
            for (const o of corps.subarray(0, 1 << 20)) c.r.push(o);
        });
    }
    if (c.q.length > 4096) c.q = "";
    return n;
});
EM_JS(int, js_recoit, (int i, void *d, int n), {
    const c = Module.lignes[i], b = c.r.splice(0, n);
    HEAPU8.set(b, d);
    return b.length || -1;
});
bool net_ready(void) { return false; }      /* pas de fil : js_ouvre n'attend pas, l'appel se fait dans le tour même */
int net_connect(const char *host, const char *port, bool *resolved) { (void)port; int i = js_ouvre(host); if (resolved) *resolved = i >= 0; return i; }
void net_close(int fd) { js_ferme(fd); }
int net_recv(int fd, void *d, size_t n) { return js_recoit(fd, d, (int)n); }
int net_send(int fd, const void *d, size_t n) { return js_envoie(fd, d, (int)n); }
int net_listen(const char *port) { (void)port; return -1; }       /* un navigateur ne peut pas écouter */
int net_accept(int fd) { (void)fd; return NET_ERROR; }
#else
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

int net_listen(const char *port)           /* liée à la boucle locale : l'émulateur ne s'ouvre pas au réseau */
{
    struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM, .ai_flags = AI_NUMERICHOST}, *list = NULL;
    int fd = -1, on = 1;
    if (getaddrinfo("127.0.0.1", port, &hints, &list)) return -1;
    for (struct addrinfo *a = list; a && fd < 0; a = a->ai_next) {
        fd = (int)socket(a->ai_family, a->ai_socktype | SOCK_CLOEXEC, a->ai_protocol);
        if (fd < 0) continue;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, (const char *)&on, sizeof on);
        if (bind(fd, a->ai_addr, a->ai_addrlen) || listen(fd, 1) || !no_wait(fd)) { net_close(fd); fd = -1; }
    }
    freeaddrinfo(list);
    return fd;
}

int net_accept(int fd)
{
    int now = 1, c = (int)accept(fd, NULL, NULL);
    if (c < 0) return again() ? NET_WAIT : NET_ERROR;
    no_wait(c);
    setsockopt(c, IPPROTO_TCP, TCP_NODELAY, (const char *)&now, sizeof now);
    return c;
}
#endif
