/* SPDX-License-Identifier: EUPL-1.2 */
#include "check.h"
#include "ef9365.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static ef9365_t *e;
static int px(int x, int y) { return e->vram[(255 - y) << 8 | x]; }
static void at(int x, int y) { ef_write(e, 8, (uint8_t)(x >> 8)); ef_write(e, 9, (uint8_t)x); ef_write(e, 10, (uint8_t)(y >> 8)); ef_write(e, 11, (uint8_t)y); }
static int count(int c) { int n = 0; for (int i = 0; i < 65536; i++) n += e->vram[i] == c; return n; }
static void clear(void) { ef_reset(e); ef_write(e, 1, 3); e->color = 0; }

static void cmd(uint8_t v) { ef_write(e, 0, v); while (!ef_ready(e)) ef_run(e, 1); }       /* et attend la fin */

/* caractères libres : chacun, tracé par la puce, est bien celui de rom/caracteres.txt ; tous différents, seul l'espace est vide */
static void test_libres(void)
{
    FILE *f = fopen("rom/caracteres.txt", "r");
    char l[200];
    int c = 31, row = 8, faux = 0, total = 0, vides = 0, pareils = 0;
    CHECK(f != NULL);
    if (!f) return;
    ef_builtin_charset(e);
    while (fgets(l, sizeof l, f)) {
        if (!strncmp(l, "lettre ", 7)) { c++; row = 0; clear(); ef_write(e, 3, 0x11); at(10, 20); cmd((uint8_t)c); vides += !count(0); }
        else if (row < 8 && (*l == '#' || *l == '.')) { for (int x = 0; x < 5; x++) { faux += (px(10 + x, 27 - row) == 0) != (l[x] == '#'); total++; } row++; }
    }
    fclose(f);
    for (int a = 0; a < 96; a++) for (int b = 0; b < a; b++) pareils += !memcmp(open_charset + a * 5, open_charset + b * 5, 5);
    CHECK_EQ(c, 127); CHECK_EQ(total, 96 * 40); CHECK_EQ(faux, 0); CHECK_EQ(vides, 1); CHECK_EQ(pareils, 0);
}

int main(void)
{
    e = calloc(1, sizeof *e);
    if (!e) return 1;
    ef_builtin_charset(e);
    clear();
    CHECK_EQ(count(15), 65536);
    /* vecteurs : les deux extrémités sont tracées, X et Y finissent à l'arrivée */
    at(10, 20); ef_write(e, 5, 5); ef_write(e, 7, 3); cmd(0x11);
    CHECK_EQ(px(10, 20), 0); CHECK_EQ(px(15, 23), 0); CHECK_EQ(count(0), 6); CHECK_EQ(ef_peek(e, 9), 15); CHECK_EQ(ef_peek(e, 11), 23);
    clear(); at(10, 20); ef_write(e, 5, 5); ef_write(e, 7, 3); cmd(0x17); CHECK_EQ(px(5, 17), 0);
    clear(); at(10, 20); ef_write(e, 5, 5); cmd(0x10); CHECK_EQ(px(15, 20), 0); CHECK_EQ(count(0), 6);
    clear(); at(10, 20); ef_write(e, 7, 5); cmd(0x12); CHECK_EQ(px(10, 25), 0);
    clear(); at(10, 20); cmd(0x80 | 3 << 5 | 2 << 3 | 1); CHECK_EQ(px(13, 22), 0); CHECK_EQ(count(0), 4);
    clear(); ef_write(e, 2, 1); at(0, 0); ef_write(e, 5, 7); cmd(0x10); CHECK_EQ(count(0), 4); CHECK_EQ(px(2, 0), 15);
    /* hors écran : rien, sauf en écran cyclique */
    clear(); at(250, 0); ef_write(e, 5, 10); cmd(0x10); CHECK_EQ(count(0), 6); CHECK_EQ(ef_peek(e, 0) & 8, 8);
    clear(); ef_write(e, 1, 11); at(250, 0); ef_write(e, 5, 10); cmd(0x10); CHECK_EQ(count(0), 11); CHECK_EQ(px(4, 0), 0);
    /* caractères et pavés */
    clear(); ef_write(e, 3, 0x21); at(8, 8); cmd(0x0A); CHECK_EQ(count(0), 80); CHECK_EQ(ef_peek(e, 9), 20);
    clear(); ef_write(e, 3, 0x11); at(0, 0); cmd(0x0B); CHECK_EQ(count(0), 16); CHECK_EQ(ef_peek(e, 9), 4);
    clear(); ef_write(e, 3, 0x11); at(0, 0); cmd('I'); CHECK_EQ(px(2, 4), 0); CHECK_EQ(px(2, 0), 15); CHECK_EQ(ef_peek(e, 9), 6);
    /* gomme, plume levée, remplissage, relecture */
    cmd(0x0D); cmd(0x01); cmd('I'); CHECK_EQ(count(15), 65536);
    cmd(0x00); cmd(0x03); cmd(0x0A); CHECK_EQ(count(15), 65536);
    e->color = 5; cmd(0x0C); CHECK_EQ(count(5), 65536);
    e->vram[255 << 8 | 6] = 9; at(5, 0); cmd(0x0F); CHECK_EQ(e->latch[2], 9); CHECK_EQ(e->latch[0], 5);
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
    /* tracé point par point : X avance avec lui, et chaque point prend la couleur du moment */
    clear(); at(0, 0); ef_write(e, 5, 99); ef_write(e, 0, 0x10); ef_run(e, 3); CHECK_EQ(count(0), 0);
    ef_run(e, 10); CHECK_EQ(count(0), 10); CHECK_EQ(ef_peek(e, 9), 10); CHECK_EQ(ef_ready(e), 0);
    e->color = 4; ef_run(e, 90); CHECK_EQ(count(0), 10); CHECK_EQ(count(4), 90); CHECK_EQ(px(9, 0), 0); CHECK_EQ(px(10, 0), 4); CHECK_EQ(ef_ready(e), 1); CHECK_EQ(ef_peek(e, 9), 99);
    /* rien ne se trace pendant l'affichage d'une ligne */
    clear(); ef_run(e, EF_LINE * 99 + 29); at(0, 0); ef_write(e, 5, 99); ef_write(e, 0, 0x10); ef_run(e, 3 + 64); CHECK_EQ(count(0), 0); ef_run(e, 1); CHECK_EQ(count(0), 1);
    /* caractère : une colonne en montant, la suivante en descendant ; penché, à la verticale : même dessin qu'attendu à la fin */
    clear(); ef_write(e, 3, 0x11); at(20, 20); ef_write(e, 0, 0x0A); ef_run(e, 3 + 8); CHECK_EQ(count(0), 8); CHECK_EQ(px(20, 27), 0); CHECK_EQ(px(21, 27), 15);
    ef_run(e, 1); CHECK_EQ(px(21, 27), 0); ef_run(e, 39); CHECK_EQ(ef_ready(e), 1); CHECK_EQ(count(0), 40); CHECK_EQ(ef_peek(e, 9), 26); CHECK_EQ(ef_peek(e, 11), 20);
    clear(); ef_write(e, 3, 0x11); ef_write(e, 2, 4); at(20, 20); cmd(0x0A); CHECK_EQ(px(27, 27), 0); CHECK_EQ(px(31, 27), 0); CHECK_EQ(px(20, 27), 15); CHECK_EQ(count(0), 40); CHECK_EQ(ef_peek(e, 9), 26);
    clear(); ef_write(e, 3, 0x11); ef_write(e, 2, 8); at(20, 20); cmd(0x0A); CHECK_EQ(px(13, 24), 0); CHECK_EQ(count(0), 40); CHECK_EQ(ef_peek(e, 9), 20); CHECK_EQ(ef_peek(e, 11), 26);
    /* commande trop tôt : le tracé en cours se termine quand même */
    clear(); at(0, 0); ef_write(e, 5, 99); ef_write(e, 0, 0x10); ef_run(e, 10); ef_write(e, 0, 0x0D); CHECK_EQ(count(0), 100); CHECK_EQ(ef_peek(e, 9), 0);
    clear(); e->color = 6; ef_write(e, 0, 0x0C); ef_run(e, 10); ef_write(e, 0, 0x05); CHECK_EQ(count(6), 65536);
    /* le remplissage suit le balayage : changer la couleur en route fait des bandes, visibles dès cette image */
    clear(); e->color = 6; ef_write(e, 0, 0x0C); ef_run(e, EF_LINE * EF_FIRST); CHECK_EQ(count(6), 0);
    ef_run(e, EF_LINE * 100); CHECK_EQ(count(6), 25600); e->color = 2; ef_run(e, EF_LINE * 156); CHECK_EQ(count(2), 156 * 256); CHECK_EQ(e->seen[99 << 8], 6); CHECK_EQ(e->seen[100 << 8 | 255], 2);
    ef_run(e, EF_LINE * 56 - 1); CHECK_EQ(ef_ready(e), 0); e->color = 1; ef_run(e, EF_LINE); CHECK_EQ(ef_ready(e), 1); CHECK_EQ(count(1), 0);
    /* écriture rapide : plus de tracé, plus d'image, et la mémoire reste */
    clear(); ef_run(e, EF_LINE * 99); ef_write(e, 1, 7); ef_write(e, 5, 255); ef_write(e, 0, 0x10); ef_run(e, 259); CHECK_EQ(ef_ready(e), 1);
    clear(); cmd(0x0C); ef_run(e, EF_LINE * 100); ef_write(e, 1, 7); ef_run(e, EF_LINE * 50); ef_write(e, 1, 3); ef_run(e, EF_LINE * 162);
    CHECK_EQ(count(0), 65536); { int noir = 0; for (int y = 0; y < 256; y++) noir += e->seen[y << 8] == 15; CHECK_EQ(noir, 50); }
    /* contenus impossibles d'un instantané */
    clear(); CHECK(ef_valid(e)); ef_write(e, 0, 'A'); CHECK(ef_valid(e)); e->trace.p = 0; CHECK(!ef_valid(e)); e->trace.p = 1; e->trace.code = 98; CHECK(!ef_valid(e));
    test_libres();
    free(e);
    return done("EF9365");
}
