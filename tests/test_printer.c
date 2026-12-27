/* SPDX-License-Identifier: EUPL-1.2 */
/* Imprimante : liaison par le PIA, texte, papier de l'Epson. */
#include "check.h"
#include "config.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static squale_t *m;
static config_t c;

static int content(const char *path, char *b, int max)
{
    FILE *f = fopen(path, "rb");
    int n = f ? (int)fread(b, 1, (size_t)max, f) : -1;
    if (f) fclose(f);
    return n;
}
static void w(uint16_t a, uint8_t v) { m->cpu.wr(m, a, v); }
static uint8_t r(uint16_t a) { return m->cpu.rd(m, a); }
static void run(int cycles) { while (cycles > 0) cycles -= squale_step(m); }

/* séquences du moniteur 1.2B : initialisation, puis envoi d'un octet */
static void setup(void) { w(0xF04B, 0x3A); w(0xF04A, 0xFF); w(0xF04B, 0x3E); }
static void out(uint8_t v) { w(0xF04A, v); w(0xF04B, 0x36); w(0xF04B, 0x3E); }

static void test_link(void)
{
    char b[64];
    m->ram[0x1000] = 0x20; m->ram[0x1001] = 0xFE; m->cpu.pc = 0x1000;         /* BRA sur place */
    setup(); out('A'); run(2000);
    CHECK(!(r(0xF04B) & 0x80));                                               /* sans imprimante : jamais d'acquittement */
    squale_plug_printer(m, printer_open(PRN_TEXT, "nouveau/a.txt"));
    run(200); CHECK(r(0xF04B) & 0x80);                                        /* branchée : le programme en attente repart */
    CHECK(access("nouveau", F_OK)); r(0xF04A); CHECK_EQ(r(0xF04B), 0x3E);     /* lire les données efface l'indicateur ; rien d'écrit encore */
    out('B'); CHECK_EQ(r(0xF04B), 0x3E); run(50); CHECK_EQ(r(0xF04B), 0x3E); run(80); CHECK_EQ(r(0xF04B), 0xBE);
    CHECK_EQ(squale_peek(m, 0xF04B), 0xBE); w(0xF04B, 0x36); w(0xF04B, 0x3E); CHECK_EQ(r(0xF04B), 0xBE);       /* écrire la commande ne l'efface pas */
    static const uint8_t t[] = {'c', 13, 10, 0, 'd', 13, 'e', 10, 10};
    for (size_t i = 0; i < sizeof t; i++) out(t[i]);
    w(0xF049, 0x34); w(0xF049, 0x3C);                                        /* cartouche : port A, ne regarde pas l'imprimante */
    CHECK(!strcmp(printer_file(m->printer), "nouveau/a.txt"));
    m->reg1 = 0; squale_reset(m);                                            /* réinitialiser n'envoie rien */
    squale_plug_printer(m, NULL);
    int n = content("nouveau/a.txt", b, sizeof b);
    CHECK(n == 9 && !memcmp(b, "BBc\nd\ne\n\n", 9));
}

static void test_media(void)
{
    char b[8];
    media_printer(m, &c, PRN_TEXT); setup(); out('x'); media_printer(m, &c, PRN_TEXT); out('y'); media_printer(m, &c, PRN_EPSON);
    CHECK(content(PRINT_DIR "/texte-001.txt", b, 8) == 1 && *b == 'x'); CHECK(content(PRINT_DIR "/texte-002.txt", b, 8) == 1 && *b == 'y');
    out('z'); for (int i = 0; i < 49; i++) squale_frame(m);
    CHECK(access(PRINT_DIR "/page-001.png", F_OK)); squale_frame(m); CHECK(!access(PRINT_DIR "/page-001.png", F_OK));     /* après une seconde */
    media_printer(m, &c, PRN_NONE); CHECK(!m->printer && c.printer == PRN_NONE);
    squale_plug_printer(m, printer_open(PRN_TEXT, "nouveau")); out('q'); out('q'); CHECK(!*printer_file(m->printer));    /* un dossier : écriture refusée */
    squale_plug_printer(m, NULL);
}

/* ---------- papier : 216 points par pouce, marge d'un quart de pouce ---------- */

static printer_t *p;
static void send(const char *s, int n) { for (int i = 0; i < n; i++) printer_byte(p, (uint8_t)s[i]); }
#define SEND(s) send(s, (int)sizeof(s) - 1)
static void fresh(void) { printer_close(p); p = printer_open(PRN_EPSON, "papier/f.png"); }
static int ink(int x0, int y0, int x1, int y1)
{
    int n = 0, pw, ph;
    const uint8_t *d = printer_paper(p, &pw, &ph);
    for (int y = y0; y < y1 && y < ph; y++) for (int x = x0; x < x1 && x < pw; x++) n += d[y * pw + x];
    return n;
}

static void test_paper(void)
{
    static const struct { const char *cmd; int n, dpi; } t[] = {
        {"\33K\170\0", 4, 60}, {"\33L\170\0", 4, 120}, {"\33*\4\170\0", 5, 80}, {"\33*\5\170\0", 5, 72}, {"\33*\6\170\0", 5, 90}};
    for (size_t i = 0; i < sizeof t / sizeof *t; i++) {      /* 120 colonnes de l'aiguille du haut : longueur, hauteur */
        int e = 54 + 120 * 216 / t[i].dpi;
        fresh(); send(t[i].cmd, t[i].n);
        for (int k = 0; k < 120; k++) printer_byte(p, 0x80);
        CHECK(ink(e - 8, 0, e + 8, 4) > 0 && !ink(e + 8, 0, 1836, 4) && !ink(0, 5, 1836, 24));
    }
    fresh(); SEND("H\r\nH\nH"); CHECK(ink(54, 0, 76, 24) && ink(54, 36, 76, 60) && ink(54, 72, 76, 96) && !ink(76, 0, 1836, 96));
    fresh(); SEND("H\rH\rH"); CHECK(ink(54, 36, 76, 60) && ink(54, 72, 76, 96));
    fresh(); SEND("\33L\2\0\r\n"); printer_byte(p, 'H'); CHECK(!ink(54, 36, 1836, 60));        /* RC et LF dans une image */
    fresh(); for (int i = 0; i < 81; i++) printer_byte(p, 'H'); CHECK(ink(54, 36, 76, 60) && !ink(76, 36, 1836, 60));       /* 80 colonnes */
    printer_close(p); p = printer_open(PRN_EPSON, "papier/h.png");
    SEND("H\fH"); CHECK(!strcmp(printer_file(p), "papier/h-001.png")); printer_close(p); p = NULL;
    CHECK(!access("papier/h-002.png", F_OK));
    uint32_t v = 1;                                          /* n'importe quoi : pas de sortie de mémoire */
    p = printer_open(PRN_EPSON, "papier/g.png");
    for (int i = 0; i < 60000; i++) { v = v * 1103515245u + 12345u; printer_byte(p, i % 3 ? (uint8_t)(v >> 16) : 27); }
    printer_close(p); p = NULL;
}

int main(void)
{
    if (system("rm -rf build/printer-test && mkdir -p build/printer-test") || chdir("build/printer-test")) return 1;
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    config_init(&c);
    test_link(); test_media(); test_paper();
    squale_free(m);
    free(m);
    return done("imprimante");
}
