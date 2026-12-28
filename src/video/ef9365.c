/* SPDX-License-Identifier: EUPL-1.2 */
#include "ef9365.h"
#include "font5x7.h"
#include <stdlib.h>
#include <string.h>

enum { R_CMD, R_CTRL1, R_CTRL2, R_CSIZE, R_DX = 5, R_DY = 7, R_XH, R_XL, R_YH, R_YL, R_XLP, R_YLP };
#define BLACK 15                           /* la gomme et l'effacement mettent les quatre plans à 1 */

static int getx(const ef9365_t *e) { return (e->reg[R_XH] & 15) << 8 | e->reg[R_XL]; }
static int gety(const ef9365_t *e) { return (e->reg[R_YH] & 15) << 8 | e->reg[R_YL]; }
static void setx(ef9365_t *e, int v) { e->reg[R_XH] = v >> 8 & 15; e->reg[R_XL] = v & 255; }
static void sety(ef9365_t *e, int v) { e->reg[R_YH] = v >> 8 & 15; e->reg[R_YL] = v & 255; }

static void plot(ef9365_t *e, int x, int y)
{
    x &= 0xFFF;
    y &= 0xFFF;
    if (!(e->reg[R_CTRL1] & 1)) return;                          /* plume levée */
    if (!(e->reg[R_CTRL1] & 8) && (x > 255 || y > 255)) return;  /* hors de l'écran, sauf en écran cyclique */
    e->vram[(255 - (y & 255)) << 8 | (x & 255)] = e->reg[R_CTRL1] & 2 ? e->color : BLACK;
}

static uint32_t vector(ef9365_t *e, int dx, int dy)
{
    /* longueurs alternées, tracé puis blanc */
    static const uint8_t type[4][4] = {{0}, {2, 2, 2, 2}, {4, 4, 4, 4}, {10, 2, 2, 2}};
    const uint8_t *t = type[e->reg[R_CTRL2] & 3];
    int x = getx(e), y = gety(e), ax = abs(dx), ay = abs(dy), n = ax > ay ? ax : ay, small = ax > ay ? ay : ax;
    int err = 2 * small - n, seg = 0, left = t[0];
    for (int i = 0; i <= n; i++) {
        if (!(seg & 1)) plot(e, x, y);
        if (left && !--left) { seg = (seg + 1) & 3; left = t[seg]; }
        if (i == n) break;
        bool both = err > 0;
        err += both ? 2 * (small - n) : 2 * small;
        if (ax > ay || both) x += dx > 0 ? 1 : dx < 0 ? -1 : 0;
        if (ax <= ay || both) y += dy > 0 ? 1 : dy < 0 ? -1 : 0;
    }
    setx(e, x);
    sety(e, y);
    return (uint32_t)n + 1;
}

static uint32_t direction(ef9365_t *e, int code, int dx, int dy)
{
    static const int8_t sx[8] = {1, 1, 0, -1, 0, 1, -1, -1}, sy[8] = {0, 1, 1, 1, -1, -1, 0, -1};
    return vector(e, sx[code] * dx, sy[code] * dy);
}

/* c < 0 : pavé plein */
static uint32_t character(ef9365_t *e, int c, int w, int h)
{
    int x0 = getx(e), y0 = gety(e), p = e->reg[R_CSIZE] >> 4, q = e->reg[R_CSIZE] & 15;
    bool tilt = e->reg[R_CTRL2] & 4, vertical = e->reg[R_CTRL2] & 8;
    if (!p) p = 16;
    if (!q) q = 16;
    for (int row = 0; row < h; row++)
        for (int col = 0; col < w; col++) {
            int bit = row * 5 + col;
            if (c >= 0 && !(e->charset[c * 5 + (bit >> 3)] & (0x80 >> (bit & 7)))) continue;
            for (int j = 0; j < q; j++)
                for (int i = 0; i < p; i++) {
                    int up = (h - 1 - row) * q + j, along = col * p + i;
                    if (tilt) along += up;
                    if (vertical) plot(e, x0 - up, y0 + along);
                    else plot(e, x0 + along, y0 + up);
                }
        }
    if (w == 5) w++;                                             /* colonne d'espacement, absente du pavé 4 x 4 */
    if (vertical) sety(e, y0 + w * p);
    else setx(e, x0 + w * p);
    return (uint32_t)(w * p * h * q);
}

/* attend le début de l'affichage, puis dure une image */
static void fill(ef9365_t *e, uint8_t v) { memset(e->vram, v, sizeof e->vram); e->frames = 2; }

static void command(ef9365_t *e, uint8_t v)
{
    uint32_t t = 0;
    e->frames = 0;
    e->start = 1;                                                /* synchronisation, puis deux périodes de préparation des tracés */
    if (v >= 0x80) t = direction(e, v & 7, v >> 5 & 3, v >> 3 & 3);
    else if (v >= 0x20) t = character(e, v - 0x20, 5, 8);
    else if (v >= 0x10) {
        int dx = e->reg[R_DX], dy = e->reg[R_DY];
        if (v & 8) dx = dy = dx > dy ? dx : dy;                  /* directions spéciales */
        t = direction(e, v & 7, dx, dy);
    } else switch (v) {
        case 0x0: e->reg[R_CTRL1] |= 2; break;
        case 0x1: e->reg[R_CTRL1] &= (uint8_t)~2; break;
        case 0x2: e->reg[R_CTRL1] |= 1; break;
        case 0x3: e->reg[R_CTRL1] &= (uint8_t)~1; break;
        case 0x4: fill(e, BLACK); break;
        case 0x5: setx(e, 0); sety(e, 0); break;
        case 0x6: setx(e, 0); sety(e, 0); fill(e, BLACK); break;
        case 0x7: memset(e->reg, 0, R_XLP); e->reg[R_CSIZE] = 0x11; fill(e, BLACK); break;
        case 0x8: case 0x9: e->lp = 1; e->lp_white = v == 8; break;
        case 0xA: t = character(e, -1, 5, 8); break;
        case 0xB: t = character(e, -1, 4, 4); break;
        case 0xC: fill(e, e->reg[R_CTRL1] & 2 ? e->color : BLACK); break;
        case 0xD: setx(e, 0); break;
        case 0xE: sety(e, 0); break;
        case 0xF:
            for (int i = 0; i < 4; i++) e->latch[i] = e->vram[(255 - (gety(e) & 255)) << 8 | (getx(e) & 0xFC) | i];
            t = 1;                                               /* le premier cycle libre */
            break;
        default: break;
        }
    if (t && v != 0x0F) e->start = 3;
    e->busy = t;
}

void ef_reset(ef9365_t *e)
{
    memset(e->reg, 0, sizeof e->reg);
    memset(e->latch, 0, sizeof e->latch);
    memset(e->vram, BLACK, sizeof e->vram);
    memset(e->seen, BLACK, sizeof e->seen);
    e->irq = 0;
    e->busy = e->start = e->frames = e->tick = 0;
    e->lp = 0;
    e->lp_at = 0;
}

static bool visible(uint32_t line) { return line - EF_FIRST < EF_VISIBLE; }
bool ef_ready(const ef9365_t *e) { return !(e->start | e->busy | e->frames); }

/* Cycle laissé au tracé ? 64 périodes de chaque ligne vont à l'affichage, ou au rafraîchissement : 4 lignes sur 16,
 * hors de l'affichage seulement, sauf en écriture rapide (bit 2 de CTRL1), qui supprime l'affichage. */
static bool available(const ef9365_t *e)
{
    uint32_t line = e->tick / EF_LINE, t = e->tick % EF_LINE;
    if (t < 32 || t >= 96) return true;
    if (visible(line) && !(e->reg[R_CTRL1] & 4)) return false;
    return line < 9 || line > 300 || ((line - 9) & 12);
}

/* ---------- crayon lumineux ---------- */

/* Assez lumineux pour le crayon ? Seuil supposé, un quart du blanc : écarte le noir, les bleus, le rouge et le magenta sombres. */
static bool lit(uint8_t c) { return !(c & 2) || !(c & 12); }

/* Le crayon voit une petite tache : à défaut du point visé, le plus proche à deux points près. */
static uint32_t beam(const ef9365_t *e)
{
    if (!e->pen || (e->reg[R_CTRL1] & 4)) return 0;              /* écarté, ou affichage supprimé */
    int x = (e->pen - 1) & 255, y = (e->pen - 1) >> 8 & 255, best = 9, bx = x, by = y;
    for (int j = -2; j <= 2 && !e->lp_white; j++)
        for (int i = -2; i <= 2; i++) {
            int d = i * i + j * j, u = x + i, v = y + j;
            if (d < best && u >= 0 && u < 256 && v >= 0 && v < 256 && lit(e->vram[v << 8 | u])) { best = d; bx = u; by = v; }
        }
    if (best == 9 && !e->lp_white) return 0;
    return (EF_FIRST + (uint32_t)by) * EF_LINE + 32 + (uint32_t)bx / 4 + 1;      /* vu un cycle après la lecture en mémoire (notice, p. 19) */
}

static void pen_tick(ef9365_t *e)
{
    if (e->lp == 1 && e->tick == EF_LINE * EF_FIRST) { e->lp = 2; e->lp_at = beam(e); return; }
    if (e->lp != 2) return;
    if (e->tick == e->lp_at) {
        e->reg[R_XLP] = (uint8_t)(((e->tick % EF_LINE - 32) & 63) << 2 | 1);     /* bit 0 : point trouvé */
        e->reg[R_YLP] = (uint8_t)(255 - (e->tick / EF_LINE - EF_FIRST));
    } else if (e->tick != EF_LINE * (EF_FIRST + EF_VISIBLE)) return;
    e->lp = 0;
    if (e->reg[R_CTRL1] & 0x10) e->irq |= 0x10;
}

void ef_run(ef9365_t *e, uint32_t ticks)
{
    for (; ticks; ticks--) {
        bool working = !ef_ready(e);
        if (e->start) e->start--;
        else if (e->busy && available(e)) e->busy--;
        e->tick++;
        if (e->lp) pen_tick(e);
        if (e->tick % EF_LINE == 96 && visible(e->tick / EF_LINE)) {
            uint32_t y = (e->tick / EF_LINE - EF_FIRST) << 8;
            memcpy(e->seen + y, e->vram + y, 256);
        }
        if (e->tick == EF_LINE * EF_FIRST && e->frames && !e->start) e->frames--;
        if (e->tick == EF_LINE * (EF_FIRST + EF_VISIBLE) && (e->reg[R_CTRL1] & 0x20)) e->irq |= 0x20;
        if (e->tick == EF_LINE * EF_LINES) e->tick = 0;
        if (working && ef_ready(e) && (e->reg[R_CTRL1] & 0x40)) e->irq |= 0x40;
    }
}

uint8_t ef_peek(const ef9365_t *e, int r)
{
    switch (r) {
    case R_CMD:
        return (uint8_t)((e->lp ? 0 : 1) | (visible(e->tick / EF_LINE) ? 0 : 2) | (ef_ready(e) ? 4 : 0) |
                         (getx(e) > 255 || gety(e) > 255 ? 8 : 0) | e->irq | (e->irq ? 0x80 : 0));
    case R_CTRL1: return e->reg[r] & 0x7F;
    case R_CTRL2: case R_XH: case R_YH: return e->reg[r] & 15;
    case R_CSIZE: case R_DX: case R_DY: case R_XL: case R_YL: case R_XLP: case R_YLP: return e->reg[r];
    default: return 0xFF;
    }
}

uint8_t ef_read(ef9365_t *e, int r)
{
    uint8_t v = ef_peek(e, r);
    if (r == R_CMD) e->irq = 0;
    if (r == R_XLP || r == R_YLP) e->reg[R_XLP] &= 0xFE;
    return v;
}

void ef_write(ef9365_t *e, int r, uint8_t v)
{
    if (r == R_CMD) command(e, v);
    else if (r < R_XLP) e->reg[r] = v;
}

void ef_builtin_charset(ef9365_t *e)
{
    memset(e->charset, 0, sizeof e->charset);
    for (int c = 0; c < 95; c++)
        for (int bit = 0; bit < 35; bit++)
            if (font5x7[c][bit / 5] & (0x10 >> bit % 5)) e->charset[c * 5 + (bit >> 3)] |= (uint8_t)(0x80 >> (bit & 7));
}
