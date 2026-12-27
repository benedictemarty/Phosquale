/* SPDX-License-Identifier: EUPL-1.2 */
/* PNG en palette de 8 bits ; compression à codes fixes, répétitions cherchées dans la ligne et sur la ligne du dessus. */
#include "printer.h"
#include "squale.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint8_t *d; size_t n, cap; uint32_t acc; int bits; bool ok; } out_t;

static void byte(out_t *o, uint8_t v)
{
    if (o->n == o->cap) {
        size_t cap = o->cap ? o->cap * 2 : 65536;
        uint8_t *d = o->ok ? realloc(o->d, cap) : NULL;
        if (!d) { o->ok = false; return; }
        o->d = d;
        o->cap = cap;
    }
    o->d[o->n++] = v;
}

static void bits(out_t *o, uint32_t v, int n)               /* poids faible d'abord */
{
    o->acc |= v << o->bits;
    for (o->bits += n; o->bits >= 8; o->bits -= 8, o->acc >>= 8) byte(o, (uint8_t)o->acc);
}

static void code(out_t *o, uint32_t v, int n)               /* code de Huffman : poids fort d'abord */
{
    uint32_t r = 0;
    for (int i = 0; i < n; i++) r |= (v >> i & 1) << (n - 1 - i);
    bits(o, r, n);
}

static void symbol(out_t *o, int s)
{
    if (s < 144) code(o, 0x30u + (uint32_t)s, 8);
    else if (s < 256) code(o, 0x190u + (uint32_t)s - 144, 9);
    else if (s < 280) code(o, (uint32_t)s - 256, 7);
    else code(o, 0xC0u + (uint32_t)s - 280, 8);
}

static void repeat(out_t *o, int len, int dist)             /* 3 à 258, 1 à 32768 */
{
    if (len == 258) symbol(o, 285);
    else {
        int l = len - 3, e = 0;
        while (l >> e >= 8) e++;
        symbol(o, 257 + 4 * e + (l >> e));
        bits(o, (uint32_t)(l & ((1 << e) - 1)), e);
    }
    int d = dist - 1, e = 0;
    while (d >> e >= 4) e++;
    code(o, (uint32_t)(2 * e + (d >> e)), 5);
    bits(o, (uint32_t)(d & ((1 << e) - 1)), e);
}

static void be32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (24 - 8 * i)); }

static bool chunk(FILE *f, const char *type, const uint8_t *d, size_t n)
{
    uint8_t len[4], crc[4], *b = malloc(n + 4);
    if (!b) return false;
    memcpy(b, type, 4);
    if (n) memcpy(b + 4, d, n);
    be32(len, (uint32_t)n);
    be32(crc, crc32_of(b, n + 4));
    bool ok = fwrite(len, 1, 4, f) == 4 && fwrite(b, 1, n + 4, f) == n + 4 && fwrite(crc, 1, 4, f) == 4;
    free(b);
    return ok;
}

bool png_write(const char *path, const uint8_t *px, int w, int h, const uint8_t (*pal)[3], int colors, uint32_t ppm)
{
    size_t row = (size_t)w + 1, n = row * (size_t)h;
    uint8_t *raw = malloc(n), end[4], head[13] = {0}, phys[9] = {0};
    out_t o = {.ok = true};
    if (!raw) return false;
    for (int y = 0; y < h; y++) { raw[row * (size_t)y] = 0; memcpy(raw + row * (size_t)y + 1, px + (size_t)y * (size_t)w, (size_t)w); }
    byte(&o, 0x78); byte(&o, 0x01);
    bits(&o, 3, 3);
    for (size_t i = 0; i < n;) {
        size_t best = 0, dist = 0, try[2] = {1, row};
        for (int k = 0; k < 2; k++) {
            size_t l = 0;
            if (try[k] > i || try[k] > 32768) continue;
            while (l < 258 && i + l < n && raw[i + l] == raw[i + l - try[k]]) l++;
            if (l > best) { best = l; dist = try[k]; }
        }
        if (best >= 3) { repeat(&o, (int)best, (int)dist); i += best; }
        else symbol(&o, raw[i++]);
    }
    symbol(&o, 256);
    if (o.bits) bits(&o, 0, 8 - o.bits);
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < n; i++) { a = (a + raw[i]) % 65521; b = (b + a) % 65521; }
    be32(end, b << 16 | a);
    for (int i = 0; i < 4; i++) byte(&o, end[i]);
    free(raw);
    be32(head, (uint32_t)w); be32(head + 4, (uint32_t)h); head[8] = 8; head[9] = 3;
    be32(phys, ppm); be32(phys + 4, ppm); phys[8] = 1;
    FILE *f = o.ok ? fopen(path, "wb") : NULL;
    bool ok = f && fwrite("\x89PNG\r\n\x1a\n", 1, 8, f) == 8 && chunk(f, "IHDR", head, 13) && chunk(f, "PLTE", pal[0], (size_t)colors * 3) &&
              chunk(f, "pHYs", phys, 9) && chunk(f, "IDAT", o.d, o.n) && chunk(f, "IEND", NULL, 0);
    if (f && fclose(f)) ok = false;
    free(o.d);
    return ok;
}
