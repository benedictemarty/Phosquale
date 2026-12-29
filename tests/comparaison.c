/* SPDX-License-Identifier: EUPL-1.2 */
/* Deux moniteurs côte à côte : mêmes appels au hasard, puis registres, mémoire, écran et disquettes comparés.
 * L'original est seulement exécuté : rien n'est lu dans son code. Cet essai ne s'appuie pas sur rom/SPEC.md.
 * comparaison ORIGINAL LIBRE [groupe] [suites] [graine] : un relevé par appel ; le code de retour ne juge pas. */
#include "squale.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { PILE = 0x5000, PROG = 0x2000, BLOC = 0x3000, CHAINE = 0x3100, TAMPON = 0x6000 };
enum { RETOUR, RA, RB, RX, RY, RUS, RCC, MASQUES, MEMOIRE, ECRAN, DISQUE, PUCE, NG };
static const char *genres[NG] = {"retour", "A", "B", "X", "Y", "U, S, DP", "CC", "masques I et F", "mémoire", "écran", "disquette", "puce"};
typedef struct { int n, ns; uint8_t seq[8]; uint8_t a, b; uint16_t x, y; uint8_t bloc[16]; int nb; char texte[80]; } appel_t;
typedef struct { long appels, diff[NG], cyc[2]; char exemple[NG][3][400]; } bilan_t;
static bilan_t bilans[512];                                   /* SWI n, ou 256 + code de contrôle pour SWI 01 */
static squale_t *m[2];
static const char *rom[2];
static char passe[4][120];

static int crayon = 1;
static int de(int n) { return rand() % n; }
static uint8_t motif(int i) { return (uint8_t)(i * 3 + (i >> 8) * 7 + (i >> 5)); }
static disk_t *disquette(void)
{
    disk_t *d = disk_blank();
    for (int c = 0; c < 40; c++) for (int h = 0; h < 2; h++) {
        track_t *t = disk_track(d, c, h, false);
        t->count = 10;
        for (int i = 0; i < 10; i++) {
            t->s[i] = (sector_t){.c = (uint8_t)c, .h = (uint8_t)h, .r = (uint8_t)(i + 1 + h * 10), .n = 1};
            for (int k = 0; k < 256; k++) t->s[i].data[k] = motif(c * 5120 + h * 2560 + i * 256 + k);
        }
    }
    d->t[0][0]->s[0].data[0] = 0x20; d->t[0][0]->s[0].data[1] = 0xFE;
    return d;
}
static bool fini(squale_t *q) { return q->cpu.pc == PROG + 2 && q->cpu.s == PILE; }
static long va(squale_t *q, long max) { long t = 0; while (!fini(q) && t < max) { t += squale_step(q); q->audio_len = 0; } return t; }
static void demarre(int groupe)
{
    for (int i = 0; i < 2; i++) {
        if (m[i]) { squale_free(m[i]); free(m[i]); }
        squale_t *q = m[i] = calloc(1, sizeof *q);
        squale_init(q);
        if (!squale_load_rom(q, rom[i])) { printf("%s : illisible\n", rom[i]); exit(2); }
        if (groupe == 8) {
            q->cart = malloc(65536); q->cart_size = 65536;
            for (int k = 0; k < 65536; k++) q->cart[k] = motif(k);
            q->cart[0] = 0x20; q->cart[1] = 0xFE;
        }
        if (groupe == 9) { q->fdc_on = true; for (int k = 0; k < 2; k++) q->fdc.disk[k] = disquette(); }
        squale_reset(q);
        for (int k = 0; k < 150; k++) { squale_frame(q); q->audio_len = 0; }
        memset(q->ram, 0, 0xE600);
        /* F103, puis des couleurs et un crayon connus */
        static const uint8_t debut[] = {0xBD, 0xF1, 0x03, 0x20, 0xFE};
        memcpy(q->ram + PROG, debut, 5); q->cpu.pc = PROG; q->cpu.s = PILE; q->cpu.cc = 0x50; q->cpu.dp = 0;
        for (long t = 0; q->cpu.pc != PROG + 3 && t < 3000000;) { t += squale_step(q); q->audio_len = 0; }
    }
}
static void un(squale_t *q, const appel_t *c, int n, int a);
/* L'original laisse le curseur caché en ligne 2 après F103 : les deux machines partent d'un écran effacé, point courant au centre */
static bool egalise(void)
{
    static const uint8_t bloc[4] = {0, 128, 0, 128};
    for (int i = 0; i < 2; i++) {
        appel_t c = {.x = BLOC}; squale_t *q = m[i];
        un(q, &c, 1, 0x0C); va(q, 3000000);
        memcpy(q->ram + BLOC, bloc, 4); un(q, &c, 0x2D, 0); va(q, 3000000);
        if (!fini(q)) return false;
    }
    return true;
}
static void un(squale_t *q, const appel_t *c, int n, int a)
{
    m6809_t *p = &q->cpu;
    q->ram[PROG] = 0x3F; q->ram[PROG + 1] = (uint8_t)n; q->ram[PROG + 2] = 0x20; q->ram[PROG + 3] = 0xFE;
    p->pc = PROG; p->a = (uint8_t)a; p->b = c->b; p->x = c->x; p->y = c->y; p->u = 0x5678; p->dp = 0x12; p->s = PILE; p->cc = 0x50; p->wait = 0;
}
static const char *dit(const appel_t *c)
{
    static char s[260]; int k = 0;
    if (c->ns) { k += sprintf(s, "codes"); for (int i = 0; i < c->ns; i++) k += sprintf(s + k, " %02X", c->seq[i]); return s; }
    k += sprintf(s, "%02X a=%02X b=%02X", c->n, c->a, c->b);
    if (c->nb) { k += sprintf(s + k, " bloc"); for (int i = 0; i < c->nb; i += 2) k += sprintf(s + k, " %02X%02X", c->bloc[i], c->bloc[i + 1]); }
    else k += sprintf(s + k, " x=%04X y=%04X", c->x, c->y);
    if (*c->texte) sprintf(s + k, " \"%.60s\"", c->texte);
    return s;
}
static void note(bilan_t *b, int g, const char *detail)
{
    if (b->diff[g] < 3) snprintf(b->exemple[g][b->diff[g]], 400, "%s   [avant : %s ; %s ; %s]", detail, passe[2], passe[1], passe[0]);
    b->diff[g]++;
}
/* Rend faux si les deux machines ne sont plus dans le même état : la suite s'arrête là */
static void exact(const appel_t *c, uint8_t *juste, uint8_t *v)  /* le remplissage attendu, par inondation */
{
    static int pile[65536 * 4]; int n = 0, x = c->bloc[1], y = 255 - c->bloc[3], vieux;
    memcpy(v, m[0]->gdp.vram, 65536); memset(juste, 0, 65536); vieux = v[y * 256 + x];
    if (vieux != crayon) pile[n++] = y * 256 + x;
    while (n) {
        int p = pile[--n];
        if (juste[p] || v[p] != vieux) continue;
        juste[p] = 1;
        if (p & 255) pile[n++] = p - 1;
        if ((p & 255) < 255) pile[n++] = p + 1;
        if (p >= 256) pile[n++] = p - 256;
        if (p < 65280) pile[n++] = p + 256;
    }
    for (int i = 0; i < 65536; i++) if (juste[i]) v[i] = (uint8_t)crayon;
}
static bool compare(const appel_t *c, long max)
{
    if (!c->ns && c->n == 0x24) crayon = c->a & 15;
    bilan_t *b = bilans + (c->ns ? 256 + (c->seq[0] < 0x20 ? c->seq[0] : c->seq[0] < 0x7F ? 0x20 : 0x7F) : c->n);
    char d[300]; long t[2] = {0}; bool ok[2] = {true, true}, suite = true;
    static uint8_t juste[65536], couleur[65536];
    if (!c->ns && c->n == 0x31) exact(c, juste, couleur);
    for (int i = 0; i < 2; i++) {
        squale_t *q = m[i];
        memcpy(q->ram + BLOC, c->bloc, 16);
        memcpy(q->ram + CHAINE, c->texte, sizeof c->texte);
        for (int k = 0; ok[i] && k < (c->ns ? c->ns : 1); k++) { un(q, c, c->ns ? 1 : c->n, c->ns ? c->seq[k] : c->a); t[i] += va(q, max); ok[i] = fini(q); }
        if (ok[i]) for (int k = 0; !ef_ready(&q->gdp) && k < 100000; k++) { squale_step(q); q->audio_len = 0; }
    }
    b->appels++;
    m6809_t *p = &m[0]->cpu, *r = &m[1]->cpu;
    if (ok[0] != ok[1]) { snprintf(d, sizeof d, "%s : %s ne revient pas", dit(c), ok[0] ? "le libre" : "l'original"); note(b, RETOUR, d); return false; }
    if (!ok[0]) return false;                                 /* aucun ne revient : pareil */
    b->cyc[0] += t[0]; b->cyc[1] += t[1];
#define R(g, u, v, f) if ((u) != (v)) { snprintf(d, sizeof d, "%s : " f " / " f, dit(c), u, v); note(b, g, d); }
    R(RA, p->a, r->a, "%02X") R(RB, p->b, r->b, "%02X") R(RX, p->x, r->x, "%04X") R(RY, p->y, r->y, "%04X")
    R(RUS, p->u + p->s + p->dp, r->u + r->s + r->dp, "%X") R(RCC, p->cc & 0x0F, r->cc & 0x0F, "%02X") R(MASQUES, p->cc & 0x50, r->cc & 0x50, "%02X")
    int n = 0, ou = 0;
    for (int i = 0; i < 0xE600; i++) if ((i < PILE - 256 || i >= PILE) && m[0]->ram[i] != m[1]->ram[i]) { if (!n++) ou = i; }
    if (n) { snprintf(d, sizeof d, "%s : %d octets, le premier en %04X, %02X / %02X", dit(c), n, ou, m[0]->ram[ou], m[1]->ram[ou]); note(b, MEMOIRE, d); suite = false; }
    n = 0; int x0 = 256, x1 = 0, y0 = 256, y1 = 0;
    for (int i = 0; i < 65536; i++) if (m[0]->gdp.vram[i] != m[1]->gdp.vram[i]) { int x = i & 255, y = i >> 8; if (!n++) ou = i; if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    if (n && !c->ns && c->n == 0x31) {
        int f[2] = {0}, s = 0;
        for (int i = 0; i < 65536; i++) { s += juste[i]; for (int k = 0; k < 2; k++) f[k] += m[k]->gdp.vram[i] != couleur[i]; }
        snprintf(d, sizeof d, "%s : zone de %d points, faux %d / %d", dit(c), s, f[0], f[1]); note(b, ECRAN, d); suite = false;
    } else if (n) { snprintf(d, sizeof d, "%s : %d points, x %d-%d, y %d-%d (haut), le premier %X / %X", dit(c), n, x0, x1, y0, y1, m[0]->gdp.vram[ou], m[1]->gdp.vram[ou]); note(b, ECRAN, d); suite = false; }
    for (int i = 0; i < 2; i++) if (m[0]->fdc.disk[i] && !disk_same(m[0]->fdc.disk[i], m[1]->fdc.disk[i])) { snprintf(d, sizeof d, "%s : lecteur %d", dit(c), i); note(b, DISQUE, d); suite = false; }
    static const int regs[] = {1, 2, 3, 8, 9, 10, 11};
    int k = 0; for (int i = 0; i < 7 && !k; i++) if (ef_peek(&m[0]->gdp, regs[i]) != ef_peek(&m[1]->gdp, regs[i])) k = regs[i];
    if (k) { snprintf(d, sizeof d, "%s : registre %d, %02X / %02X", dit(c), k, ef_peek(&m[0]->gdp, k), ef_peek(&m[1]->gdp, k)); note(b, PUCE, d); }
    else if (m[0]->reg1 != m[1]->reg1) { snprintf(d, sizeof d, "%s : REG1 %02X / %02X", dit(c), m[0]->reg1, m[1]->reg1); note(b, PUCE, d); }
    return suite;
}

static void codes(appel_t *c, int n, int a, int b, int d, int e, int f) { c->ns = n; c->seq[0] = (uint8_t)a; c->seq[1] = (uint8_t)b; c->seq[2] = (uint8_t)d; c->seq[3] = (uint8_t)e; c->seq[4] = (uint8_t)f; }
static void mot(appel_t *c, int v) { c->bloc[c->nb++] = (uint8_t)(v >> 8); c->bloc[c->nb++] = (uint8_t)v; }
static int coord(int large) { return !large ? de(256) : de(3) ? de(400) - 72 : de(65536) - 32768; }
static void chaine(appel_t *c, const char *s, int decale) { strncpy(c->texte, s, sizeof c->texte - 1); (void)decale; mot(c, CHAINE); mot(c, (int)strlen(c->texte)); }

static int attente;                                           /* caractères déjà mis dans la file */
static void tire(int g, int k, appel_t *c)
{
    memset(c, 0, sizeof *c);
    c->a = (uint8_t)de(256); c->b = (uint8_t)de(256); c->x = BLOC; c->y = 0x4321;
    switch (g) {
    case 0: case 1:                                           /* texte ; 1 : fenêtres, paramètres quelconques */
        if (de(100) < 45) { codes(c, 1, 0x20 + de(0x5F), 0, 0, 0, 0); break; }
        if (g && !de(6)) { int l = 1 + de(24), k0 = 1 + de(40); if (de(5)) codes(c, 5, 6, l, k0, l + 1 + de(25 - l), k0 + de(41 - k0)); else codes(c, 5, 6, de(256), de(256), de(256), de(256)); break; }
        switch (de(12)) {
        case 0: codes(c, 3, 1, 1 + de(25), 1 + de(40), 0, 0); break;
        case 1: if (g) codes(c, 3, 1, 1 + de(63) + 64 * de(4), 1 + de(63) + 64 * de(4), 0, 0);   /* ligne ou colonne 0 : hors de l'écran sur l'original */ else codes(c, 3, 1, 25, 30 + de(11), 0, 0); break;
        case 2: codes(c, 2, 4, de(g ? 256 : 16), 0, 0, 0); break;
        case 3: { static const uint8_t s[] = {0x14, 0x15, 0x16, 0x17}; codes(c, 1, s[de(4)], 0, 0, 0, 0); break; }
        case 4: { static const uint8_t s[] = {0x0C, 0x0E, 0x0F, 0x10, 0x18, 7}; codes(c, 3, 0x17, s[de(6)], 0x16, 0, 0); if (g || c->seq[1] == 0x0F) codes(c, 4, 0x17, 0x1E, c->seq[1], 0x16, 0); break; }   /* mode page : sinon l'original défile en effaçant la dernière ligne */
        case 5: { static const uint8_t s[] = {0, 3, 0x11, 0x12, 0x13, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F}; codes(c, 1, s[de(12)], 0, 0, 0, 0);
            if (c->seq[0] == 0x12) { c->ns = 2; c->seq[1] = (uint8_t)(de(4) ? de(12) + 1 : de(256)); }
            if (c->seq[0] == 0x1F) { c->ns = 3; c->seq[1] = (uint8_t)(de(3) ? 0x40 + de(25) : de(256)); c->seq[2] = (uint8_t)(de(3) ? 0x41 + de(40) : de(256)); }
            break; }
        case 6: c->n = 0x42; break;
        case 7: if (de(3)) c->n = 0x41; else codes(c, 5, 5, de(16), 6, 0, 0); if (c->ns) { c->ns = 8; c->seq[5] = c->seq[6] = 0; c->seq[7] = 0x0C; } break;
        case 8: c->n = 0x40; c->x = CHAINE; { int n = de(60); for (int i = 0; i < n; i++) c->texte[i] = (char)(0x20 + de(0x5F)); c->texte[n] = 4; } break;
        default: codes(c, 1, 8 + de(6), 0, 0, 0, 0); if (c->seq[0] == 0x0C) c->seq[0] = 0x0A; break;
        }
        break;
    case 2:                                                   /* file des caractères, tests */
        if (attente && de(2)) { c->n = 0; attente--; }
        else if (attente < 2 && de(3)) { c->n = 0x43; attente++; }
        else if (!attente && de(2)) { codes(c, 1, 2, 0, 0, 0, 0); attente = 2; }
        else c->n = 3;
        break;
    case 3: case 4:                                           /* tracés ; 4 : hors de l'écran aussi */
        if (!k) { c->n = 0x20; break; }
        { static const uint8_t s[] = {0x24, 0x25, 0x2A, 0x2B, 0x2B, 0x2C, 0x2C, 0x2D, 0x2E, 0x2F, 0x29, 0x23, 0x21}; c->n = s[de(k % 20 ? 11 : 13)]; }
        if (c->n == 0x24) c->a &= 15;
        if (c->n == 0x25) c->a &= 3;
        if (c->n >= 0x29) { int l = g == 4 && !de(3); mot(c, coord(l)); mot(c, coord(l)); if (c->n == 0x2B || c->n == 0x29) { mot(c, coord(l)); mot(c, coord(l)); } }
        break;
    case 5:                                                   /* arcs */
        if (k < 3) { c->n = k == 0 ? 0x20 : k == 1 ? 0x24 : 0x2D; if (k == 1) c->a = 2; if (k == 2) { mot(c, 60 + de(136)); mot(c, 60 + de(136)); } break; }
        c->n = 0x33 + de(2); mot(c, 100 + de(56)); mot(c, 100 + de(56)); mot(c, de(7201) - 3600);
        if (c->n == 0x33) { mot(c, 100 + de(56)); mot(c, 100 + de(56)); }
        break;
    case 6:                                                   /* remplissages d'une figure de quelques traits */
        if (!k) { c->n = 0x20; break; }
        if (k == 1 || k == 8) { c->n = 0x24; c->a = k == 1 ? 1 : 2; break; }
        if (k < 8) { c->n = 0x2B; for (int i = 0; i < 4; i++) mot(c, coord(0)); break; }
        c->n = 0x31 + de(2); mot(c, coord(0)); mot(c, coord(0)); c->bloc[4] = 1; if (c->n == 0x32) c->nb = 6;
        break;
    case 7:                                                   /* divers et numéros sans rôle connu */
        { static const uint8_t s[] = {4, 5, 6, 7, 8, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x26, 0x27, 0x28, 0x37, 0x38, 0x38, 0x38, 0x3A, 0x3C, 0x3D, 0x3E, 0x3F, 0x46, 0x47, 0x48, 0x49, 0x60, 0xFF, 0x10, 0x11, 0x11, 0x12, 0x3A};
          c->n = s[de(40)]; if (c->n == 0x38 && de(4)) c->a &= 31; if (c->n == 0x47 && de(3)) c->a = (uint8_t)(0x20 + de(8)); if (c->n >= 0x10 && c->n <= 0x12) { c->a = (uint8_t)de(5); c->b = (uint8_t)de(11); c->x = (uint16_t)de(65536); c->y = (uint16_t)de(65536); if (c->n != 0x10) c->x = BLOC; } }
        break;
    case 8: case 9:                                           /* cartouche, disquette */
        c->x = TAMPON;
        { static const uint8_t s[] = {0x14, 0x14, 0x14, 0x14, 0x12, 0x11, 0x16, 0x18, 0x13, 0x1F, 0x15}; c->n = s[de(g == 8 ? 10 : 11)]; }
        c->a = (uint8_t)de(g == 8 ? 26 : 42); c->b = (uint8_t)(1 + de(g == 8 ? 10 : 20)); if (!de(12)) c->b = (uint8_t)(g == 8 ? 11 + de(30) : de(256));
        if (g == 8 && c->a > 20) c->a = 20;                   /* au-delà du bloc 255, l'original recommence au début */
        if (c->n == 0x12 || c->n == 0x11 || c->n == 0x13) c->a = (uint8_t)de(g == 8 ? 1 : 2);
        /* relire après un changement d'unité ou de densité sans se replacer : l'original garde l'ancien lecteur choisi */
        if (g == 9) { if (c->n == 0x12) c->n = 0x13; if (c->n == 0x11) c->b |= 0x80; }
        break;
    case 10:                                                  /* texte et tracés mêlés */
        if (!de(3)) tire(0, k, c); else tire(3, k + 1, c);
        if (!de(25)) { memset(c, 0, sizeof *c); c->n = 0x22; c->x = BLOC; }
        if (!c->ns && (c->n == 0x20 || c->n == 0x21 || c->n == 0x23)) c->n = 0x24;   /* fond de l'écran autre que celui du texte */
        if (c->ns >= 3 && c->seq[0] == 0x17) codes(c, 1, 0x14, 0, 0, 0, 0);   /* le curseur caché, l'original laisse le point courant au bout de l'effacement */
        break;
    case 11:                                                  /* chaînes et motifs graphiques */
        if (k < 2) { c->n = k ? 0x24 : 0x20; c->a = 2; break; }
        if (!de(4)) { c->n = 0x2E; mot(c, 1); mot(c, 1); break; }
        c->n = 0x35 + de(2); mot(c, 20 + de(200)); mot(c, 20 + de(200));
        { char s[40] = ""; int n = 1 + de(6);
          if (c->n == 0x35) { for (int i = 0; i < n; i++) s[i] = (char)(0x20 + de(0x5F)); c->bloc[c->nb++] = (uint8_t)(1 + de(3)); c->bloc[c->nb++] = (uint8_t)(1 + de(3)); c->bloc[c->nb++] = (uint8_t)de(4); }
          else for (int i = 0; i < n; i++) { s[3 * i] = (char)('A' + de(8)); s[3 * i + 1] = (char)('0' + de(4)); s[3 * i + 2] = (char)('0' + de(4)); }
          chaine(c, s, 0); }
        break;
    }
}
static const struct { const char *nom; int longueur, suites; long max; } groupes[] = {
    {"texte", 60, 300, 3000000}, {"fenetres", 60, 300, 3000000}, {"file", 40, 60, 300000}, {"traces", 60, 300, 3000000}, {"dehors", 40, 200, 6000000}, {"arcs", 6, 60, 6000000},
    {"remplir", 10, 60, 60000000}, {"divers", 60, 60, 600000}, {"cartouche", 40, 60, 4000000}, {"disquette", 30, 60, 8000000}, {"melange", 60, 200, 3000000}, {"chaines", 8, 200, 3000000}};

/* Réduit une suite fautive : enlève des appels tant que les deux ROM diffèrent encore au dernier */
static bool differe(int g, const appel_t *l, int n)
{
    static bilan_t garde[512]; memcpy(garde, bilans, sizeof garde);
    demarre(g); attente = 0; bool ok = egalise(), d = false;
    for (int k = 0; ok && k < n; k++) if (!compare(l + k, groupes[g].max)) { d = k == n - 1; break; }
    memcpy(bilans, garde, sizeof garde);
    return d;
}
static void reduit(int g, int s, appel_t *l, int n)
{
    if (!differe(g, l, n)) { printf("suite %d : écart non retrouvé\n", s); return; }
    for (int pas = n / 2; pas; pas /= 2)
        for (int k = n - 1 - pas; k >= 0; k -= pas) {
            static appel_t e[1000]; memcpy(e, l, (size_t)k * sizeof *l); memcpy(e + k, l + k + pas, (size_t)(n - k - pas) * sizeof *l);
            if (differe(g, e, n - pas)) { memcpy(l, e, sizeof *l * (size_t)(n - pas)); n -= pas; }
        }
    printf("suite %d :", s);
    for (int k = 0; k < n; k++) printf(" %s ;", dit(l + k));
    puts("");
}
int main(int argc, char **argv)
{
    bool court = argc > 6;                                    /* dernier paramètre quelconque : suites fautives réduites */
    static appel_t liste[1000];
    if (argc < 3) { printf("comparaison ORIGINAL LIBRE [groupe] [suites] [graine]\n"); return 2; }
    rom[0] = argv[1]; rom[1] = argv[2];
    int graine = argc > 5 ? atoi(argv[5]) : 1;
    for (int g = 0; g < 12; g++) {
        if (argc > 3 && strcmp(argv[3], "tous") && strcmp(argv[3], groupes[g].nom)) continue;
        memset(bilans, 0, sizeof bilans);
        int suites = argc > 4 && atoi(argv[4]) ? atoi(argv[4]) : groupes[g].suites, entieres = 0;
        for (int s = 0; s < suites; s++) {
            srand((unsigned)(graine * 100000 + s)); attente = 0; memset(passe, 0, sizeof passe);
            demarre(g);
            if (!egalise()) { printf("départ impossible\n"); return 2; }
            int k = 0; appel_t c;
            for (; k < groupes[g].longueur; k++) { tire(g, k, &c); liste[k] = c; if (!compare(&c, groupes[g].max)) break; memmove(passe[1], passe[0], sizeof passe - sizeof *passe); snprintf(passe[0], sizeof *passe, "%s", dit(&c)); }
            entieres += k == groupes[g].longueur;
            if (court && k < groupes[g].longueur) reduit(g, s, liste, k + 1);
        }
        printf("\n== %s : %d suites sur %d sans écart d'état\n", groupes[g].nom, entieres, suites);
        for (int n = 0; n < 512; n++) {
            bilan_t *b = bilans + n;
            if (!b->appels) continue;
            if (n < 256) printf("SWI %02X", n); else if (n == 256 + 0x20) printf("caractère"); else printf("code %02X", n - 256);
            printf(" : %ld appels, cycles %ld / %ld", b->appels, b->cyc[0] / b->appels, b->cyc[1] / b->appels);
            for (int i = 0; i < NG; i++) if (b->diff[i]) printf(" ; %s %ld", genres[i], b->diff[i]);
            putchar('\n');
            for (int i = 0; i < NG; i++) for (int j = 0; j < 3 && j < b->diff[i] && (i != PUCE || j < 1); j++) printf("    %s : %s\n", genres[i], b->exemple[i][j]);
        }
    }
    return 0;
}
