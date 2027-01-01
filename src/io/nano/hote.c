/* SPDX-License-Identifier: EUPL-1.2 */
/* Voir hote.h. Transport POSIX sur la boucle locale. Lectures non bloquantes (MSG_DONTWAIT) ;
 * envois bloquants (petites trames sur la boucle locale). SIGPIPE ignoré via MSG_NOSIGNAL. */
#define _GNU_SOURCE
#include "hote.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

#ifdef __EMSCRIPTEN__
/* Navigateur : pas de sockets POSIX bruts (comme net.c). Le transport est neutralisé. */
maitre_t *maitre_ouvre(uint16_t port) { (void)port; return 0; }
uint16_t maitre_port(const maitre_t *m) { (void)m; return 0; }
void maitre_tourne(maitre_t *m) { (void)m; }
void maitre_ferme(maitre_t *m) { (void)m; }
poste_t *poste_ouvre(nano_t *n, const char *h, uint16_t p, uint8_t num) { (void)n; (void)h; (void)p; (void)num; return 0; }
void poste_tourne(poste_t *p) { (void)p; }
bool poste_connecte(const poste_t *p) { (void)p; return false; }
void poste_ferme(poste_t *p) { (void)p; }
#else

#define MAX_CONN 32

struct conn {
    int fd;                                /* -1 : libre */
    uint8_t num;                           /* 0 : pas encore annoncé (BONJOUR) */
    uint8_t buf[TRAME_MAX];
    size_t n;
};

struct maitre {
    int ecoute;                            /* socket d'écoute, non bloquante */
    uint16_t port;
    struct conn conns[MAX_CONN];
};

struct poste {
    int fd;
    nano_t *nano;
    uint8_t num;
    uint8_t tx[TRAME_MAX]; size_t txn;     /* trames écrites par le Squale (file d'émission du coupleur) */
    uint8_t rx[TRAME_MAX]; size_t rxn;     /* octets venus du maître */
    bool connecte;
};

static void non_bloquant(int fd) { int f = fcntl(fd, F_GETFL, 0); if (f >= 0) fcntl(fd, F_SETFL, f | O_NONBLOCK); }

static bool envoie(int fd, const uint8_t *d, size_t n)
{
    size_t off = 0;
    while (off < n) {
        ssize_t w = send(fd, d + off, n - off, MSG_NOSIGNAL);
        if (w > 0) { off += (size_t)w; continue; }
        if (w < 0 && errno == EINTR) continue;
        return false;
    }
    return true;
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

/* ---------- maître ---------- */

maitre_t *maitre_ouvre(uint16_t port)
{
    maitre_t *m = calloc(1, sizeof *m);
    if (!m) return NULL;
    for (int i = 0; i < MAX_CONN; i++) m->conns[i].fd = -1;
    m->ecoute = ecoute_locale(port, &m->port);
    if (m->ecoute < 0) { free(m); return NULL; }
    non_bloquant(m->ecoute);
    return m;
}

uint16_t maitre_port(const maitre_t *m) { return m->port; }

static void conn_ferme(struct conn *c) { if (c->fd >= 0) close(c->fd); c->fd = -1; c->num = 0; c->n = 0; }

static void relaie(maitre_t *m, struct conn *src, const uint8_t *t, size_t total)
{
    if (trame_type(t) == T_BONJOUR) {
        if (trame_long(t) >= 1) { uint8_t num = trame_charge(t)[0]; if (num >= 1 && num <= NANO_POSTE_MAX) src->num = num; }
        return;
    }
    uint8_t out[TRAME_MAX];
    memcpy(out, t, total);
    out[1] = src->num;                     /* le maître fait autorité sur src */
    uint8_t dst = trame_dst(t);
    for (int i = 0; i < MAX_CONN; i++) {
        struct conn *c = &m->conns[i];
        if (c->fd < 0 || c->num == 0 || c == src) continue;
        if (dst == NANO_DIFFUSION || c->num == dst)
            if (!envoie(c->fd, out, total)) conn_ferme(c);
    }
}

static void conn_lit(maitre_t *m, struct conn *c)
{
    size_t espace = TRAME_MAX - c->n;
    if (espace == 0) { conn_ferme(c); return; }            /* trame plus grande que le maximum : on coupe */
    ssize_t r = recv(c->fd, c->buf + c->n, espace, MSG_DONTWAIT);
    if (r == 0) { conn_ferme(c); return; }
    if (r < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) conn_ferme(c); return; }
    c->n += (size_t)r;
    size_t total;
    int s;
    while ((s = trame_complete(c->buf, c->n, &total)) == 1) {
        relaie(m, c, c->buf, total);
        memmove(c->buf, c->buf + total, c->n - total);
        c->n -= total;
    }
    if (s < 0) conn_ferme(c);
}

void maitre_tourne(maitre_t *m)
{
    for (;;) {                                             /* accepte tous les postes en attente */
        int fd = accept(m->ecoute, NULL, NULL);
        if (fd < 0) break;
        int libre = -1;
        for (int i = 0; i < MAX_CONN; i++) if (m->conns[i].fd < 0) { libre = i; break; }
        if (libre < 0) { close(fd); continue; }
        m->conns[libre].fd = fd;
        m->conns[libre].num = 0;
        m->conns[libre].n = 0;
    }
    for (int i = 0; i < MAX_CONN; i++) if (m->conns[i].fd >= 0) conn_lit(m, &m->conns[i]);
}

void maitre_ferme(maitre_t *m)
{
    if (!m) return;
    for (int i = 0; i < MAX_CONN; i++) conn_ferme(&m->conns[i]);
    if (m->ecoute >= 0) close(m->ecoute);
    free(m);
}

/* ---------- poste ---------- */

poste_t *poste_ouvre(nano_t *nano, const char *hote, uint16_t port, uint8_t numero)
{
    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) return NULL;
    struct sockaddr_in sa = {0};
    sa.sin_family = AF_INET;
    sa.sin_port = htons(port);
    if (inet_pton(AF_INET, hote ? hote : "127.0.0.1", &sa.sin_addr) != 1) { close(fd); return NULL; }
    if (connect(fd, (struct sockaddr *)&sa, sizeof sa)) { close(fd); return NULL; }
    poste_t *p = calloc(1, sizeof *p);
    if (!p) { close(fd); return NULL; }
    p->fd = fd;
    p->nano = nano;
    p->num = numero;
    p->connecte = true;
    uint8_t b[TRAME_ENTETE + 1];
    size_t t = trame_ecrit(b, sizeof b, NANO_MAITRE, numero, T_BONJOUR, &numero, 1);
    if (!envoie(fd, b, t)) { close(fd); free(p); return NULL; }
    if (nano) { nano_set_station(nano, numero); nano_set_link(nano, true); }
    return p;
}

bool poste_connecte(const poste_t *p) { return p->connecte; }

void poste_tourne(poste_t *p)
{
    uint8_t tmp[512];
    size_t got;
    do {                                                   /* draine la file d'émission du coupleur */
        got = nano_take(p->nano, tmp, sizeof tmp);
        if (got) {
            if (p->txn + got > TRAME_MAX) p->txn = 0;       /* garde : octets incohérents */
            else { memcpy(p->tx + p->txn, tmp, got); p->txn += got; }
        }
    } while (got == sizeof tmp);
    size_t total;
    int s;
    while ((s = trame_complete(p->tx, p->txn, &total)) == 1) {
        if (!envoie(p->fd, p->tx, total)) p->connecte = false;
        memmove(p->tx, p->tx + total, p->txn - total);
        p->txn -= total;
    }
    if (s < 0) p->txn = 0;

    size_t espace = TRAME_MAX - p->rxn;                    /* lit ce que le maître envoie */
    if (!espace) { p->rxn = 0; return; }
    ssize_t r = recv(p->fd, p->rx + p->rxn, espace, MSG_DONTWAIT);
    if (r == 0) { p->connecte = false; return; }
    if (r < 0) { if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) p->connecte = false; return; }
    p->rxn += (size_t)r;
    while ((s = trame_complete(p->rx, p->rxn, &total)) == 1) {
        nano_deliver(p->nano, p->rx, total);               /* la trame entière entre dans la file de réception */
        memmove(p->rx, p->rx + total, p->rxn - total);
        p->rxn -= total;
    }
    if (s < 0) p->rxn = 0;
}

void poste_ferme(poste_t *p)
{
    if (!p) return;
    if (p->fd >= 0) close(p->fd);
    free(p);
}
#endif  /* __EMSCRIPTEN__ */
