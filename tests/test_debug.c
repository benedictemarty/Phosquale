/* SPDX-License-Identifier: EUPL-1.2 */
#include "check.h"
#include "debug.h"
#include <stdlib.h>
#include <string.h>

static uint8_t mem[65536];
static uint8_t at(const void *ud, uint16_t a) { (void)ud; return mem[a]; }
static void is(const char *want, int n, const uint8_t *b)
{
    char t[64];
    memcpy(mem + 0x1000, b, (size_t)n);
    int got = disasm6809(at, NULL, 0x1000, t);
    if (strcmp(t, want) || got != n) printf("« %s » (%d), attendu « %s » (%d)\n", t, got, want, n);
    CHECK(!strcmp(t, want) && got == n);
}
#define IS(want, ...) do { static const uint8_t b[] = {__VA_ARGS__}; is(want, (int)sizeof b, b); } while (0)

/* joue des commandes et rend ce que le débogueur a écrit */
static char *play(squale_t *m, const char *script)
{
    static char out[65536];
    FILE *in = tmpfile(), *o = tmpfile();
    if (!in || !o) exit(1);
    fputs(script, in);
    rewind(in);
    void (*wr)(void *, uint16_t, uint8_t) = m->cpu.wr;
    debug_open(in, o, false);
    while (!debug_quit()) debug_frame(m);
    m->cpu.wr = wr;
    rewind(o);
    out[fread(out, 1, sizeof out - 1, o)] = 0;
    fclose(in);
    fclose(o);
    return out;
}

int main(void)
{
    IS("NEG   <$12", 0x00, 0x12); IS("LDA   #$20", 0x86, 0x20); IS("LDX   #$1234", 0x8E, 0x12, 0x34); IS("STD   $F000", 0xFD, 0xF0, 0x00);
    IS("BRA   $1000", 0x20, 0xFE); IS("LBNE  $0FFE", 0x10, 0x26, 0xFF, 0xFA); IS("BSR   $1012", 0x8D, 0x10); IS("LBSR  $1003", 0x17, 0x00, 0x00);
    IS("LDA   -$10,X", 0xA6, 0x10); IS("LDA   ,Y++", 0xA6, 0xA1); IS("LDB   [$1234]", 0xE6, 0x9F, 0x12, 0x34); IS("LEAX  $1003,PCR", 0x30, 0x8C, 0x00);
    IS("JMP   [D,U]", 0x6E, 0xDB); IS("LDA   -$80,S", 0xA6, 0xE8, 0x80); IS("CMPD  #$0001", 0x10, 0x83, 0x00, 0x01); IS("STS   <$10", 0x10, 0xDF, 0x10);
    IS("PSHS  CC,A,B,DP,X,Y,U,PC", 0x34, 0xFF); IS("PULU  S", 0x37, 0x40); IS("TFR   D,X", 0x1F, 0x01); IS("SWI3", 0x11, 0x3F); IS("RTS", 0x39);
    IS("RORA", 0x46); IS("CLRB", 0x5F); IS("FCB   $4E", 0x4E); IS("FCB   $01", 0x01); IS("FCB   $87", 0x87);

    squale_t *m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    /* 2000 JSR 2010 / LDA #5 / STA 3000 / BRA *   2010 INC 3001 / RTS */
    static const uint8_t main_code[] = {0xBD, 0x20, 0x10, 0x86, 0x05, 0xB7, 0x30, 0x00, 0x20, 0xFE}, sub[] = {0x7C, 0x30, 0x01, 0x39};
    memcpy(m->ram + 0x2000, main_code, sizeof main_code);
    memcpy(m->ram + 0x2010, sub, sizeof sub);
    m->cpu.pc = 0x2000;
    m->cpu.s = 0x4000;
    m->cpu.cc = 0x50;
    char *o = play(m, "n\nr X=BEEF\nw 3000\ng\ne 3100 12 34\nm 3100 2\nq\n");
    CHECK(strstr(o, "2003  86 05") != NULL);               /* n a passé le sous-programme */
    CHECK_EQ(m->ram[0x3001], 1);
    CHECK_EQ(m->cpu.x, 0xBEEF);
    CHECK(strstr(o, "Écriture de 05 en 3000") != NULL);
    CHECK(strstr(o, "3100  12 34") != NULL);
    m->cpu.pc = 0x2000;
    o = play(m, "b 2010\ng\ns 2\nbd 2010\ng 2008\nb\nq\n");
    CHECK(strstr(o, "Point d'arrêt\n") != NULL);
    CHECK(strstr(o, "2003  86 05") != NULL);
    CHECK(strstr(o, "Points d'arrêt : aucun") != NULL);
    CHECK_EQ(m->cpu.pc, 0x2008);
    uint32_t f = m->frames;
    o = play(m, "f 3\nt 2\nzz\nb 12345\ns 0\nr A=100\nbd 1\n");       /* la fin de l'entrée quitte */
    CHECK_EQ(m->frames, f + 3);
    int bad = 0;
    for (char *p = o; (p = strstr(p, "refusée")); p++) bad++;
    CHECK_EQ(bad, 5);
    CHECK(strstr(play(m, "g\nq\n"), "Une minute") != NULL);
    m->ram[0x2008] = 0x01;
    CHECK(strstr(play(m, "g\nq\n"), "Code inconnu") != NULL);
    squale_free(m);
    free(m);
    return done("débogueur");
}
