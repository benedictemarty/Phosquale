/* SPDX-License-Identifier: EUPL-1.2 */
#include "check.h"
#include "ef9365.h"
#include <stdlib.h>

static ef9365_t *e;
static int px(int x, int y) { return e->vram[(255 - y) << 8 | x]; }
static void at(int x, int y) { ef_write(e, 8, (uint8_t)(x >> 8)); ef_write(e, 9, (uint8_t)x); ef_write(e, 10, (uint8_t)(y >> 8)); ef_write(e, 11, (uint8_t)y); }
static int count(int c) { int n = 0; for (int i = 0; i < 65536; i++) n += e->vram[i] == c; return n; }
static void clear(void) { ef_reset(e); ef_write(e, 1, 3); e->color = 0; }

int main(void)
{
    e = calloc(1, sizeof *e);
    if (!e) return 1;
    ef_builtin_charset(e);
    clear();
    CHECK_EQ(count(15), 65536);
    /* vecteurs : les deux extrémités sont tracées, X et Y finissent à l'arrivée */
    at(10, 20); ef_write(e, 5, 5); ef_write(e, 7, 3); ef_write(e, 0, 0x11);
    CHECK_EQ(px(10, 20), 0); CHECK_EQ(px(15, 23), 0); CHECK_EQ(count(0), 6); CHECK_EQ(ef_peek(e, 9), 15); CHECK_EQ(ef_peek(e, 11), 23);
    clear(); at(10, 20); ef_write(e, 5, 5); ef_write(e, 7, 3); ef_write(e, 0, 0x17); CHECK_EQ(px(5, 17), 0);
    clear(); at(10, 20); ef_write(e, 5, 5); ef_write(e, 0, 0x10); CHECK_EQ(px(15, 20), 0); CHECK_EQ(count(0), 6);
    clear(); at(10, 20); ef_write(e, 7, 5); ef_write(e, 0, 0x12); CHECK_EQ(px(10, 25), 0);
    clear(); at(10, 20); ef_write(e, 0, 0x80 | 3 << 5 | 2 << 3 | 1); CHECK_EQ(px(13, 22), 0); CHECK_EQ(count(0), 4);
    clear(); ef_write(e, 2, 1); at(0, 0); ef_write(e, 5, 7); ef_write(e, 0, 0x10); CHECK_EQ(count(0), 4); CHECK_EQ(px(2, 0), 15);
    /* hors écran : rien, sauf en écran cyclique */
    clear(); at(250, 0); ef_write(e, 5, 10); ef_write(e, 0, 0x10); CHECK_EQ(count(0), 6); CHECK_EQ(ef_peek(e, 0) & 8, 8);
    clear(); ef_write(e, 1, 11); at(250, 0); ef_write(e, 5, 10); ef_write(e, 0, 0x10); CHECK_EQ(count(0), 11); CHECK_EQ(px(4, 0), 0);
    /* caractères et pavés */
    clear(); ef_write(e, 3, 0x21); at(8, 8); ef_write(e, 0, 0x0A); CHECK_EQ(count(0), 80); CHECK_EQ(ef_peek(e, 9), 20);
    clear(); ef_write(e, 3, 0x11); at(0, 0); ef_write(e, 0, 0x0B); CHECK_EQ(count(0), 16); CHECK_EQ(ef_peek(e, 9), 4);
    clear(); ef_write(e, 3, 0x11); at(0, 0); ef_write(e, 0, 'I'); CHECK_EQ(px(2, 4), 0); CHECK_EQ(px(2, 0), 15); CHECK_EQ(ef_peek(e, 9), 6);
    /* gomme, plume levée, remplissage, relecture */
    ef_write(e, 0, 0x0D); ef_write(e, 0, 0x01); ef_write(e, 0, 'I'); CHECK_EQ(count(15), 65536);
    ef_write(e, 0, 0x00); ef_write(e, 0, 0x03); ef_write(e, 0, 0x0A); CHECK_EQ(count(15), 65536);
    e->color = 5; ef_write(e, 0, 0x0C); CHECK_EQ(count(5), 65536);
    e->vram[255 << 8 | 6] = 9; at(5, 0); ef_write(e, 0, 0x0F); CHECK_EQ(e->latch[2], 9); CHECK_EQ(e->latch[0], 5);
    /* état, occupation, interruptions */
    /* durées de la notice : l'effacement attend l'affichage (ligne 38) puis dure une image */
    clear(); ef_write(e, 0, 0x04); ef_run(e, EF_LINE * (EF_FIRST + EF_LINES) - 1); CHECK_EQ(ef_peek(e, 0) & 4, 0); ef_run(e, 1); CHECK_EQ(ef_peek(e, 0) & 4, 4); CHECK_EQ(e->irq, 0);
    /* 256 points : 3 périodes de préparation, et le tracé s'arrête 64 périodes par ligne affichée */
    clear(); ef_write(e, 5, 255); ef_write(e, 0, 0x10); ef_run(e, 258); CHECK_EQ(ef_ready(e), 0); ef_run(e, 1); CHECK_EQ(ef_ready(e), 1);
    clear(); ef_run(e, EF_LINE * 99); ef_write(e, 5, 255); ef_write(e, 0, 0x10); ef_run(e, 258 + 5 * 64); CHECK_EQ(ef_ready(e), 0); ef_run(e, 1); CHECK_EQ(ef_ready(e), 1);
    ef_write(e, 1, 0x43); ef_write(e, 0, 0x05); ef_run(e, 10); CHECK_EQ(ef_read(e, 0) & 0xC0, 0xC0); CHECK_EQ(ef_read(e, 0) & 0xC0, 0);
    ef_reset(e); ef_write(e, 1, 0x20); CHECK_EQ(ef_peek(e, 0) & 2, 2); ef_run(e, EF_LINE * 292); CHECK_EQ(ef_peek(e, 0) & 2, 0); ef_run(e, EF_LINE);
    CHECK_EQ(ef_peek(e, 0), 0x80 | 0x20 | 4 | 2 | 1); ef_run(e, EF_LINE * 19); CHECK_EQ(e->tick, 0); ef_run(e, EF_LINE * 37); CHECK_EQ(ef_peek(e, 0) & 2, 0);
    /* l'écran montre chaque ligne telle qu'au passage du faisceau : peinte après, elle attend l'image suivante */
    ef_reset(e); ef_run(e, EF_LINE * (EF_FIRST + 100));
    e->vram[50 << 8 | 7] = 3; e->vram[200 << 8 | 7] = 3; ef_run(e, EF_LINE * 156);
    CHECK_EQ(e->seen[50 << 8 | 7], 15); CHECK_EQ(e->seen[200 << 8 | 7], 3); ef_run(e, EF_LINE * EF_LINES); CHECK_EQ(e->seen[50 << 8 | 7], 3);
    free(e);
    return done("EF9365");
}
