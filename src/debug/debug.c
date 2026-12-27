/* SPDX-License-Identifier: EUPL-1.2 */
#include "debug.h"
#include <signal.h>
#include <stdlib.h>
#include <string.h>

#define POINTS 16
#define QUIET_FRAMES 3000                  /* sans personne au clavier, g rend la main après une minute émulée */
enum { RUN, STEP, OVER, FRAMES };

static struct {
    FILE *in, *out;
    bool active, quit, interactive;
    volatile sig_atomic_t stop;
    uint16_t brk[POINTS], watch[POINTS];
    int nbrk, nwatch, mode;
    bool trace, resume, hit;               /* resume : ne pas s'arrêter sur le point où l'on est déjà */
    uint32_t count, frames, illegal;
    uint16_t next, sp, hit_addr, at;
    uint8_t hit_value;
    void (*wr)(void *ud, uint16_t a, uint8_t v);
} d;

static uint8_t peek(const void *ud, uint16_t a) { return squale_peek(ud, a); }

static void watched(void *ud, uint16_t a, uint8_t v)
{
    for (int i = 0; i < d.nwatch; i++) if (d.watch[i] == a) { d.hit = true; d.hit_addr = a; d.hit_value = v; }
    d.wr(ud, a, v);
}

void debug_open(FILE *in, FILE *out, bool interactive)
{
    memset(&d, 0, sizeof d);
    d.in = in;
    d.out = out;
    d.interactive = interactive;
    d.active = true;
    d.stop = 1;
}
void debug_break(void) { d.stop = 1; }
bool debug_active(void) { return d.active; }
bool debug_quit(void) { return d.quit; }

static int code(const squale_t *m, uint16_t pc)
{
    char t[64], hex[16] = "";
    int n = disasm6809(peek, m, pc, t);
    for (int i = 0; i < n; i++) sprintf(hex + 3 * i, "%02X ", squale_peek(m, (uint16_t)(pc + i)));
    fprintf(d.out, "%04X  %-15s %s\n", pc, hex, t);
    return n;
}

static void show(const squale_t *m)
{
    const m6809_t *c = &m->cpu;
    char f[9];
    for (int i = 0; i < 8; i++) f[i] = c->cc & (0x80 >> i) ? "EFHINZVC"[i] : '.';
    f[8] = 0;
    fprintf(d.out, "A=%02X B=%02X DP=%02X X=%04X Y=%04X U=%04X S=%04X CC=%s  image %u, cycle %u%s\n", c->a, c->b, c->dp, c->x, c->y, c->u, c->s, f,
            m->frames, m->frame_pos, c->wait ? ", en attente d'interruption" : "");
    code(m, c->pc);
}

static void help(void)
{
    fputs("s [N]            N instructions (1)          n              une instruction, sous-programmes d'un bloc\n"
          "g [ADR]          continue, jusqu'à ADR       f [N]          N images (1)\n"
          "t N              N instructions affichées    r [REG=VAL]    registres\n"
          "b [ADR]          point d'arrêt, ou liste     w [ADR]        arrêt sur écriture, ou liste\n"
          "bd ADR, wd ADR   retire un point             d [ADR] [N]    désassemble\n"
          "m ADR [N]        mémoire                     e ADR OCTETS   écrit\n"
          "v                EF9365                      k TEXTE        tape au clavier (\\n = Ret)\n"
          "p FICHIER.ppm    copie d'écran               q              quitte\n"
          "Nombres en hexadécimal, sauf N.\n", d.out);
}

static bool hex(const char *s, uint32_t max, uint16_t *v)
{
    char *end;
    if (!s) return false;
    if (*s == '$') s++;
    unsigned long n = strtoul(s, &end, 16);
    if (end == s || *end || n > max || *s == '-' || *s == '+') return false;
    *v = (uint16_t)n;
    return true;
}
static bool count(const char *s, uint32_t def, uint32_t *n)
{
    char *end;
    *n = def;
    if (!s) return true;
    unsigned long v = strtoul(s, &end, 10);
    if (end == s || *end || !v || v > 100000000 || *s == '-') return false;
    *n = (uint32_t)v;
    return true;
}

static bool set_reg(m6809_t *c, char *s)
{
    char *v = strchr(s, '=');
    uint16_t x;
    if (!v) return false;
    *v++ = 0;
    static const char *const n[] = {"A", "B", "DP", "CC", "X", "Y", "U", "S", "PC"};
    for (int i = 0; i < 9; i++) if (!strcmp(s, n[i])) {
        if (!hex(v, i < 4 ? 0xFF : 0xFFFF, &x)) return false;
        uint8_t *r8[] = {&c->a, &c->b, &c->dp, &c->cc};
        uint16_t *r16[] = {&c->x, &c->y, &c->u, &c->s, &c->pc};
        if (i < 4) *r8[i] = (uint8_t)x; else *r16[i - 4] = x;
        return true;
    }
    return false;
}

/* point d'arrêt ou de surveillance : ajoute, retire ou montre la liste */
static bool point(const char *a, uint16_t *t, int *n, bool del, const char *what)
{
    uint16_t v;
    if (!a && !del) {
        fprintf(d.out, "%s :", what);
        for (int i = 0; i < *n; i++) fprintf(d.out, " %04X", t[i]);
        fputs(*n ? "\n" : " aucun\n", d.out);
        return true;
    }
    if (!hex(a, 0xFFFF, &v)) return false;
    int i = 0;
    while (i < *n && t[i] != v) i++;
    if (del) { if (i == *n) return false; t[i] = t[--*n]; return true; }
    if (i < *n) return true;
    if (*n == POINTS) return false;
    t[(*n)++] = v;
    return true;
}

static void go(int mode) { d.mode = mode; d.resume = true; d.frames = 0; }

/* rend vrai quand la machine doit repartir */
static bool command(squale_t *m, char *line)
{
    char *rest = line + strcspn(line, " \t\r\n"), *a[20] = {0};
    int n = 0;
    if (*rest) *rest++ = 0;
    char text[256];
    snprintf(text, sizeof text, "%s", rest);
    for (char *p = strtok(rest, " \t\r\n"); p && n < 20; p = strtok(NULL, " \t\r\n")) a[n++] = p;
    uint16_t v;
    uint32_t k;
    bool ok = true;
    if (!*line) return false;
    if (!strcmp(line, "q")) { d.quit = true; return true; }
    if (!strcmp(line, "?") || !strcmp(line, "h")) help();
    else if (!strcmp(line, "s") || !strcmp(line, "t")) {
        if ((ok = count(a[0], 1, &d.count))) { d.trace = *line == 't'; go(STEP); return true; }
    } else if (!strcmp(line, "f")) {
        if ((ok = count(a[0], 1, &d.count))) { go(FRAMES); return true; }
    } else if (!strcmp(line, "n")) {
        char t[64];
        d.next = (uint16_t)(m->cpu.pc + disasm6809(peek, m, m->cpu.pc, t));
        d.sp = m->cpu.s;
        d.count = 1;
        go(!strncmp(t, "JSR", 3) || !strncmp(t, "BSR", 3) || !strncmp(t, "LBSR", 4) || !strncmp(t, "SWI", 3) ? OVER : STEP);
        return true;
    } else if (!strcmp(line, "g")) {
        ok = !a[0] || hex(a[0], 0xFFFF, &d.next);
        if (ok) { go(a[0] ? OVER : RUN); d.sp = 0; return true; }
    } else if (!strcmp(line, "r")) {
        if (a[0]) ok = set_reg(&m->cpu, a[0]);
        if (ok) show(m);
    } else if (!strcmp(line, "b")) ok = point(a[0], d.brk, &d.nbrk, false, "Points d'arrêt");
    else if (!strcmp(line, "w")) ok = point(a[0], d.watch, &d.nwatch, false, "Écritures surveillées");
    else if (!strcmp(line, "bd")) ok = point(a[0], d.brk, &d.nbrk, true, "");
    else if (!strcmp(line, "wd")) ok = point(a[0], d.watch, &d.nwatch, true, "");
    else if (!strcmp(line, "d")) {
        v = d.at ? d.at : m->cpu.pc;
        if ((ok = (!a[0] || hex(a[0], 0xFFFF, &v)) && count(a[1], 10, &k)))
            for (; k; k--) v = (uint16_t)(v + code(m, v));
        d.at = v;
    } else if (!strcmp(line, "m")) {
        if ((ok = hex(a[0], 0xFFFF, &v) && count(a[1], 64, &k)))
            for (uint32_t i = 0; i < k; i += 16) {
                fprintf(d.out, "%04X ", (uint16_t)(v + i));
                for (uint32_t j = i; j < i + 16; j++) if (j < k) fprintf(d.out, " %02X", squale_peek(m, (uint16_t)(v + j))); else fputs("   ", d.out);
                fputs("  ", d.out);
                for (uint32_t j = i; j < i + 16 && j < k; j++) { uint8_t c = squale_peek(m, (uint16_t)(v + j)); fputc(c >= 32 && c < 127 ? c : '.', d.out); }
                fputc('\n', d.out);
            }
    } else if (!strcmp(line, "e")) {
        uint16_t b[20];
        ok = n > 1 && hex(a[0], 0xFFFF, &v);
        for (int i = 1; ok && i < n; i++) ok = hex(a[i], 0xFF, &b[i]);
        for (int i = 1; ok && i < n; i++) d.wr(m, (uint16_t)(v + i - 1), (uint8_t)b[i]);
    } else if (!strcmp(line, "v")) {
        fputs("EF9365 :", d.out);
        for (int i = 0; i < 14; i++) if (i != 4 && i != 6) fprintf(d.out, " %X=%02X", i, ef_peek(&m->gdp, i));
        fprintf(d.out, "\nligne %u, couleur %X, REG1=%02X\n", m->gdp.tick / EF_LINE + 1, m->gdp.color, m->reg1);
    } else if (!strcmp(line, "k")) {
        text[strcspn(text, "\r\n")] = 0;
        for (char *p = text; (p = strstr(p, "\\n"));) { *p = '\n'; memmove(p + 1, p + 2, strlen(p + 2) + 1); }
        ok = *text && squale_type(m, text);
    } else if (!strcmp(line, "p")) ok = a[0] && squale_screenshot(m, a[0]);
    else ok = false;
    if (!ok) fputs("Commande refusée ; ? pour l'aide\n", d.out);
    return false;
}

static void prompt(squale_t *m, const char *why)
{
    char line[256];
    if (why) fprintf(d.out, "%s\n", why);
    show(m);
    d.at = 0;
    d.stop = 0;
    d.trace = false;
    do {
        if (d.interactive) fputs("> ", d.out);
        fflush(d.out);
        if (!fgets(line, sizeof line, d.in)) { d.quit = true; return; }
    } while (!command(m, line));
    d.illegal = m->cpu.illegal;
    d.hit = false;
}

static const char *stopped(const squale_t *m)
{
    static char t[80];
    const m6809_t *c = &m->cpu;
    if (d.stop) return "Arrêt";
    if (d.hit) { snprintf(t, sizeof t, "Écriture de %02X en %04X", d.hit_value, d.hit_addr); return t; }
    if (c->illegal != d.illegal) return "Code inconnu du 6809";
    if (d.resume) { d.resume = false; return NULL; }
    if (c->wait) return NULL;
    for (int i = 0; i < d.nbrk; i++) if (d.brk[i] == c->pc) return "Point d'arrêt";
    if (d.mode == STEP && !d.count) return "";
    if (d.mode == OVER && c->pc == d.next && c->s >= d.sp) return "";
    return NULL;
}

void debug_frame(squale_t *m)
{
    if (!d.wr) { d.wr = m->cpu.wr; m->cpu.wr = watched; }
    type_tick(m);
    while (m->frame_pos < FRAME_CYCLES) {
        const char *why = stopped(m);
        if (why) {
            prompt(m, *why ? why : NULL);
            if (d.quit) return;
            d.resume = false;
        }
        if (d.trace) show(m);
        squale_step(m);
        if (d.mode == STEP && d.count) d.count--;
    }
    m->frame_pos -= FRAME_CYCLES;
    m->frames++;
    if (d.mode == FRAMES && !--d.count) d.stop = 1;
    if (d.mode != FRAMES && !d.interactive && ++d.frames == QUIET_FRAMES) { fputs("Une minute sans arrêt\n", d.out); d.stop = 1; }
}
