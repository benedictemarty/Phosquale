/* SPDX-License-Identifier: EUPL-1.2 */
/* Voir busnet.h. Transport POSIX du bus fidèle sur la boucle locale (répéteur).
 * Lectures non bloquantes (MSG_DONTWAIT), envois bloquants (MSG_NOSIGNAL). */
#define _GNU_SOURCE
#include "busnet.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#ifdef __EMSCRIPTEN__
/* Navigateur : pas de sockets POSIX. Transport neutralisé. */
busmaitre_t *busmaitre_ouvre(uint16_t port) { (void)port; return 0; }
uint16_t busmaitre_port(const busmaitre_t *m) { (void)m; return 0; }
void busmaitre_tourne(busmaitre_t *m) { (void)m; }
void busmaitre_ferme(busmaitre_t *m) { (void)m; }
busposte_t *busposte_ouvre(mc6854_t *a, const char *h, uint16_t p) { (void)a; (void)h; (void)p; return 0; }
void busposte_tourne(busposte_t *p) { (void)p; }
void busposte_ferme(busposte_t *p) { (void)p; }
#else

#define MAX_CONN 32
#define MSG_MAX (MC6854_TRAME_MAX + 2)         /* trame la plus longue (charge + FCS) */
#define TAMPON (2 + MSG_MAX)                   /* préfixe de longueur + trame */

struct conn {
    int fd;                                    /* -1 : libre */
    uint8_t buf[TAMPON];
    size_t n;
};

struct busmaitre {
    int ecoute;
    uint16_t port;
    struct conn conns[MAX_CONN];
};

struct busposte {
    int fd;
    mc6854_t *adlc;
    uint8_t rx[TAMPON];
    size_t rxn;
    int connecte;
};

static void non_bloquant(int fd) { int f = fcntl(fd, F_GETFL, 0); if (f >= 0) fcntl(fd, F_SETFL, f | O_NONBLOCK); }

static int envoie(int fd, const uint8_t *d, size_t n)
{
    size_t off = 0;
    while (off < n) {
        ssize_t w = send(fd, d + off, n - off, MSG_NOSIGNAL);
        if (w > 0) { off += (size_t)w; continue; }
        if (w < 0 && errno == EINTR) continue;
        return 0;
    }
    return 1;
}

/* Émet une trame préfixée de sa longueur (2 octets, poids fort d'abord). */
static int envoie_trame(int fd, const uint8_t *t, size_t n)
{
    if (n > MSG_MAX) return 1;                 /* trame aberrante ignorée */
    uint8_t pref[2] = { (uint8_t)(n >> 8), (uint8_t)(n & 0xFF) };
    return envoie(fd, pref, 2) && envoie(fd, t, n);
}

/* Combien d'octets consomme la prochaine trame complète dans buf[0..n-1] ?
 * Renvoie la taille totale (préfixe + trame) si complète, 0 si incomplète,
 * -1 si longueur aberrante. *deb / *len pointent la trame elle-même. */
static int prochaine(const uint8_t *buf, size_t n, size_t *total, size_t *len)
{
    if (n < 2) return 0;
    size_t l = (size_t)buf[0] << 8 | buf[1];
    if (l > MSG_MAX) return -1;
    if (n < 2 + l) return 0;
    *total = 2 + l;
    *len = l;
    return 1;
}

static int ecoute_locale(uint16_t port, uint16_t *choisi)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return -1;
    int on = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &on, sizeof on);
    struct sockaddr_in sa = {0};
    sa.sin_family = AF_INET;
    sa.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    sa.sin_port = htons(port);
    socklen_t sl = sizeof sa;
    if (bind(fd, (struct sockaddr *)&sa, sl) || listen(fd, 16) || getsockname(fd, (struct sockaddr *)&sa, &sl)) { close(fd); return -1; }
    *choisi = ntohs(sa.sin_port);
    return fd;
}

/* ---------- maître de bus (répéteur) ---------- */

busmaitre_t *busmaitre_ouvre(uint16_t port)
{
    busmaitre_t *m = calloc(1, sizeof *m);
    if (!m) return NULL;
    for (int i = 0; i < MAX_CONN; i++) m->conns[i].fd = -1;
    m->ecoute = ecoute_locale(port, &m->port);
    if (m->ecoute < 0) { free(m); return NULL; }
    non_bloquant(m->ecoute);
    return m;
}

uint16_t busmaitre_port(const busmaitre_t *m) { return m->port; }

static void conn_ferme(struct conn *c) { if (c->fd >= 0) close(c->fd); c->fd = -1; c->n = 0; }

/* Recopie une trame à toutes les stations sauf l'émettrice (médium partagé). */
static void repete(busmaitre_t *m, struct conn *src, const uint8_t *t, size_t len)
{
    for (int i = 0; i < MAX_CONN; i++) {
        struct conn *c = &m->conns[i];
        if (c->fd < 0 || c == src) continue;
        if (!envoie_trame(c->fd, t, len)) conn_ferme(c);
    }
}

static void conn_lit(busmaitre_t *m, struct conn *c)
{
    size_t espace = TAMPON - c->n;
    if (espace == 0) { conn_ferme(c); return; }
    ssize_t r = recv(c->fd, c->buf + c->n, espace, MSG_DONTWAIT);
    if (r == 0) { conn_ferme(c); return; }
    if (r < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) conn_ferme(c); return; }
    c->n += (size_t)r;
    size_t total, len;
    int s;
    while ((s = prochaine(c->buf, c->n, &total, &len)) == 1) {
        repete(m, c, c->buf + 2, len);
        memmove(c->buf, c->buf + total, c->n - total);
        c->n -= total;
    }
    if (s < 0) conn_ferme(c);
}

void busmaitre_tourne(busmaitre_t *m)
{
    for (;;) {
        int fd = accept(m->ecoute, NULL, NULL);
        if (fd < 0) break;
        int libre = -1;
        for (int i = 0; i < MAX_CONN; i++) if (m->conns[i].fd < 0) { libre = i; break; }
        if (libre < 0) { close(fd); continue; }
        m->conns[libre].fd = fd;
        m->conns[libre].n = 0;
    }
    for (int i = 0; i < MAX_CONN; i++) if (m->conns[i].fd >= 0) conn_lit(m, &m->conns[i]);
}

void busmaitre_ferme(busmaitre_t *m)
{
    if (!m) return;
    for (int i = 0; i < MAX_CONN; i++) conn_ferme(&m->conns[i]);
    if (m->ecoute >= 0) close(m->ecoute);
    free(m);
}

/* ---------- poste de bus ---------- */

/* Rappel d'émission du MC6854 : la trame part sur la socket. */
static void busposte_emet(void *ctx, const uint8_t *t, size_t n)
{
    busposte_t *p = ctx;
    if (!envoie_trame(p->fd, t, n)) p->connecte = 0;
}

busposte_t *busposte_ouvre(mc6854_t *adlc, const char *hote, uint16_t port)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return NULL;
    struct sockaddr_in sa = {0};
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    if (inet_pton(AF_INET, hote ? hote : "127.0.0.1", &sa.sin_addr) != 1) { close(fd); return NULL; }
    if (connect(fd, (struct sockaddr *)&sa, sizeof sa)) { close(fd); return NULL; }
    busposte_t *p = calloc(1, sizeof *p);
    if (!p) { close(fd); return NULL; }
    p->fd = fd;
    p->adlc = adlc;
    p->connecte = 1;
    mc6854_rappel_emission(adlc, busposte_emet, p);
    return p;
}

void busposte_tourne(busposte_t *p)
{
    size_t espace = TAMPON - p->rxn;
    if (!espace) { p->rxn = 0; return; }
    ssize_t r = recv(p->fd, p->rx + p->rxn, espace, MSG_DONTWAIT);
    if (r == 0) { p->connecte = 0; return; }
    if (r < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) p->connecte = 0; return; }
    p->rxn += (size_t)r;
    size_t total, len;
    int s;
    while ((s = prochaine(p->rx, p->rxn, &total, &len)) == 1) {
        mc6854_recoit(p->adlc, p->rx + 2, len);
        memmove(p->rx, p->rx + total, p->rxn - total);
        p->rxn -= total;
    }
    if (s < 0) p->rxn = 0;
}

void busposte_ferme(busposte_t *p)
{
    if (!p) return;
    if (p->fd >= 0) close(p->fd);
    free(p);
}
#endif  /* __EMSCRIPTEN__ */
