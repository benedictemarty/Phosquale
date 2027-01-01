/* SPDX-License-Identifier: EUPL-1.2 */
/* Relie le code de la carte (picowifi/) au réseau de l'ordinateur. Un tour de modem par milliseconde du Squale.
 * Un appel attend sa réponse à l'intérieur du modem : le tour qui peut en lancer un se fait donc dans un fil à part. L'émulateur attend la fin de ce tour,
 * sauf si un appel part vraiment ; il continue alors, et la carte ne fait plus rien d'autre, comme la vraie. */
#include "wifi.h"
#include "net.h"
#include "picowifi/pont.h"
#include <pthread.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TICK = 875, OUT = 4096 };           /* cycles par milliseconde */
typedef enum { REST, RUNS, CALLS, DONE, LEFT } phase_t;      /* LEFT : l'émulateur est parti pendant un appel, le fil fait le ménage */

struct wifi {
    struct carte card;
    struct at_modem modem;
    struct at_modem_ops ops;
    pthread_mutex_t lock;
    pthread_cond_t turn;
    phase_t phase;                         /* sous « lock » ; à REST ou DONE, le modem appartient à l'émulateur */
    atomic_uint ms;
    uint32_t wait;
    int fd;                                /* -1 : aucune */
    int listen_fd;                         /* écoute serveur (AT+CIPSERVER) ; -1 : aucune */
    int incoming;                          /* appel entrant accepté, en attente de réponse ; -1 : aucun */
    bool joined, reboot;
    char ssid[AT_SSID_MAX + 1];
    uint8_t out[OUT];                      /* pas encore pris par le réseau */
    size_t out_n;
};

/* ---------- ce que le modem demande ---------- */

static void op_write(void *ctx, const uint8_t *d, size_t n) { carte_envoie(&((wifi_t *)ctx)->card, d, n); }
static size_t op_space(void *ctx) { return carte_place(&((wifi_t *)ctx)->card); }
static uint32_t op_millis(void *ctx) { return atomic_load(&((wifi_t *)ctx)->ms); }
static bool op_joined(void *ctx) { return ((wifi_t *)ctx)->joined; }
static void op_leave(void *ctx) { ((wifi_t *)ctx)->joined = false; }
static bool op_connected(void *ctx) { return ((wifi_t *)ctx)->fd >= 0; }
static const char *op_version(void *ctx) { (void)ctx; return "0.1.0 (Phosquale)"; }
static void op_reset(void *ctx) { ((wifi_t *)ctx)->reboot = true; }          /* fait après ce tour */

static int op_listen(void *ctx, uint16_t port)             /* port 0 : arrêt ; sinon écoute, sur la boucle locale seulement */
{
    wifi_t *w = ctx;
    if (w->listen_fd >= 0) { net_close(w->listen_fd); w->listen_fd = -1; }
    if (w->incoming >= 0) { net_close(w->incoming); w->incoming = -1; }
    if (!port) return AT_NET_OK;
    if (!net_ready()) return AT_NET_FAIL;
    char p[8];
    snprintf(p, sizeof p, "%u", port);
    w->listen_fd = net_listen(p);
    return w->listen_fd >= 0 ? AT_NET_OK : AT_NET_FAIL;
}

static bool op_accept(void *ctx)           /* décroche l'appel en attente : il devient la connexion en cours */
{
    wifi_t *w = ctx;
    if (w->incoming < 0) return false;
    if (w->fd >= 0) net_close(w->fd);
    w->fd = w->incoming;
    w->incoming = -1;
    w->out_n = 0;
    return true;
}

static int op_join(void *ctx, const char *ssid, const char *pass)          /* tout réseau convient ; rien n'est gardé du mot de passe */
{
    wifi_t *w = ctx;
    (void)pass;
    snprintf(w->ssid, sizeof w->ssid, "%s", ssid);
    w->joined = true;
    return AT_NET_OK;
}

static int op_scan(void *ctx, at_scan_cb cb, void *cb_ctx) { (void)ctx; cb(cb_ctx, 0, "Phosquale", -40); return AT_NET_OK; }

static void op_info(void *ctx, struct at_ip_info *i)
{
    wifi_t *w = ctx;
    memset(i, 0, sizeof *i);
    strcpy(i->ip, w->joined ? "127.0.0.1" : "0.0.0.0");
    strcpy(i->gateway, i->ip); strcpy(i->dns, i->ip);
    strcpy(i->netmask, "255.0.0.0");
    strcpy(i->mac, "02:00:00:00:00:01"); strcpy(i->bssid, "02:00:00:00:00:02");
    strcpy(i->ssid, w->ssid);
    i->channel = 1; i->rssi = -40; i->dhcp = true;
}

static void flush(wifi_t *w)
{
    while (w->fd >= 0 && w->out_n) {
        int k = net_send(w->fd, w->out, w->out_n);
        if (k == NET_WAIT) return;
        if (k < 0) { w->out_n = 0; return; }                 /* la lecture dira la coupure */
        w->out_n -= (size_t)k;
        memmove(w->out, w->out + k, w->out_n);
    }
}

static void op_close(void *ctx)
{
    wifi_t *w = ctx;
    flush(w);
    if (w->fd >= 0) net_close(w->fd);
    w->fd = -1;
    w->out_n = 0;
}

static int op_send(void *ctx, const uint8_t *d, size_t n)
{
    wifi_t *w = ctx;
    if (w->fd < 0 || n > sizeof w->out - w->out_n) return AT_NET_FAIL;
    memcpy(w->out + w->out_n, d, n);
    w->out_n += n;
    flush(w);
    return AT_NET_OK;
}

static int op_connect(void *ctx, const char *host, uint16_t port, bool tls)
{
    wifi_t *w = ctx;
    char p[8];
    bool found;
    if (tls) return AT_NET_NO_TLS;
    pthread_mutex_lock(&w->lock);
    if (w->phase == RUNS) w->phase = CALLS;                  /* l'émulateur n'attend plus */
    pthread_cond_signal(&w->turn);
    pthread_mutex_unlock(&w->lock);
    snprintf(p, sizeof p, "%u", port);
    w->fd = net_connect(host, p, &found);
    w->out_n = 0;
    return w->fd >= 0 ? AT_NET_OK : found ? AT_NET_CONNECT_FAIL : AT_NET_DNS_FAIL;
}

/* ---------- tours ---------- */

static void discard(wifi_t *w)
{
    if (w->fd >= 0) net_close(w->fd);
    if (w->listen_fd >= 0) net_close(w->listen_fd);
    if (w->incoming >= 0) net_close(w->incoming);
    pthread_mutex_destroy(&w->lock);
    pthread_cond_destroy(&w->turn);
    free(w);
}

static void *turn(void *arg)
{
    wifi_t *w = arg;
    pont_tourne(&w->card, &w->modem);
    pthread_mutex_lock(&w->lock);
    bool left = w->phase == LEFT;
    w->phase = DONE;
    pthread_cond_signal(&w->turn);
    pthread_mutex_unlock(&w->lock);
    if (left) discard(w);
    return NULL;
}

static bool busy(wifi_t *w)
{
    pthread_mutex_lock(&w->lock);
    if (w->phase == DONE) w->phase = REST;
    bool b = w->phase != REST;
    pthread_mutex_unlock(&w->lock);
    return b;
}

static bool may_call(const wifi_t *w)      /* une ligne de commande se termine */
{
    if (w->modem.mode == AT_MODE_ONLINE || w->card.demandes != w->card.faites) return false;
    for (uint32_t t = w->card.tx_t; t != w->card.tx_h; t++) if (w->card.tx[t % DU_SQUALE] == '\r' || w->card.tx[t % DU_SQUALE] == '\n') return true;
    return false;
}

static void receive(wifi_t *w)
{
    uint8_t b[1024];
    while (w->fd >= 0) {
        size_t n = at_modem_rx_space(&w->modem);
        if (!n) return;
        int k = net_recv(w->fd, b, n < sizeof b ? n : sizeof b);
        if (k == NET_WAIT) return;
        if (k > 0) { at_modem_rx_push(&w->modem, b, (size_t)k); continue; }
        net_close(w->fd);
        w->fd = -1;
        w->out_n = 0;
        at_modem_remote_closed(&w->modem);
    }
}

static void tick(wifi_t *w)
{
    pthread_t thread;
    if (busy(w)) return;
    if (w->reboot) {                       /* AT+RST : garde les réglages, comme la mémoire du Pico */
        struct at_config cfg = w->modem.cfg;
        op_close(w);
        if (w->incoming >= 0) { net_close(w->incoming); w->incoming = -1; }
        at_modem_init(&w->modem, &w->ops, &cfg);
        pont_zero(&w->card, &w->modem);
        w->joined = true;
        w->reboot = false;
    }
    flush(w);
    receive(w);
    if (w->listen_fd >= 0 && w->fd < 0 && w->incoming < 0) {                  /* un appel entrant : le modem sonne */
        int c = net_accept(w->listen_fd);
        if (c >= 0) { w->incoming = c; at_modem_ring(&w->modem); }
    }
    if (w->out_n > OUT / 2 && w->card.demandes == w->card.faites) return;    /* le serveur ne prend plus : la file du Squale se remplit, rien n'est perdu */
    if (may_call(w) && net_ready()) {
        w->phase = RUNS;
        if (!pthread_create(&thread, NULL, turn, w)) {
            pthread_detach(thread);
            pthread_mutex_lock(&w->lock);
            while (w->phase == RUNS) pthread_cond_wait(&w->turn, &w->lock);
            pthread_mutex_unlock(&w->lock);
            return;
        }
        w->phase = REST;
    }
    pont_tourne(&w->card, &w->modem);
}

/* ---------- côté Squale ---------- */

wifi_t *wifi_open(void)
{
    wifi_t *w = calloc(1, sizeof *w);
    if (!w) return NULL;
    pthread_mutex_init(&w->lock, NULL);
    pthread_cond_init(&w->turn, NULL);
    w->fd = -1;
    w->listen_fd = -1;
    w->incoming = -1;
    w->joined = true;
    strcpy(w->ssid, "Phosquale");
    w->ops = (struct at_modem_ops){.ctx = w, .write = op_write, .millis = op_millis, .write_space = op_space, .wifi_join = op_join, .wifi_leave = op_leave,
        .wifi_connected = op_joined, .wifi_scan = op_scan, .ip_info = op_info, .tcp_connect = op_connect, .tcp_send = op_send, .tcp_close = op_close,
        .tcp_connected = op_connected, .tcp_listen = op_listen, .tcp_accept = op_accept, .reset = op_reset, .version = op_version};
    at_modem_init(&w->modem, &w->ops, NULL);
    pont_zero(&w->card, &w->modem);
    return w;
}

void wifi_close(wifi_t *w)
{
    if (!w) return;
    pthread_mutex_lock(&w->lock);
    bool calls = w->phase == CALLS;
    if (calls) w->phase = LEFT;
    pthread_mutex_unlock(&w->lock);
    if (!calls) discard(w);
}

void wifi_reset(wifi_t *w)
{
    if (busy(w)) carte_ecrit(&w->card, R_ETAT, 0x43);        /* fait à la fin de l'appel */
    else {
        if (w->incoming >= 0) { net_close(w->incoming); w->incoming = -1; }
        if (w->listen_fd >= 0) { net_close(w->listen_fd); w->listen_fd = -1; }
        pont_zero(&w->card, &w->modem);
    }
}

void wifi_run(wifi_t *w, uint32_t cycles)
{
    for (w->wait += cycles; w->wait >= TICK; w->wait -= TICK) { atomic_fetch_add(&w->ms, 1); tick(w); }
}

static void prepare(const wifi_t *w, uint32_t p[4]) { p[R_SIGNATURE] = SIGNATURE; p[R_VERSION] = INTERFACE; carte_prepare(&w->card, p); }

uint8_t wifi_peek(const wifi_t *w, int a) { uint32_t p[4]; prepare(w, p); return (uint8_t)p[a]; }

uint8_t wifi_read(wifi_t *w, int a)
{
    uint32_t p[4];
    prepare(w, p);
    carte_lue(&w->card, (unsigned)a, p);
    return (uint8_t)p[a];
}

void wifi_write(wifi_t *w, int a, uint8_t v) { carte_ecrit(&w->card, (unsigned)a, v); }
