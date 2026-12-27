/* SPDX-License-Identifier: EUPL-1.2 */
/* AY-3-8910A : trois voies reliées ensemble sur le Squale, deux ports d'entrée. */
#ifndef PHOSQUALE_AY8910_H
#define PHOSQUALE_AY8910_H
#include <stdint.h>

typedef struct {
    uint8_t reg[16], addr, in[2];          /* in : broches des ports A et B */
    uint32_t tone[3], noise, env, lfsr;    /* compteurs, en périodes d'horloge / 8 */
    uint8_t out, nout, step, hold;         /* out : bit par voie ; step : 0 à 15 ; hold : enveloppe arrêtée */
    uint8_t attack;                        /* 0 ou 15 */
} ay8910_t;

void ay_reset(ay8910_t *a);
uint8_t ay_read(const ay8910_t *a);
void ay_write(ay8910_t *a, uint8_t v);     /* dans le registre choisi par addr */
double ay_tick(ay8910_t *a);               /* huit périodes d'horloge ; rend le niveau, 0 à 1 */
#endif
