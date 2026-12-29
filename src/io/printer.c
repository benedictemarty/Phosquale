/* SPDX-License-Identifier: EUPL-1.2 */
/* Imprimantes, d'après celles de Phosphector. Limites : docs/ACCURACY.md.
 * Matricielle : x en 1/720 de pouce, y en 1/432, papier à 216 points par pouce. */
#include "printer.h"
#include "font.h"
#include "systeme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

enum { INCH_X = 720, INCH_Y = 432, DPI = 216, SPILL = 64 };

const char *const printer_names[PRN_COUNT] = {"aucune", "texte", "Epson FX-80, MT-80"};
const char *const printer_ids[PRN_COUNT] = {"aucune", "texte", "epson"};
static const uint8_t inks[2][3] = {{255, 255, 255}, {24, 24, 24}};

struct printer {
    int type;
    char path[512], done[540];             /* racine des images ; dernier fichier écrit */
    FILE *text;
    uint8_t last;
    bool dirty, broken;
    int idle, number;                      /* number : 0 tant que la page n'a pas de fichier */

    uint8_t *px;                           /* une couleur par octet */
    int w, h, page;                        /* page : hauteur en points */
    int ink;                               /* dernière ligne encrée */

    int x, y, left, right, line, length, skip;
    int pitch;                             /* largeur d'un caractère, sans le condensé */
    bool condensed, wide, wide_line, bold, strike, italic, under;
    int script, country, mask;             /* script : 0, 1 exposant, 2 indice */
    int tab[32], ntab, vtab[32], nvtab;
    uint8_t esc, arg[8], density[4];       /* esc : 1 après ESC, sinon la commande en cours */
    int narg, need, listed;
    uint32_t data, skipped;                /* octets d'image, ou à sauter */
    int step, two;                         /* two : 9 aiguilles, 2 octets par colonne ; vaut 2 au second */
    bool sparse;                           /* deux points voisins ne peuvent être frappés */
    uint8_t before;
};

int printer_find(const char *id)
{
    for (int i = 0; i < PRN_COUNT; i++) if (!strcmp(id, printer_ids[i])) return i;
    return -1;
}

const char *printer_file(const printer_t *p) { return p->done; }

const uint8_t *printer_paper(const printer_t *p, int *w, int *h) { *w = p->w; *h = p->h; return p->px; }

/* ---------- papier ---------- */

static void pixel(printer_t *p, int x, int y)
{
    if (x < 0 || x >= p->w || y < 0 || y >= p->h) return;
    p->px[(size_t)y * (size_t)p->w + (size_t)x] = 1;
    if (y > p->ink) p->ink = y;
}

static void set_page(printer_t *p, int rows)                 /* hauteur de la page en cours */
{
    uint8_t *n = realloc(p->px, (size_t)(rows + SPILL) * (size_t)p->w);
    if (!n) return;
    if (rows + SPILL > p->h) memset(n + (size_t)p->h * (size_t)p->w, 0, (size_t)(rows + SPILL - p->h) * (size_t)p->w);
    p->px = n;
    p->h = rows + SPILL;
    p->page = rows;
}

static void folder(const char *path)       /* crée le dossier du fichier, sur un niveau */
{
    char d[512];
    snprintf(d, sizeof d, "%s", path);
    char *s = strrchr(d, '/');
    if (s && s > d) { *s = 0; system_folder(d); }
}

static void fail(printer_t *p, const char *path)
{
    fprintf(stderr, "Imprimante : écriture impossible dans %s\n", path);
    p->broken = true;
}

static void save(printer_t *p)
{
    char stem[512];
    if (!p->dirty || p->broken) return;
    snprintf(stem, sizeof stem, "%s", p->path);
    char *dot = strrchr(stem, '.');
    if (dot && (!strcmp(dot, ".png") || !strcmp(dot, ".txt"))) *dot = 0;
    folder(stem);
    if (!p->number)
        do snprintf(p->done, sizeof p->done, "%s-%03d.png", stem, ++p->number); while (!access(p->done, F_OK) && p->number < 9999);
    if (!png_write(p->done, p->px, p->w, p->page, inks, 2, 8504)) fail(p, p->done);
    p->dirty = false;
}

static void next_page(printer_t *p)        /* ce qui dépassait passe en haut de la page suivante */
{
    save(p);
    size_t w = (size_t)p->w;
    bool more = p->ink >= p->page;
    memmove(p->px, p->px + (size_t)p->page * w, SPILL * w);
    memset(p->px + SPILL * w, 0, (size_t)(p->h - SPILL) * w);
    set_page(p, p->length * DPI / INCH_Y);
    p->dirty = more;
    p->y = p->ink = p->number = 0;
}

static void feed(printer_t *p, int units)
{
    p->y += units;
    if (p->y < 0) p->y = 0;
    if (p->y / 2 >= p->page - p->skip * DPI / INCH_Y) next_page(p);
}

/* ---------- caractères des matricielles ---------- */

static void dot(printer_t *p, int x, int y)                  /* point de 0,4 mm, encre comprise */
{
    int px = x * 3 / 10 + DPI / 4, py = y / 2;
    for (int j = 0; j < 4; j++) for (int i = 0; i < 4; i++) if (!((i == 0 || i == 3) && (j == 0 || j == 3))) pixel(p, px + i, py + j);
}

static uint8_t national(const printer_t *p, uint8_t c)       /* vers Latin-1 */
{
    static const char at[] = "#$@[\\]^`{|}~";
    /* Epson : ESC R 0 à 12 (manuel ESC/P) */
    static const char *const epson[13] = {"#$@[\\]^`{|}~", "#$\xE0\xB0\xE7\xA7^`\xE9\xF9\xE8\xA8", "#$\xA7\xC4\xD6\xDC^`\xE4\xF6\xFC\xDF", "\xA3$@[\\]^`{|}~",
        "#$@\xC6\xD8\xC5^`\xE6\xF8\xE5~", "#\xA4\xC9\xC4\xD6\xC5\xDC\xE9\xE4\xF6\xE5\xFC", "#$@\xB0\\\xE9^\xF9\xE0\xF2\xE8\xEC", "P$@\xA1\xD1\xBF^`\xA8\xF1}~",
        "#$@[\xA5]^`{|}~", "#\xA4\xC9\xC6\xD8\xC5\xDC\xE9\xE6\xF8\xE5\xFC", "#$\xC9\xC6\xD8\xC5\xDC\xE9\xE6\xF8\xE5\xFC", "#$\xE1\xA1\xD1\xBF\xE9`\xED\xF1\xF3\xFA", "#$\xE1\xA1\xD1\xBF\xE9\xFC\xED\xF1\xF3\xFA"};
    const char *s = strchr(at, c);
    return !s || !c ? c : (uint8_t)epson[p->country][s - at];
}

static int width(const printer_t *p)
{
    int w = !p->condensed ? p->pitch : p->pitch == 60 ? 36 : 42;
    return p->wide || p->wide_line ? w * 2 : w;
}

static void new_line(printer_t *p) { p->x = p->left; p->wide_line = false; feed(p, p->line); }

static void glyph(printer_t *p, uint8_t c, bool italic)
{
    int w = width(p);
    if (p->x + w > p->right) new_line(p);
    const uint8_t *g = font8[c];
    for (int row = 0; row < 8; row++)
            for (int col = 0; col < 8; col++) {
                if (!(g[row] >> col & 1)) continue;
                int x = p->x + col * w / 8 + (italic ? (7 - row) * w / 40 : 0), y = p->y + (p->script ? row * 3 + (p->script == 2 ? 24 : 0) : row * 6);
                dot(p, x, y);
                if (p->wide || p->wide_line) dot(p, x + w / 16, y);
                if (p->bold) dot(p, x + 6, y);
                if (p->strike) dot(p, x, y + 2);
            }
    if (p->under) for (int x = 0; x < w; x += 6) dot(p, p->x + x, p->y + 48);
    p->x += w;
}

/* ---------- commandes des matricielles ---------- */

static void defaults(printer_t *p)
{
    p->left = 0;
    p->right = 80 * 72;
    p->pitch = 72;
    p->line = INCH_Y / 6;
    p->skip = p->nvtab = 0;
    p->condensed = p->wide = p->wide_line = p->bold = p->strike = p->italic = p->under = false;
    p->script = p->country = 0;
    p->mask = 0xFF;
    for (p->ntab = 0; p->ntab < 32; p->ntab++) p->tab[p->ntab] = (p->ntab + 1) * 8 * 72;
    for (int i = 0; i < 4; i++) p->density[i] = (uint8_t)i;
}

/* octets de paramètres ; -1 : liste croissante */
static int params(uint8_t c)
{
    if (c == 'D' || c == 'B') return -1;
    return strchr("*^:&(", c) ? 3 : strchr("KLYZ?$\\ef", c) ? 2 : strchr("!-3ACJNQRSUWajklmpstxwr %I/i\031b", c) ? 1 : 0;
}

static void image(printer_t *p, int step, bool sparse, int lo, int hi)
{
    p->data = (uint32_t)(lo | hi << 8);
    p->step = step;
    p->sparse = sparse;
    p->two = 0;
    p->before = 0;
}

static void epson_image(printer_t *p, int m, int lo, int hi)
{
    static const uint8_t steps[8] = {12, 6, 6, 3, 9, 10, 8, 5};
    m &= 7;
    image(p, steps[m], m == 2 || m == 3, lo, hi);
}

static void form(printer_t *p, int units)                    /* la position courante devient le haut de page */
{
    if (units <= 0 || units > 22 * INCH_Y) return;
    p->length = units;
    p->skip = 0;
    set_page(p, (p->y + units) * DPI / INCH_Y);
}

static void command(printer_t *p)
{
    uint8_t c = p->esc, *a = p->arg;
    bool on = a[0] & 1;
    p->esc = 0;
    switch (c) {
    case '0': p->line = INCH_Y / 8; return;
    case '1': p->line = 7 * INCH_Y / 72; return;
    case '2': p->line = INCH_Y / 6; return;
    case '3': p->line = a[0] * 2; return;
    case 'A': if (a[0]) p->line = (a[0] & 0x7F) * INCH_Y / 72; return;
    case 'J': feed(p, a[0] * 2); return;
    case 'C':
        if (a[0]) form(p, (a[0] & 0x7F) * p->line);
        else if (p->narg == 1) { p->esc = c; p->need = 2; }  /* ESC C 0 n : en pouces */
        else form(p, a[1] * INCH_Y);
        return;
    case 'N': if (a[0] * p->line < p->length) p->skip = a[0] * p->line; return;
    case 'O': p->skip = 0; return;
    case 'E': p->bold = true; return;
    case 'F': p->bold = false; return;
    case 'G': p->strike = true; return;
    case 'H': p->strike = false; return;
    case '4': p->italic = true; return;
    case '5': p->italic = false; return;
    case '-': p->under = on; return;
    case 'W': p->wide = on; if (!on) p->wide_line = false; return;
    case 'S': p->script = on ? 2 : 1; return;
    case 'T': p->script = 0; return;
    case '@': defaults(p); return;
    case '=': p->mask = 0x7F; return;
    case '#': p->mask = 0xFF; return;
    case 14: p->wide_line = true; return;
    case 15: p->condensed = true; return;
    case 'Q': if (a[0] * width(p) > p->left) p->right = a[0] * width(p) < 80 * 72 ? a[0] * width(p) : 80 * 72; return;
    case 'K': epson_image(p, p->density[0], a[0], a[1]); return;
    case 'L': epson_image(p, p->density[1], a[0], a[1]); return;
    case 'Y': epson_image(p, p->density[2], a[0], a[1]); return;
    case 'Z': epson_image(p, p->density[3], a[0], a[1]); return;
    case '*': epson_image(p, a[0], a[1], a[2]); return;
    case '^': image(p, a[0] & 1 ? 6 : 12, false, a[1], a[2]); p->data *= 2; p->two = 1; return;
    case '?': { const char *k = a[0] ? strchr("KLYZ", a[0]) : NULL; if (k) p->density[k - "KLYZ"] = a[1] & 7; return; }
    case '&': if (a[2] >= a[1]) p->skipped = 12u * (uint32_t)(a[2] - a[1] + 1); return;      /* caractères redéfinis : non rendus */
    case '(': p->skipped = (uint32_t)(a[1] | a[2] << 8); return;
    case 'P': p->pitch = 72; return;
    case 'M': p->pitch = 60; return;
    case 'g': p->pitch = 48; return;
    case 'l': if (a[0] * width(p) < p->right) p->x = p->left = a[0] * width(p); return;
    case 'R': if (a[0] <= 12) p->country = a[0]; return;
    case 'j': feed(p, -a[0] * 2); return;
    case '$': { int x = p->left + (a[0] | a[1] << 8) * 12; if (x < p->right) p->x = x; return; }
    case '\\': { int x = p->x + (int16_t)(a[0] | a[1] << 8) * 6; if (x >= p->left && x < p->right) p->x = x; return; }
    case '!':
        p->pitch = a[0] & 1 ? 60 : 72;
        p->condensed = a[0] & 4; p->bold = a[0] & 8; p->strike = a[0] & 16; p->wide = a[0] & 32; p->italic = a[0] & 64; p->under = a[0] & 128;
        return;
    default: return;
    }
}

static void list(printer_t *p, uint8_t v)                    /* ESC D ou ESC B */
{
    bool h = p->esc == 'D';
    int *t = h ? p->tab : p->vtab, *n = h ? &p->ntab : &p->nvtab;
    if (v <= p->listed || *n == 32) { p->esc = 0; return; }
    p->listed = v;
    t[(*n)++] = v * (h ? width(p) : p->line);
}

static void matrix(printer_t *p, uint8_t v)
{
    if (p->data) {
        p->data--;
        if (p->two == 2) { if (v & 1) dot(p, p->x, p->y + 48); p->two = 1; p->x += p->step; return; }
        if (p->sparse) { v &= (uint8_t)~p->before; p->before = v; }
        if (p->x < p->right) for (int i = 0; i < 8; i++) if (v & 0x80 >> i) dot(p, p->x, p->y + i * 6);
        if (p->two) p->two = 2;
        else p->x += p->step;
        return;
    }
    if (p->skipped) { p->skipped--; return; }
    if (p->esc == 1) {
        p->esc = v;
        p->narg = p->listed = 0;
        memset(p->arg, 0, sizeof p->arg);
        p->need = v ? params(v) : 0;
        if (p->need < 0) *(v == 'D' ? &p->ntab : &p->nvtab) = 0;
        else if (!p->need) command(p);
        return;
    }
    if (p->esc) {
        if (p->need < 0) { list(p, v); return; }
        p->arg[p->narg++] = v;
        if (p->narg >= p->need) command(p);
        return;
    }
    v &= (uint8_t)p->mask;
    bool italic = p->italic;
    if (v >= 0x80 && v < 0xA0) v &= 0x7F;
    switch (v) {
    case 8: if (p->x - width(p) >= p->left) p->x -= width(p); return;
    case 9: for (int i = 0; i < p->ntab; i++) if (p->left + p->tab[i] > p->x) { if (p->left + p->tab[i] < p->right) p->x = p->left + p->tab[i]; break; } return;
    case 10: if (p->last != 13) new_line(p); return;
    case 11: {
        p->x = p->left;
        p->wide_line = false;
        for (int i = 0; i < p->nvtab; i++) if (p->vtab[i] > p->y) { feed(p, p->vtab[i] - p->y); return; }
        if (!p->nvtab) feed(p, p->line);
        else { next_page(p); if (p->vtab[0] > p->y) feed(p, p->vtab[0] - p->y); }
        return;
    }
    case 12: p->x = p->left; p->wide_line = false; next_page(p); return;
    case 13: new_line(p); return;                            /* l'Hector n'envoie pas de LF : avance automatique supposée réglée */
    case 14: p->wide_line = true; return;
    case 15: p->condensed = true; return;
    case 18: p->condensed = false; return;
    case 20: p->wide_line = false; return;
    case 27: p->esc = 1; return;
    default: break;
    }
    if (v < 32 || v == 0x7F || v == 0xFF) return;
    if (v >= 0xA0) { v &= 0x7F; italic = true; }
    glyph(p, national(p, v), italic);
}

/* ---------- commun ---------- */

printer_t *printer_open(int type, const char *path)
{
    if (type == PRN_NONE) return NULL;
    printer_t *p = calloc(1, sizeof *p);
    if (!p) return NULL;
    p->type = type;
    snprintf(p->path, sizeof p->path, "%s", path);
    if (type == PRN_TEXT) return p;
    defaults(p);
    p->length = 11 * INCH_Y;
    p->w = 17 * DPI / 2;
    set_page(p, 11 * DPI);
    if (!p->px) { free(p); return NULL; }
    return p;
}

void printer_byte(printer_t *p, uint8_t v)
{
    if (p->broken) return;
    if (p->type == PRN_TEXT) {
        if (!p->text) {
            folder(p->path);
            if (!(p->text = fopen(p->path, "ab"))) { fail(p, p->path); return; }
            snprintf(p->done, sizeof p->done, "%s", p->path);
        }
        if (!v) return;                    /* temps mort en fin de ligne (SBASIC) */
        /* RC, ou RC et LF, devient une fin de ligne de l'hôte */
        if (v != 10 || p->last != 13) fputc(v == 13 ? 10 : v, p->text);
        if (v == 10 || v == 13) fflush(p->text);
        p->last = v;
        return;
    }
    p->dirty = true;
    p->idle = 0;
    bool binary = p->data || p->skipped || p->esc;           /* un 13 dans une image n'est pas une fin de ligne */
    matrix(p, v);
    p->last = binary ? 0 : v;
}

void printer_frame(printer_t *p) { if (p->dirty && ++p->idle == 50) save(p); }

void printer_close(printer_t *p)
{
    if (!p) return;
    if (p->text) fclose(p->text);
    else save(p);
    free(p->px);
    free(p);
}
