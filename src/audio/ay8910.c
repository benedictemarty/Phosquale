/* SPDX-License-Identifier: EUPL-1.2 */
#include "ay8910.h"
#include <string.h>

void ay_reset(ay8910_t *a)
{
    uint8_t in0 = a->in[0], in1 = a->in[1];
    memset(a, 0, sizeof *a);
    a->in[0] = in0;
    a->in[1] = in1;
    a->lfsr = 1;
}

uint8_t ay_read(const ay8910_t *a)
{
    if (a->addr > 15) return 0xFF;
    if (a->addr >= 14 && !(a->reg[7] & (a->addr == 14 ? 0x40 : 0x80))) return a->in[a->addr - 14];
    return a->reg[a->addr];
}

void ay_write(ay8910_t *a, uint8_t v)
{
    static const uint8_t mask[16] = {255, 15, 255, 15, 255, 15, 31, 255, 31, 31, 31, 255, 255, 15, 255, 255};
    if (a->addr > 15) return;
    a->reg[a->addr] = v & mask[a->addr];
    if (a->addr == 13) {
        a->env = a->step = a->hold = 0;
        a->attack = v & 4 ? 15 : 0;
    }
}

static void envelope(ay8910_t *a)
{
    uint8_t s = a->reg[13];
    if (a->hold || ++a->step < 16) return;
    a->step = 0;
    if (!(s & 8)) a->hold = 2;             /* retour à zéro, définitif */
    else {
        if (s & 2) a->attack ^= 15;
        if (s & 1) { a->hold = 1; a->step = 15; }
    }
}

static uint8_t env_level(const ay8910_t *a)
{
    if (a->hold == 2) return 0;
    return a->attack ? a->step : 15 - a->step;
}

double ay_tick(ay8910_t *a)
{
    static const double vol[16] = {0, .0079, .0141, .0202, .0299, .0404, .0580, .0773,
                                   .1107, .1485, .2109, .2811, .4007, .5351, .7583, 1};
    double sum = 0;
    uint32_t np = a->reg[6] ? a->reg[6] : 1, ep = (uint32_t)(a->reg[12] << 8 | a->reg[11]);
    if (++a->noise >= np * 2) {
        a->noise = 0;
        a->lfsr = a->lfsr >> 1 | ((a->lfsr ^ a->lfsr >> 3) & 1) << 16;
        a->nout = a->lfsr & 1;
    }
    if (++a->env >= (ep ? ep : 1) * 2) { a->env = 0; envelope(a); }
    for (int i = 0; i < 3; i++) {
        uint32_t p = (uint32_t)(a->reg[2 * i + 1] << 8 | a->reg[2 * i]);
        if (++a->tone[i] >= (p ? p : 1)) { a->tone[i] = 0; a->out ^= (uint8_t)(1 << i); }
        uint8_t mix = a->reg[7] >> i, v = a->reg[8 + i];
        if (((a->out >> i | mix) & 1) && ((a->nout | mix >> 3) & 1)) sum += vol[v & 16 ? env_level(a) : v & 15];
    }
    return sum / 3;
}
