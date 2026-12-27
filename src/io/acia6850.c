/* SPDX-License-Identifier: EUPL-1.2 */
#include "acia6850.h"
#include <string.h>

#define CLOCK 19200
#define CPU 875000

static int data_bits(const acia6850_t *a) { return a->ctl & 0x10 ? 8 : 7; }
static int parity(const acia6850_t *a)                       /* 0 : aucune, 1 : paire, 2 : impaire */
{
    static const uint8_t p[8] = {1, 2, 1, 2, 0, 0, 1, 2};
    return p[a->ctl >> 2 & 7];
}
static int stop_bits(const acia6850_t *a) { int w = a->ctl >> 2 & 7; return w < 2 || w == 4 ? 2 : 1; }
static int64_t bit_time(const acia6850_t *a) { static const uint8_t d[4] = {1, 16, 64, 1}; return (int64_t)CPU * d[a->ctl & 3]; }
static bool odd(uint16_t v) { bool o = false; for (; v; v &= (uint16_t)(v - 1)) o = !o; return o; }

void acia_reset(acia6850_t *a)
{
    bool dcd = a->dcd;
    memset(a, 0, sizeof *a);
    a->ctl = 3;
    a->tdre = a->txd = true;
    a->dcd = dcd;
}

uint8_t acia_peek(const acia6850_t *a, int r)
{
    if (r) return a->rdr;
    bool dcd = a->dcd || a->dcd_seen, rdrf = a->rdrf && !a->dcd, tdre = a->tdre && !acia_held(a);
    bool irq = ((a->ctl & 0x80) && (rdrf || a->ovrn || a->dcd_seen)) || ((a->ctl & 0x60) == 0x20 && tdre);
    return (uint8_t)(rdrf | tdre << 1 | dcd << 2 | a->fe << 4 | a->ovrn << 5 | a->pe << 6 | irq << 7);
}

uint8_t acia_read(acia6850_t *a, int r)
{
    uint8_t v = acia_peek(a, r);
    if (!r) a->status_read = true;
    else {
        a->rdrf = a->ovrn = false;
        if (a->status_read) a->dcd_seen = false;
        a->status_read = false;
    }
    return v;
}

void acia_write(acia6850_t *a, int r, uint8_t v)
{
    if (!r) {
        if ((v & 3) == 3) acia_reset(a);
        a->ctl = v;
    } else if (!acia_held(a)) {
        a->tdr = v;
        a->tdre = false;
    }
}

static void receive(acia6850_t *a, bool rxd)
{
    int bits = data_bits(a), total = bits + (parity(a) != 0);
    if (!a->rx_n++) {                                        /* milieu du bit de départ */
        if (rxd) a->rx_busy = false;
        a->rx_shift = 0;
        return;
    }
    int n = a->rx_n - 2;
    if (n < total) { a->rx_shift |= (uint16_t)(rxd << n); return; }
    a->rx_busy = false;                                      /* premier bit d'arrêt */
    if (a->rdrf) { a->ovrn = true; return; }
    a->rdr = (uint8_t)(a->rx_shift & ((1 << bits) - 1));
    a->pe = parity(a) && odd(a->rx_shift) != (parity(a) == 2);
    a->fe = !rxd;
    a->rdrf = true;
}

static void send(acia6850_t *a)
{
    if (a->tx_n) {
        a->txd = a->tx_shift & 1;
        a->tx_shift >>= 1;
        a->tx_n--;
        a->tx_left += bit_time(a);
        return;
    }
    a->txd = true;
    a->tx_left = 0;
    if (a->tdre) return;
    int n = data_bits(a);
    uint16_t v = a->tdr & (uint16_t)((1 << n) - 1);
    if (parity(a)) { v |= (uint16_t)((odd(v) != (parity(a) == 2)) << n); n++; }
    v |= (uint16_t)(3 << n);
    a->tx_shift = (uint16_t)(v << 1);
    a->tx_n = (uint8_t)(1 + n + stop_bits(a));
    a->tdre = true;
    send(a);
}

void acia_run(acia6850_t *a, uint32_t cycles, bool rxd, bool dcd, bool fast_tx)
{
    if (dcd && !a->dcd && !acia_held(a)) a->dcd_seen = true;
    a->dcd = dcd;
    if (acia_held(a)) return;
    int64_t t = (int64_t)cycles * CLOCK;
    if (dcd) { a->rx_busy = false; a->rdrf = false; }
    else if (a->rx_busy) {
        a->rx_left -= t;
        if (a->rx_left <= 0) { receive(a, rxd); a->rx_left += bit_time(a); }
    } else if (!rxd) {
        a->rx_busy = true;
        a->rx_n = 0;
        a->rx_left = bit_time(a) / 2;
    }
    if (a->tx_n || a->tx_left > 0) {
        a->tx_left -= fast_tx ? t : t / 16;
        if (a->tx_left <= 0) send(a);
    } else if (!a->tdre) send(a);
    if ((a->ctl & 0x60) == 0x60) a->txd = false;             /* coupure */
}
