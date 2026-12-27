/* SPDX-License-Identifier: EUPL-1.2 */
#include "check.h"
#include "acia6850.h"
#include "tape.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define STEP 5
#define N 200
static uint8_t msg(int i) { return (uint8_t)(i * 73 + 5); }

/* émet la porteuse, puis N octets ; rend l'enregistrement */
static void record(tape_rec_t *r, uint8_t ctl)
{
    acia6850_t a = {.dcd = true};
    uint32_t acc = 0;
    int sent = 0, tail = 0;
    acia_reset(&a);
    acia_write(&a, 0, ctl);
    for (long t = 0; tail < 875000 / 2; t += STEP) {
        if (t > 875000 / 2 && sent < N && (acia_peek(&a, 0) & 2)) acia_write(&a, 1, msg(sent++));
        if (sent == N) tail += STEP;
        acia_run(&a, STEP, true, true, true);
        for (acc += STEP * REC_RATE; acc >= 875000; acc -= 875000) rec_add(r, a.txd ? 1300 : 2100);
    }
}

static int play(const tape_t *t, uint8_t ctl, double speed)
{
    acia6850_t a = {.dcd = true};
    int got = 0, bad = 0;
    acia_reset(&a);
    acia_write(&a, 0, ctl);
    for (long c = 0;; c += STEP) {
        uint32_t p = (uint32_t)(c * speed * t->rate / 875000);
        if (p >= t->len) break;
        acia_run(&a, STEP, t->state[p] & TAPE_ONE, !(t->state[p] & TAPE_CARRIER), true);
        uint8_t s = acia_read(&a, 0);
        if (!(s & 1)) continue;
        if (s & 0x70) bad++;
        if (acia_read(&a, 1) != msg(got)) bad++;
        got++;
    }
    return got == N && !bad;
}

static bool demod(tape_t *t, const tape_rec_t *r, double level, double noise, double offset)
{
    float *s = malloc(r->len * sizeof *s);
    if (!s) return false;
    srand(1);
    for (size_t i = 0; i < r->len; i++) s[i] = (float)(r->data[i] / 32768.0 * level + offset + noise * (rand() / (double)RAND_MAX - 0.5));
    bool ok = tape_demod(t, s, (uint32_t)r->len, REC_RATE);
    free(s);
    return ok;
}

int main(void)
{
    acia6850_t a = {.dcd = true};
    acia_reset(&a);
    CHECK_EQ(acia_peek(&a, 0) & 0x82, 0);                    /* maintenue réinitialisée */
    acia_write(&a, 0, 0x51); CHECK_EQ(acia_peek(&a, 0), 6); CHECK(!acia_rts(&a));
    acia_write(&a, 0, 0x11); CHECK(acia_rts(&a));
    /* durée d'un caractère 8N2 à 1200 bauds : 11 bits ; 16 fois plus en voie de retour, à 75 bauds */
    for (int fast = 1; fast >= 0; fast--) {
        long c = 0;
        acia_write(&a, 1, 0x55);
        acia_run(&a, 1, true, true, fast);
        acia_write(&a, 1, 0x55);
        for (; !(acia_peek(&a, 0) & 2); c++) acia_run(&a, 1, true, true, fast);
        CHECK(labs(c - (fast ? 8021 : 128333)) < 40);
        for (int i = 0; i < 400000; i++) acia_run(&a, 1, true, true, fast);
    }
    /* perte de porteuse mémorisée jusqu'à la lecture de l'état puis de la donnée */
    acia_run(&a, 1, true, false, true); acia_read(&a, 0); acia_read(&a, 1); CHECK_EQ(acia_peek(&a, 0) & 4, 0);
    acia_run(&a, 1, true, true, true); acia_run(&a, 1, true, false, true); CHECK_EQ(acia_read(&a, 0) & 4, 4);
    acia_read(&a, 1); CHECK_EQ(acia_peek(&a, 0) & 4, 0);

    static const uint8_t formats[] = {0x11, 0x15, 0x19, 0x1D};
    tape_t t = {0};
    for (size_t i = 0; i < sizeof formats; i++) {
        tape_rec_t r = {0};
        record(&r, formats[i]);
        CHECK(demod(&t, &r, 1, 0, 0)); CHECK(play(&t, formats[i] | 0x40, 1));
        if (!i) {
            CHECK(play(&t, 0x51, 1.02)); CHECK(play(&t, 0x51, 0.98));          /* vitesse du magnétophone */
            CHECK(demod(&t, &r, 0.05, 0, 0.2)); CHECK(play(&t, 0x51, 1));      /* faible, décalé */
            CHECK(demod(&t, &r, 0.5, 0.2, 0)); CHECK(play(&t, 0x51, 1));       /* bruit */
            CHECK(demod(&t, &r, -1, 0, 0)); CHECK(play(&t, 0x51, 1));          /* phase inversée */
            const char *path = "build/test_tape.wav";
            CHECK(rec_save(&r, path)); CHECK(tape_load(&t, path)); CHECK_EQ(t.len, r.len); CHECK(play(&t, 0x51, 1));
            remove(path);
        }
        free(r.data);
    }
    /* silence : pas de porteuse */
    float *z = calloc(5000, sizeof *z);
    if (!z) return 1;
    CHECK(tape_demod(&t, z, 5000, 22050)); CHECK_EQ(t.state[4000], TAPE_ONE);
    free(z);
    CHECK(!tape_load(&t, "Makefile")); CHECK(!tape_load(&t, "build/absent.wav"));
    tape_free(&t);
    return done("cassette");
}
