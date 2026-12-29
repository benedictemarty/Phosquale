/* SPDX-License-Identifier: EUPL-1.2 */
/* Instantanés : reprise à l'identique, disquettes, fichiers abîmés. */
#include "check.h"
#include "state.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static char msg[MSG_CAP];

static squale_t *machine(config_t *c)
{
    squale_t *m = calloc(1, sizeof *m);
    if (!m) exit(1);
    squale_init(m);
    config_init(c);
    return m;
}
static void drop(squale_t *m) { squale_free(m); free(m); }

static void disk_file(const char *name, uint8_t v)
{
    disk_t *d = disk_blank();
    track_t *t = disk_track(d, 0, 0, false);
    t->count = 1;
    t->s[0] = (sector_t){.r = 1, .n = 1, .data = {v}};
    CHECK(disk_save(d, name));
    disk_free(d);
}
static uint8_t *cell(squale_t *m) { return &m->fdc.disk[0]->t[0][0]->s[0].data[0]; }
static int cell_of(const char *name)
{
    disk_t *d = disk_open(name);
    int v = d && d->t[0][0] ? d->t[0][0]->s[0].data[0] : -1;
    disk_free(d);
    return v;
}

/* programme qui trace, joue et compte : INC $4000, écrit le compteur dans l'EF9365, l'AY et la mémoire */
static void program(squale_t *m)
{
    static const uint8_t p[] = {0x8E, 0x20, 0x00, 0x7C, 0x40, 0x00, 0xB6, 0x40, 0x00, 0xA7, 0x80, 0x8C, 0x30, 0x00, 0x26, 0x03, 0x8E, 0x20, 0x00,
                                0xB7, 0xF0, 0x05, 0xB7, 0xF0, 0x07, 0x8A, 0x80, 0xB7, 0xF0, 0x00, 0x86, 0x08, 0xB7, 0xF0, 0x60, 0xB7, 0xF0, 0x61, 0x20, 0xDB};
    memcpy(m->ram + 0x1000, p, sizeof p);
    m->cpu.pc = 0x1000;
    m->gdp.reg[1] = 3;
}

static bool same(const squale_t *a, const squale_t *b)
{
    return !memcmp(a->ram, b->ram, sizeof a->ram) && !memcmp(a->gdp.vram, b->gdp.vram, sizeof a->gdp.vram) && a->cpu.pc == b->cpu.pc && a->cpu.x == b->cpu.x &&
           a->cycles == b->cycles && a->frames == b->frames && a->gdp.tick == b->gdp.tick && a->ay.tone[0] == b->ay.tone[0] && a->ay.lfsr == b->ay.lfsr &&
           a->tape_pos == b->tape_pos && a->acia.rx_left == b->acia.rx_left && a->fdc.rot == b->fdc.rot && a->cart_addr == b->cart_addr;
}

static void resume(void)
{
    config_t c, k;
    squale_t *m = machine(&c), *q = machine(&k);
    program(m);
    m->cart = malloc(300); memset(m->cart, 7, 300); m->cart_size = 300; m->cart_addr = 5;
    m->tape.state = malloc(500000); m->tape.len = 500000; m->tape.rate = 22050; m->playing = true;
    for (int i = 0; i < 500000; i++) m->tape.state[i] = (uint8_t)(i / 17 % 3);
    strcpy(c.cart, "roms/jeu.rom");
    CHECK(squale_type(m, "abc"));
    m->fdc.motor = true;
    for (int i = 0; i < 40; i++) squale_frame(m);
    CHECK(state_save(m, &c, "a.sqs", msg));
    CHECK_EQ(state_load(q, &k, "a.sqs", msg), STATE_OK);
    CHECK(same(m, q)); CHECK(!strcmp(k.cart, "roms/jeu.rom")); CHECK(q->cpu.ud == q && q->kbd.ud == q && q->cart_pia.ud == q);
    CHECK(q->cart_size == 300 && !memcmp(q->cart, m->cart, 300) && !memcmp(q->tape.state, m->tape.state, 500000));
    for (int i = 0; i < 100; i++) { squale_frame(m); squale_frame(q); }
    CHECK(same(m, q)); CHECK(m->ram[0x4000] && m->tape_pos);
    /* en plein tracé d'un grand pavé : la suite est la même */
    m->cpu.pc = 0x5000; m->ram[0x5000] = 0x20; m->ram[0x5001] = 0xFE;
    while (!ef_ready(&m->gdp)) squale_step(m);
    m->gdp.color = 5; ef_write(&m->gdp, 1, 3); ef_write(&m->gdp, 3, 0); ef_write(&m->gdp, 0, 0x0A);
    for (int i = 0; i < 300; i++) squale_step(m);
    CHECK(!ef_ready(&m->gdp)); CHECK(state_save(m, &c, "p.sqs", msg)); CHECK_EQ(state_load(q, &k, "p.sqs", msg), STATE_OK); CHECK(!ef_ready(&q->gdp));
    for (int i = 0; i < 3; i++) { squale_frame(m); squale_frame(q); }
    CHECK(ef_ready(&q->gdp)); CHECK(same(m, q));
    /* refus : rien ne change */
    squale_frame(q); squale_frame(m);
    FILE *f = fopen("a.sqs", "r+b"); fseek(f, 5000, SEEK_SET); fputc(0xA5, f); fputc(0x5A, f); fclose(f);
    CHECK_EQ(state_load(q, &k, "a.sqs", msg), STATE_FAILED); CHECK(same(m, q));
    CHECK_EQ(state_load(q, &k, "absent.sqs", msg), STATE_FAILED);
    CHECK_EQ(state_load(q, &k, ".", msg), STATE_FAILED);
    CHECK(!state_save(q, &k, "nulle/part.sqs", msg));
    CHECK(state_save_new(q, &k, msg) && state_save_new(q, &k, msg) && !access("etats/etat0002.sqs", R_OK));
    drop(m); drop(q);
}

static void disks(void)
{
    config_t c;
    squale_t *m = machine(&c);
    disk_file("d.imd", 1);
    CHECK(media_disk(m, &c, 0, "d.imd", msg));
    CHECK(state_save(m, &c, "d.sqs", msg));
    CHECK_EQ(state_load(m, &c, "d.sqs", msg), STATE_OK); CHECK(!strcmp(c.disk[0], "d.imd") && !m->fdc.disk[0]->dirty && !m->fdc.disk[0]->protect);
    /* la disquette change après l'instantané : écrite avant la reprise, jamais recouverte par l'ancien contenu */
    *cell(m) = 2; m->fdc.disk[0]->dirty = true;
    CHECK_EQ(state_load(m, &c, "d.sqs", msg), STATE_NOTICE);
    CHECK_EQ(cell_of("d.imd"), 2); CHECK_EQ(*cell(m), 1); CHECK(!strcmp(c.disk[0], "d.imd.etat1.imd") && access("d.imd.etat1.imd", F_OK));
    CHECK(!m->fdc.disk[0]->protect);
    *cell(m) = 3; m->fdc.disk[0]->dirty = true;
    CHECK_EQ(state_load(m, &c, "d.sqs", msg), STATE_NOTICE);                      /* etat1 est pris : etat2 */
    CHECK_EQ(cell_of("d.imd"), 2); CHECK_EQ(cell_of("d.imd.etat1.imd"), 3); CHECK(!strcmp(c.disk[0], "d.imd.etat2.imd"));
    CHECK_EQ(state_load(m, &c, "d.sqs", msg), STATE_NOTICE); CHECK(!strcmp(c.disk[0], "d.imd.etat2.imd"));      /* rien d'écrit : même nom */
    /* fichier disparu : refait à la sortie */
    CHECK(!remove("d.imd")); CHECK_EQ(state_load(m, &c, "d.sqs", msg), STATE_OK); CHECK(m->fdc.disk[0]->dirty);
    CHECK(media_eject(m, 0, msg)); CHECK_EQ(cell_of("d.imd"), 1);
    /* retrait pendant un formatage */
    CHECK(media_disk(m, &c, 0, "d.imd", msg));
    m->fdc.drive = 0; m->fdc.motor = true; m->fdc.cmd = 0xF0; m->fdc.status = FDC_BUSY; m->fdc.state = 9; m->fdc.at = 1; m->fdc.left = 1;
    CHECK(media_eject(m, 0, msg)); squale_frame(m); CHECK(!(m->fdc.status & FDC_BUSY));
    drop(m);
}

/* contenu faux, mais somme de contrôle juste : refusé ou repris, sans jamais sortir de la mémoire */
static void hostile(void)
{
    config_t c;
    squale_t *m = machine(&c);
    disk_file("h.imd", 1);
    CHECK(media_disk(m, &c, 0, "h.imd", msg));
    program(m);
    CHECK(state_save(m, &c, "h.sqs", msg));
    drop(m);
    static uint8_t d[400000];
    FILE *f = fopen("h.sqs", "rb");
    size_t n = fread(d, 1, sizeof d, f);
    fclose(f);
    uint32_t r = 1;
    int taken = 0;
    for (int i = 0; i < 300; i++) {
        uint8_t old[4]; size_t at[4];
        for (int k = 0; k < 4; k++) {
            r = r * 1103515245u + 12345u;
            size_t v = r >> 8;
            /* surtout hors des grandes zones de mémoire */
            at[k] = 16 + (i % 3 == 0 ? v % (n - 16) : i % 3 == 1 ? v % 60 : 66160 + v % 9200);
            if (at[k] >= n) at[k] = n - 1;
            old[k] = d[at[k]];
            d[at[k]] = (uint8_t)(r >> 3);
        }
        uint32_t crc = crc32_of(d + 16, n - 16);
        for (int k = 0; k < 4; k++) d[12 + k] = (uint8_t)(crc >> 8 * k);
        f = fopen("x.sqs", "wb"); fwrite(d, 1, n, f); fclose(f);
        m = machine(&c);
        if (state_load(m, &c, "x.sqs", msg) != STATE_FAILED) { taken++; for (int k = 0; k < 3; k++) squale_frame(m); }
        drop(m);
        for (int k = 3; k >= 0; k--) d[at[k]] = old[k];
    }
    CHECK(taken > 20 && taken < 300);
}

int main(void)
{
    if (system("rm -rf build/state-test && mkdir -p build/state-test") || chdir("build/state-test")) return 1;
    resume(); disks(); hostile();
    return done("instantanés");
}
