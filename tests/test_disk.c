/* SPDX-License-Identifier: EUPL-1.2 */
/* Images de disquette, WD1770, puis formatage, écriture, lecture et démarrage par le moniteur d'origine. */
#include "check.h"
#include "squale.h"
#include <stdlib.h>
#include <string.h>

static uint8_t val(int c, int r, int i) { return (uint8_t)(c * 37 + r * 11 + i * 3 + (i >> 4)); }

/* ---------- images ---------- */

static disk_t *flex(int first, int last, int per)         /* disquette remplie, avec son secteur d'information */
{
    disk_t *d = disk_blank();
    bool two = per > 18;
    for (int c = 0; c <= last; c++) {
        int n = c ? per : first, side = two ? n / 2 : n;
        for (int h = 0; h <= two; h++) {
            track_t *t = disk_track(d, c, h, c && side > 10);
            for (int i = 0; i < side; i++) {
                sector_t *s = &t->s[t->count++];
                *s = (sector_t){.c = (uint8_t)c, .h = (uint8_t)h, .r = (uint8_t)(h * side + i + 1), .n = 1};
                for (int k = 0; k < 256; k++) s->data[k] = val(c, s->r, k);
            }
        }
    }
    d->t[0][0]->s[2].data[0x26] = (uint8_t)last;
    d->t[0][0]->s[2].data[0x27] = (uint8_t)per;
    return d;
}

static bool same(const disk_t *a, const disk_t *b)
{
    for (int c = 0; c < DISK_TRACKS; c++)
        for (int h = 0; h < 2; h++) {
            const track_t *x = a->t[c][h], *y = b->t[c][h];
            if (!x != !y) return false;
            if (x && (x->dd != y->dd || x->count != y->count || memcmp(x->s, y->s, x->count * sizeof *x->s))) return false;
        }
    return true;
}

static void images(void)
{
    static const int g[][3] = {{20, 39, 32}, {10, 34, 10}, {10, 39, 16}, {10, 39, 18}, {20, 79, 36}, {32, 39, 32}};
    static const char *name[2] = {"build/test_disk.dsk", "build/test_disk.imd"};
    for (size_t i = 0; i < sizeof g / sizeof *g; i++) {
        disk_t *d = flex(g[i][0], g[i][1], g[i][2]);
        if (g[i][0] == 32) for (int h = 0; h < 2; h++) d->t[0][h]->dd = true;
        CHECK(disk_dsk_ok(d));
        for (int k = 0; k < 2; k++) {
            CHECK(disk_save(d, name[k]));
            if (k) {                       /* pistes vides à la manière de HxC */
                FILE *f = fopen(name[k], "ab");
                for (int b = 0; b < 10; b++) fputc("\x82\x50\x00\x00\x00\x82\x50\x01\x00\x00"[b], f);
                fclose(f);
            }
            disk_t *e = disk_open(name[k]);
            CHECK(e && same(d, e) && !e->protect);
            disk_free(e);
        }
        disk_free(d);
    }
    /* en-tête qui annonce 30 pistes pour 35 : les pistes de trop sont gardées */
    disk_t *d = flex(10, 34, 10), *e;
    CHECK(disk_save(d, name[0]));
    FILE *w = fopen(name[0], "r+b");
    fseek(w, 0x226, SEEK_SET); fputc(29, w); fclose(w);
    e = disk_open(name[0]);
    d->t[0][0]->s[2].data[0x26] = 29;
    CHECK(e && disk_same(d, e) && !disk_dsk_ok(e));
    disk_free(e);
    disk_free(d);
    /* ce qu'un .dsk ne sait pas dire */
    d = flex(20, 39, 32);
    d->t[5][1]->s[3].deleted = true;
    d->t[5][1]->s[4].n = 2;
    d->t[6][0]->s[0].bad = true;
    CHECK(!disk_dsk_ok(d) && !disk_save(d, name[0]) && disk_save(d, name[1]));
    e = disk_open(name[1]);
    CHECK(e && same(d, e));
    disk_free(e);
    disk_free(d);
    d = disk_blank();
    CHECK(disk_save(d, name[1]) && !disk_save(d, name[0]));
    disk_free(d);
    FILE *f = fopen(name[0], "wb");
    for (int i = 0; i < 5000; i++) fputc(i * 7, f);
    fclose(f);
    CHECK(!disk_open(name[0]) && !disk_open("build/absent.dsk"));
    f = fopen(name[0], "wb");                                                /* .imd tronqué */
    fputs("IMD 1.18\x1A\x05\x01\x01\x08\x01\x01\x02", f);
    fclose(f);
    CHECK(!disk_open(name[0]));
    remove(name[0]); remove(name[1]);
}

/* ---------- contrôleur seul ---------- */

static wd1770_t fdc;
static int wait_end(int max) { int n = 0; while ((fdc_peek(&fdc, 0) & FDC_BUSY) && n < max) { fdc_run(&fdc, 4); n += 4; } return n; }

static void controller(void)
{
    disk_t *d = flex(20, 39, 32);
    memset(&fdc, 0, sizeof fdc);
    fdc.disk[0] = d;
    fdc.dd = true;
    fdc.head[0] = 7;
    fdc_reset(&fdc);
    CHECK_EQ(fdc_peek(&fdc, 0), 0);
    fdc_write(&fdc, 0, 0x08);                                                /* retour en piste 0, 6 ms par piste */
    int n = wait_end(1000000);
    CHECK(n > 42 * 875 && n < 43 * 875);
    CHECK_EQ(fdc_peek(&fdc, 0) & ~FDC_DRQ, FDC_MOTOR | FDC_SPUN | FDC_LOST);
    fdc_write(&fdc, 3, 20); fdc_write(&fdc, 0, 0x1D);                        /* piste 20, 12 ms, vérification */
    n = wait_end(1000000);
    CHECK(n > 270 * 875 && n < 271 * 875); CHECK_EQ(fdc_peek(&fdc, 1), 20); CHECK_EQ(fdc.head[0], 20);
    CHECK_EQ(fdc_peek(&fdc, 0) & FDC_RNF, 0);

    fdc_write(&fdc, 2, 5); fdc_write(&fdc, 0, 0x88);                         /* lecture : un octet toutes les 32 µs */
    int k = 0, first = 0, last = 0, bad = 0;
    for (n = 0; (fdc_peek(&fdc, 0) & FDC_BUSY) && n < 400000; n++) {
        fdc_run(&fdc, 1);
        if (!(fdc_peek(&fdc, 0) & FDC_DRQ)) continue;
        if (!k) first = n;
        last = n;
        bad += fdc_read(&fdc, 3) != val(20, 5, k++);
    }
    CHECK_EQ(k, 256); CHECK_EQ(bad, 0); CHECK_EQ(last - first, 255 * 28); CHECK_EQ(fdc_peek(&fdc, 0), FDC_MOTOR);

    fdc_write(&fdc, 0, 0x88); wait_end(1000000);                             /* sans rien lire : octets perdus */
    CHECK_EQ(fdc_peek(&fdc, 0) & (FDC_LOST | FDC_RNF), FDC_LOST);
    fdc_write(&fdc, 2, 33); fdc_write(&fdc, 0, 0x88); n = wait_end(2000000);
    CHECK_EQ(fdc_peek(&fdc, 0), FDC_MOTOR | FDC_RNF); CHECK(n > 5 * FDC_REV - 999 && n < 5 * FDC_REV + 999);
    fdc.dd = false; fdc_write(&fdc, 2, 5); fdc_write(&fdc, 0, 0x88); wait_end(2000000);
    CHECK(fdc_peek(&fdc, 0) & FDC_RNF);                                      /* mauvaise densité */
    fdc.dd = true;
    d->protect = true; fdc_write(&fdc, 0, 0xA8); wait_end(1000);
    CHECK_EQ(fdc_peek(&fdc, 0), FDC_MOTOR | FDC_WP); CHECK(!d->dirty);
    fdc_write(&fdc, 0, 0xD0); CHECK(fdc_peek(&fdc, 0) & FDC_WP);
    for (n = 0; n < 11 * FDC_REV; n += 100) fdc_run(&fdc, 100);
    CHECK(!(fdc_peek(&fdc, 0) & FDC_MOTOR));                                 /* arrêt après dix tours */
    fdc.disk[0] = NULL; fdc_write(&fdc, 0, 0x88);
    CHECK(wait_end(20 * FDC_REV) >= 20 * FDC_REV); fdc_write(&fdc, 0, 0xD0); /* sans disquette, ne finit jamais */
    CHECK(!(fdc_peek(&fdc, 0) & FDC_BUSY));
    disk_free(d);
}

/* ---------- avec le moniteur ---------- */

static squale_t *m;
static int at;
static void put(int n, const uint8_t *p) { memcpy(m->ram + at, p, (size_t)n); at += n; }
#define CODE(...) do { const uint8_t c_[] = {__VA_ARGS__}; put(sizeof c_, c_); } while (0)
static void call(int fn, int a, int b, int x, int res)    /* LDD, LDX, SWI fn, TFR CC,A, STD res */
{
    CODE(0x86, (uint8_t)a, 0xC6, (uint8_t)b, 0x8E, (uint8_t)(x >> 8), (uint8_t)x, 0x3F, (uint8_t)fn, 0x1F, 0xA8, 0xFD, (uint8_t)(res >> 8), (uint8_t)res);
}
static void gap(int n, uint8_t v) { memset(m->ram + at, v, (size_t)n); at += n; }

static void image_of_track(int c, int side, int n, bool dd, int where)       /* ce qu'un programme de formatage envoie */
{
    at = where;
    gap(dd ? 40 : 16, dd ? 0x4E : 0xFF);
    for (int i = 1; i <= n; i++) {
        gap(dd ? 8 : 6, 0);
        if (dd) gap(3, 0xF5);
        CODE(0xFE, (uint8_t)c, (uint8_t)side, (uint8_t)(side * n + i), 1, 0xF7);
        gap(dd ? 22 : 11, dd ? 0x4E : 0xFF);
        gap(dd ? 12 : 6, 0);
        if (dd) gap(3, 0xF5);
        CODE(0xFB);
        gap(256, 0xE5);
        CODE(0xF7);
        gap(dd ? 24 : 12, dd ? 0x4E : 0xFF);
    }
    gap(dd ? 700 : 400, dd ? 0x4E : 0xFF);
}

static bool monitor(disk_t *d, int frames)
{
    m = calloc(1, sizeof *m);
    if (!m) exit(1);
    squale_init(m);
    if (!squale_load_rom(m, "roms/sqmon_2r1.bin")) { puts("disquette et moniteur : roms/sqmon_2r1.bin absent, essai sauté"); return false; }
    m->fdc_on = true;
    m->fdc.disk[0] = d;
    m->fdc.head[0] = 30;
    squale_reset(m);
    for (int i = 0; i < frames; i++) { m->audio_len = 0; squale_frame(m); }
    return true;
}

static void with_monitor(void)
{
    disk_t *d = disk_blank();
    if (!monitor(d, 700)) { disk_free(d); squale_free(m); free(m); return; }     /* disquette vierge : il renonce et rend la main */
    for (int i = 0; i < 256; i++) m->ram[0x6000 + i] = val(1, 2, i);
    /* sans cartouche ni disquette d'amorçage, l'unité logique 0 est le premier lecteur ; piste 0 en simple densité, faces 0 et 1 */
    at = 0x2000;
    call(0x12, 0, 0, 0, 0x5F00); call(0x13, 0, 0, 0, 0x5F02);
    call(0x17, 0, 1, 0x3000, 0x5F04); call(0x15, 0, 4, 0x6000, 0x5F06); call(0x16, 0, 4, 0, 0x5F08); call(0x14, 0, 4, 0x6100, 0x5F0A);
    /* piste 3, double densité, face 1 : le moniteur choisit la face d'après le numéro de secteur */
    call(0x11, 0, 0, 0, 0x5F10);
    call(0x17, 3, 17, 0x6800, 0x5F14); call(0x15, 3, 20, 0x6000, 0x5F16); call(0x16, 3, 20, 0, 0x5F18); call(0x14, 3, 20, 0x6200, 0x5F1A);
    CODE(0x20, 0xFE);                                                        /* BRA * */
    image_of_track(0, 0, 10, false, 0x3000);
    image_of_track(3, 1, 16, true, 0x6800);
    CHECK(squale_type(m, "g2000"));
    for (int i = 0; i < 500; i++) { m->audio_len = 0; squale_frame(m); }
    CHECK_EQ(m->ram[0x5F00] & 1, 0);
    for (int i = 4; i <= 10; i += 2) CHECK_EQ(m->ram[0x5F00 + i] & 4, 4);    /* Z : réussi */
    CHECK_EQ(memcmp(m->ram + 0x6100, m->ram + 0x6000, 256), 0);
    track_t *t = m->fdc.disk[0]->t[0][0];
    CHECK(t && !t->dd && t->count == 10 && !memcmp(t->s[3].data, m->ram + 0x6000, 256) && t->s[4].data[9] == 0xE5);
    for (int i = 4; i <= 10; i += 2) CHECK_EQ(m->ram[0x5F10 + i] & 4, 4);
    CHECK_EQ(memcmp(m->ram + 0x6200, m->ram + 0x6000, 256), 0);
    t = m->fdc.disk[0]->t[3][1];
    CHECK(t && t->dd && t->count == 16 && t->s[3].r == 20 && !memcmp(t->s[3].data, m->ram + 0x6000, 256));
    CHECK(m->fdc.disk[0]->dirty && !m->fdc.disk[0]->t[3][0]);
    squale_free(m); free(m);

    /* à l'allumage, il charge le secteur 1 de la piste 0 en $C100, puis l'exécute */
    d = flex(20, 39, 32);
    static const uint8_t boot[] = {0x86, 0x5A, 0xB7, 0x40, 0x00, 0x20, 0xFE};                  /* LDA #$5A, STA $4000, BRA * */
    memcpy(d->t[0][0]->s[0].data, boot, sizeof boot);
    monitor(d, 400);
    CHECK_EQ(m->ram[0x4000], 0x5A); CHECK_EQ(m->cpu.pc, 0xC105);
    squale_free(m); free(m);
}

int main(void)
{
    images();
    controller();
    with_monitor();
    return done("disquette");
}
