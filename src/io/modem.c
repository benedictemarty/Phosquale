/* SPDX-License-Identifier: EUPL-1.2 */
/* V23, côté terminal : 75 bauds à l'émission, 1 200 à la réception ; 7 bits et parité paire sur la ligne, comme le Minitel.
 * La recherche du nom et la connexion se font dans un fil à part, qui rend la prise réseau par une paire de prises. */
#include "modem.h"
#include <errno.h>
#include <netdb.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

enum { CPU = 875000, TICK = 875, CARRIER_LEAD = CPU / 2, TIMEOUT = 15 };

struct modem {
    char host[256], port[8];
    line_t state;
    bool taken;
    int fd, job;                           /* -1 : aucune ; job : réponse du fil d'appel */
    uint32_t wait;                         /* cycles avant la prochaine visite du réseau */
    uint32_t lead;                         /* porteuse seule, avant le premier caractère */
    uint16_t rx, tx;                       /* trame en cours, bit suivant en bas */
    int rx_n, tx_n;
    int64_t rx_left, tx_left;              /* cycles x bauds */
    uint8_t iac;                           /* négociation Telnet : octets encore à écarter */
    bool pending; uint8_t next;            /* caractère lu, à envoyer à l'ACIA */
};

/* ---------- appel ---------- */

typedef struct { int reply; char host[256], port[8]; } call_t;

static void *call(void *arg)
{
    call_t *c = arg;
    struct addrinfo hints = {.ai_family = AF_UNSPEC, .ai_socktype = SOCK_STREAM}, *list = NULL;
    int fd = -1;
    if (!getaddrinfo(c->host, c->port, &hints, &list))
        for (struct addrinfo *a = list; a && fd < 0; a = a->ai_next) {
            struct timeval t = {TIMEOUT, 0};
            int now = 1;
            fd = socket(a->ai_family, a->ai_socktype | SOCK_CLOEXEC, a->ai_protocol);
            if (fd < 0) continue;
            setsockopt(fd, SOL_SOCKET, SO_SNDTIMEO, &t, sizeof t);
            setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &now, sizeof now);      /* à 75 bauds, ne pas attendre pour grouper */
            if (connect(fd, a->ai_addr, a->ai_addrlen)) { close(fd); fd = -1; }
        }
    if (list) freeaddrinfo(list);
    if (send(c->reply, &fd, sizeof fd, MSG_NOSIGNAL) != sizeof fd && fd >= 0) close(fd);
    close(c->reply);
    free(c);
    return NULL;
}

static void dial(modem_t *m)
{
    int pair[2];
    pthread_t thread;
    call_t *c = calloc(1, sizeof *c);
    m->state = LINE_FAILED;
    if (!c || socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, pair)) { free(c); return; }
    memcpy(c->host, m->host, sizeof c->host);
    memcpy(c->port, m->port, sizeof c->port);
    c->reply = pair[1];
    if (pthread_create(&thread, NULL, call, c)) { close(pair[0]); close(pair[1]); free(c); return; }
    pthread_detach(thread);
    m->job = pair[0];
    m->state = LINE_CALLING;
}

static void drop(modem_t *m, line_t why)
{
    if (m->fd >= 0) close(m->fd);
    if (m->job >= 0) close(m->job);        /* le fil verra sa réponse refusée et fermera sa prise */
    m->fd = m->job = -1;
    m->state = why;
    m->pending = false;
    m->rx_n = m->tx_n = m->iac = 0;
}

static bool again(void) { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }

static void network(modem_t *m)            /* un millième de seconde s'est écoulé */
{
    if (m->state == LINE_CALLING) {
        int fd;
        ssize_t n = recv(m->job, &fd, sizeof fd, MSG_DONTWAIT);
        if (n < 0 && again()) return;
        close(m->job);
        m->job = -1;
        if (n != sizeof fd || fd < 0) { m->state = LINE_FAILED; return; }
        m->fd = fd;
        m->state = LINE_OPEN;
        m->lead = CARRIER_LEAD;
    }
    while (m->state == LINE_OPEN && !m->pending && !m->lead) {
        uint8_t v;
        ssize_t n = recv(m->fd, &v, 1, MSG_DONTWAIT);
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
    if (m->state == LINE_OPEN && send(m->fd, &v, 1, MSG_NOSIGNAL | MSG_DONTWAIT) < 0 && !again()) drop(m, LINE_LOST);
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
    m->fd = m->job = -1;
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
