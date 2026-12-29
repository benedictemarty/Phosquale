/* SPDX-License-Identifier: EUPL-1.2 */
/* V23, côté terminal : 75 bauds à l'émission, 1 200 à la réception ; 7 bits et parité paire sur la ligne, comme le Minitel.
 * La recherche du nom et la connexion se font dans un fil à part ; « state » dit lequel des deux, fil ou émulateur, libère l'appel. */
#include "modem.h"
#include <errno.h>
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#define MSG_NOSIGNAL 0
#define SOCK_CLOEXEC 0
static void hang(int fd) { closesocket((SOCKET)fd); }
static bool again(void) { int e = WSAGetLastError(); return e == WSAEWOULDBLOCK || e == WSAEINTR; }
static bool no_wait(int fd) { u_long on = 1; return !ioctlsocket((SOCKET)fd, FIONBIO, &on); }
static bool network_ready(void) { static int ready = -1; WSADATA w; if (ready < 0) ready = !WSAStartup(MAKEWORD(2, 2), &w); return ready; }
#else
#include <fcntl.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>
static void hang(int fd) { close(fd); }
static bool again(void) { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
static bool no_wait(int fd) { return !fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK); }
static bool network_ready(void) { return true; }
#endif

enum { CPU = 875000, TICK = 875, CARRIER_LEAD = CPU / 2, TIMEOUT = 15 };

enum { CALL_RUNS, CALL_DONE, CALL_LEFT };  /* en cours, réponse prête, abandonné */
typedef struct { atomic_int state; int fd; char host[256], port[8]; } call_t;

struct modem {
    char host[256], port[8];
    line_t state;
    bool taken;
    int fd;                                /* -1 : aucune */
    call_t *job;                           /* appel en cours */
    uint32_t wait;                         /* cycles avant la prochaine visite du réseau */
    uint32_t lead;                         /* porteuse seule, avant le premier caractère */
    uint16_t rx, tx;                       /* trame en cours, bit suivant en bas */
    int rx_n, tx_n;
    int64_t rx_left, tx_left;              /* cycles x bauds */
    uint8_t iac;                           /* négociation Telnet : octets encore à écarter */
    bool pending; uint8_t next;            /* caractère lu, à envoyer à l'ACIA */
};

/* ---------- appel ---------- */

static void *call(void *arg)
{
    call_t *c = arg;
    struct addrinfo hints = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM}, *list = NULL;
    int fd = -1;
    if (!getaddrinfo(c->host, c->port, &hints, &list))
        for (struct addrinfo *a = list; a && fd < 0; a = a->ai_next) {
            int now = 1;
            fd = (int)socket(a->ai_family, a->ai_socktype | SOCK_CLOEXEC, a->ai_protocol);
            if (fd < 0) continue;
#ifndef _WIN32                             /* Windows garde son propre délai de connexion */
            struct timeval t = {TIMEOUT, 0};
            setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &t, sizeof t);
#endif
            setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, (const char *)&now, sizeof now);      /* à 75 bauds, ne pas attendre pour grouper */
            if (connect(fd, a->ai_addr, a->ai_addrlen) || !no_wait(fd)) { hang(fd); fd = -1; }
        }
    if (list) freeaddrinfo(list);
    c->fd = fd;
    if (atomic_exchange(&c->state, CALL_DONE) == CALL_LEFT) {
        if (fd >= 0) hang(fd);
        free(c);
    }
    return NULL;
}

static void dial(modem_t *m)
{
    pthread_t thread;
    call_t *c = calloc(1, sizeof *c);
    m->state = LINE_FAILED;
    if (!c || !network_ready()) { free(c); return; }
    memcpy(c->host, m->host, sizeof c->host);
    memcpy(c->port, m->port, sizeof c->port);
    atomic_init(&c->state, CALL_RUNS);
    c->fd = -1;
    if (pthread_create(&thread, NULL, call, c)) { free(c); return; }
    pthread_detach(thread);
    m->job = c;
    m->state = LINE_CALLING;
}

static void drop(modem_t *m, line_t why)
{
    if (m->fd >= 0) hang(m->fd);
    if (m->job && atomic_exchange(&m->job->state, CALL_LEFT) == CALL_DONE) {               /* sinon le fil fera ce ménage */
        if (m->job->fd >= 0) hang(m->job->fd);
        free(m->job);
    }
    m->fd = -1;
    m->job = NULL;
    m->state = why;
    m->pending = false;
    m->rx_n = m->tx_n = m->iac = 0;
}

static void network(modem_t *m)            /* un millième de seconde s'est écoulé */
{
    if (m->state == LINE_CALLING) {
        if (atomic_load(&m->job->state) != CALL_DONE) return;
        m->fd = m->job->fd;
        free(m->job);
        m->job = NULL;
        if (m->fd < 0) { m->state = LINE_FAILED; return; }
        m->state = LINE_OPEN;
        m->lead = CARRIER_LEAD;
    }
    while (m->state == LINE_OPEN && !m->pending && !m->lead) {
        uint8_t v;
        long n = (long)recv(m->fd, (char *)&v, 1, 0);
        if (n < 0 && again()) return;
        if (n <= 0) { if (!m->rx_n) drop(m, LINE_LOST); return; }            /* le dernier caractère finit d'abord */
        /* Telnet : FF FB à FE puis une option, ou FF et une commande. FF suivi d'autre chose est un DEL avec parité */
        if (m->iac == 1) { m->iac = 0; continue; }
        if (m->iac == 2) {
            m->iac = v >= 0xFB && v <= 0xFE;
            if (v >= 0xF0) continue;
        }
        if (v == 0xFF) { m->iac = 2; continue; }
        m->next = v & 0x7F;
        m->pending = true;
    }
}

/* ---------- bits ---------- */

static uint16_t frame(uint8_t v)           /* départ, 7 bits, parité paire, arrêt */
{
    int ones = 0;
    for (int i = 0; i < 7; i++) ones += v >> i & 1;
    return (uint16_t)(1 << 9 | (ones & 1) << 8 | v << 1);
}

static void sent(modem_t *m, uint8_t v)
{
    if (m->state == LINE_OPEN && send(m->fd, (const char *)&v, 1, MSG_NOSIGNAL) < 0 && !again()) drop(m, LINE_LOST);
}

static void transmit(modem_t *m, uint32_t cycles, bool txd)
{
    if (!m->tx_n) {
        if (txd) return;
        m->tx_n = 1;
        m->tx = 0;
        m->tx_left = CPU / 2;              /* milieu du bit de départ */
    }
    m->tx_left -= (int64_t)cycles * 75;
    if (m->tx_left > 0) return;
    m->tx_left += CPU;
    if (m->tx_n == 1 && txd) { m->tx_n = 0; return; }        /* parasite */
    m->tx |= (uint16_t)(txd << (m->tx_n - 1));
    if (++m->tx_n <= 10) return;
    m->tx_n = 0;
    if (txd) sent(m, m->tx >> 1 & 0x7F);
}

void modem_run(modem_t *m, uint32_t cycles, bool taken, bool txd, bool sending, bool *rxd, bool *carrier)
{
    *rxd = true;
    *carrier = false;
    if (taken != m->taken) {
        m->taken = taken;
        if (taken) dial(m); else drop(m, LINE_IDLE);
    }
    if (m->state != LINE_CALLING && m->state != LINE_OPEN) return;
    m->wait += cycles;
    if (m->wait >= TICK) { m->wait = 0; network(m); }
    if (m->state != LINE_OPEN) return;
    *carrier = true;
    m->lead -= m->lead < cycles ? m->lead : cycles;
    if (!m->rx_n && m->pending) {
        m->rx = frame(m->next);
        m->rx_n = 10;
        m->rx_left = CPU;
        m->pending = false;
    }
    if (m->rx_n) {
        *rxd = m->rx & 1;
        m->rx_left -= (int64_t)cycles * 1200;
        if (m->rx_left <= 0) { m->rx_left += CPU; m->rx >>= 1; m->rx_n--; }
    }
    if (sending) transmit(m, cycles, txd);
    else m->tx_n = 0;
}

/* ---------- mise en place ---------- */

static bool split(const char *s, char host[256], char port[8])
{
    const char *p = strrchr(s, ':');
    size_t n = p ? (size_t)(p - s) : 0;
    if (!n || n > 255 || strspn(p + 1, "0123456789") != strlen(p + 1) || strlen(p + 1) < 1 || strlen(p + 1) > 5) return false;
    int v = atoi(p + 1);
    if (v < 1 || v > 65535) return false;
    bool six = *s == '[';
    if (six) { if (n < 3 || s[n - 1] != ']') return false; s++; n -= 2; }
    for (size_t i = 0; i < n; i++) if ((unsigned char)s[i] <= ' ' || (s[i] == ':' && !six)) return false;
    memcpy(host, s, n);
    host[n] = 0;
    strcpy(port, p + 1);
    return true;
}

bool modem_address(const char *s) { char h[256], p[8]; return split(s, h, p); }

modem_t *modem_open(const char *address)
{
    modem_t *m = calloc(1, sizeof *m);
    if (!m) return NULL;
    m->fd = -1;
    if (split(address, m->host, m->port)) return m;
    free(m);
    return NULL;
}

void modem_hangup(modem_t *m) { drop(m, LINE_LOST); m->taken = true; }
line_t modem_state(const modem_t *m) { return m->state; }

void modem_close(modem_t *m)
{
    if (!m) return;
    drop(m, LINE_IDLE);
    free(m);
}
