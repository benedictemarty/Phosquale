/* SPDX-License-Identifier: EUPL-1.2 */
/* ACIA 6850 : émission et réception au niveau du bit. Horloge de réception de 19 200 Hz, d'émission de 19 200 ou 1 200 Hz. */
#ifndef PHOSQUALE_ACIA6850_H
#define PHOSQUALE_ACIA6850_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t ctl, rdr, tdr;
    bool rdrf, tdre, fe, ovrn, pe;
    bool dcd, dcd_seen, status_read;       /* dcd : broche, 1 = pas de porteuse ; dcd_seen : perte mémorisée */
    bool txd;                              /* ligne d'émission, 1 au repos */
    uint16_t rx_shift, tx_shift;
    uint8_t rx_n, tx_n;                    /* bits déjà reçus, bits restant à émettre */
    bool rx_busy;
    int64_t rx_left, tx_left;              /* cycles du 6809 x 19 200 */
} acia6850_t;

void acia_reset(acia6850_t *a);
uint8_t acia_peek(const acia6850_t *a, int r);
uint8_t acia_read(acia6850_t *a, int r);
void acia_write(acia6850_t *a, int r, uint8_t v);
void acia_run(acia6850_t *a, uint32_t cycles, bool rxd, bool dcd, bool fast_tx);
static inline bool acia_held(const acia6850_t *a) { return (a->ctl & 3) == 3; }
static inline bool acia_rts(const acia6850_t *a) { return !acia_held(a) && (a->ctl & 0x60) != 0x40; }   /* émission demandée */
#endif
