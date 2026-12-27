/* SPDX-License-Identifier: EUPL-1.2 */
/* Avec le moniteur d'origine : S enregistre une zone, puis C et E la relisent sur une autre machine. */
#include "check.h"
#include "squale.h"
#include <stdlib.h>

#define WAV "build/test_monitor.wav"
static squale_t *machine(void)
{
    squale_t *m = calloc(1, sizeof *m);
    if (!m) exit(1);
    squale_init(m);
    if (!squale_load_rom(m, "roms/sqmon_2r1.bin")) { puts("cassette et moniteur : roms/sqmon_2r1.bin absent, essai sauté"); squale_free(m); free(m); exit(0); }
    squale_reset(m);
    for (int i = 0; i < 100; i++) squale_frame(m);
    return m;
}
static void frames(squale_t *m, int n) { while (n--) { m->audio_len = 0; squale_frame(m); } }
static uint8_t val(int i) { return (uint8_t)(i * 31 ^ i >> 3); }
static int same(const squale_t *m) { int n = 0; for (int i = 4; i < 0x300; i++) n += m->ram[0x2000 + i] == val(i); return n; }

int main(void)
{
    static const uint8_t prog[4] = {0x7C, 0x40, 0x00, 0x39};                 /* INC $4000, RTS */
    squale_t *m = machine();
    for (int i = 0; i < 0x300; i++) m->ram[0x2000 + i] = i < 4 ? prog[i] : val(i);
    m->recording = true;
    CHECK(squale_type(m, "s200023002000"));
    frames(m, 1500);
    CHECK(m->rec.len > REC_RATE * 9 && m->rec.len < REC_RATE * 25);
    CHECK(!acia_rts(&m->acia));
    CHECK(rec_save(&m->rec, WAV));
    printf("bande de %.1f s\n", (double)m->rec.len / REC_RATE);
    squale_free(m); free(m);

    for (int run = 0; run < 2; run++) {
        m = machine();
        CHECK(squale_load_tape(m, WAV));
        CHECK(!m->playing);
        uint8_t before = m->ram[0x4000];
        CHECK(squale_type(m, run ? "e" : "c"));
        frames(m, 1500);
        CHECK_EQ(same(m), 0x300 - 4); CHECK_EQ(m->ram[0x2300], 0);
        CHECK_EQ(m->ram[0x4000] - before, run);
        CHECK(!m->playing);
        squale_free(m); free(m);
    }
    /* sans cassette, le moniteur attend la porteuse, puis abandonne */
    m = machine();
    CHECK(squale_type(m, "c"));
    frames(m, 500); CHECK_EQ(m->acia.ctl, 0x51); CHECK(squale_tape_busy(m) == false && m->frames - m->polled < 2);
    frames(m, 3500); CHECK(m->frames - m->polled > 2);
    squale_free(m); free(m);
    remove(WAV);
    return done("cassette et moniteur");
}
