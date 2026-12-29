/* SPDX-License-Identifier: EUPL-1.2 */
#include "disk.h"
#include "systeme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

disk_t *disk_blank(void) { return calloc(1, sizeof(disk_t)); }

void disk_free(disk_t *d)
{
    if (!d) return;
    for (int c = 0; c < DISK_TRACKS; c++) for (int h = 0; h < 2; h++) free(d->t[c][h]);
    free(d->path);
    free(d);
}

bool disk_same(const disk_t *a, const disk_t *b)
{
    for (int i = 0; i < DISK_TRACKS * 2; i++) {
        const track_t *t = a->t[i / 2][i % 2], *u = b->t[i / 2][i % 2];
        int n = t ? t->count : 0;
        if (n != (u ? u->count : 0) || (n && t->dd != u->dd)) return false;
        for (int k = 0; k < n; k++) {
            const sector_t *s = &t->s[k], *v = &u->s[k];
            if (s->c != v->c || s->h != v->h || s->r != v->r || s->n != v->n || s->deleted != v->deleted || s->bad != v->bad ||
                memcmp(s->data, v->data, 128u << s->n)) return false;
        }
    }
    return true;
}

track_t *disk_track(disk_t *d, int c, int h, bool dd)
{
    if (c < 0 || c >= DISK_TRACKS) return NULL;
    free(d->t[c][h]);
    track_t *t = d->t[c][h] = calloc(1, sizeof(track_t));
    if (t) t->dd = dd;
    return t;
}

/* ---------- .dsk : secteurs de 256 octets, numérotés de 1 à S, la seconde moitié sur la face 1 ---------- */

static bool put_track(disk_t *d, int c, int total, bool two, bool dd, const uint8_t *p)
{
    int side = two ? total / 2 : total;
    if (side > TRACK_SECTORS || (two && total % 2)) return false;
    for (int h = 0; h <= two; h++) {
        track_t *t = disk_track(d, c, h, dd);
        if (!t) return false;
        t->count = (uint8_t)side;
        for (int i = 0; i < side; i++, p += 256) {
            t->s[i] = (sector_t){.c = (uint8_t)c, .h = (uint8_t)h, .r = (uint8_t)(h * side + i + 1), .n = 1};
            memcpy(t->s[i].data, p, 256);
        }
    }
    return true;
}

/* La géométrie vient du secteur d'information de FLEX (piste 0, secteur 3) : dernière piste en $26, secteurs par piste en $27.
 * La piste 0, souvent en simple densité, peut avoir moins de secteurs que les autres. */
static bool load_dsk(disk_t *d, const uint8_t *p, size_t n)
{
    if (n % 256 || n < 3 * 256) return false;
    int all = (int)(n / 256), last = p[0x226], per = p[0x227], first = all - last * per;
    if (per && first > per && all % per == 0) {       /* pistes non annoncées, vues sur une disquette d'époque : gardées */
        last = all / per - 1;
        first = per;
    }
    if (!last || last >= DISK_TRACKS || !per || first < 3 || first > per) return false;
    bool two = per > 18;                   /* 18 secteurs de 256 octets au plus par face, en double densité */
    if (!put_track(d, 0, first, two, first == per && per > (two ? 20 : 10), p)) return false;
    for (int c = 1; c <= last; c++)
        if (!put_track(d, c, per, two, per > (two ? 20 : 10), p + (size_t)(first + (c - 1) * per) * 256)) return false;
    return true;
}

static int sorted(const disk_t *d, int c, const sector_t *out[2 * TRACK_SECTORS])        /* 0 : piste hors du format .dsk */
{
    int n = 0;
    for (int h = 0; h < 2; h++) n += d->t[c][h] ? d->t[c][h]->count : 0;
    for (int i = 0; i < n; i++) out[i] = NULL;
    for (int h = 0; h < 2; h++)
        for (int i = 0; d->t[c][h] && i < d->t[c][h]->count; i++) {
            const sector_t *s = &d->t[c][h]->s[i];
            if (s->n != 1 || s->c != c || !s->r || s->r > n || out[s->r - 1] || s->bad || s->deleted) return 0;
            if (h != (d->t[c][1] && s->r > n / 2)) return 0;
            out[s->r - 1] = s;
        }
    return n;
}

bool disk_dsk_ok(const disk_t *d)          /* relu par load_dsk, le fichier doit donner la même disquette */
{
    const sector_t *s[2 * TRACK_SECTORS];
    int first = sorted(d, 0, s), last = 0;
    if (first < 3) return false;
    int max = s[2]->data[0x26], per = s[2]->data[0x27];
    for (int c = 1; c < DISK_TRACKS; c++) {
        int n = sorted(d, c, s);
        if (n) { if (last != c - 1 || n != per) return false; last = c; }
        else if (d->t[c][0] || d->t[c][1]) return false;
    }
    bool two = d->t[0][1] != NULL;
    return last && last == max && first <= per && two == (per > 18);
}

static bool save_dsk(const disk_t *d, FILE *f)
{
    const sector_t *s[2 * TRACK_SECTORS];
    for (int c = 0; c < DISK_TRACKS; c++)
        for (int i = 0, n = sorted(d, c, s); i < n; i++) if (fwrite(s[i]->data, 1, 256, f) != 256) return false;
    return true;
}

/* ---------- .imd ---------- */

static bool load_imd(disk_t *d, const uint8_t *p, size_t n)
{
    size_t i = 0;
    while (i < n && p[i] != 0x1A) i++;
    if (i++ >= n) return false;
    while (i < n) {
        if (n - i < 5) return false;
        int mode = p[i], c = p[i + 1], h = p[i + 2], count = p[i + 3], size = p[i + 4];
        i += 5;
        if (!count) continue;              /* piste non formatée ; HxC y met un mode hors norme (130) */
        if (mode > 5 || c >= DISK_TRACKS || (h & 0x3E) || count > TRACK_SECTORS || (size > 3 && size != 0xFF)) return false;
        size_t ids = (size_t)count * (1u + !!(h & 0x80) + !!(h & 0x40)), maps = ids + (size == 0xFF ? 2u * (size_t)count : 0);
        if (n - i < maps) return false;
        const uint8_t *r = p + i, *cyl = h & 0x80 ? r + count : NULL, *head = h & 0x40 ? r + count * (cyl ? 2 : 1) : NULL, *sizes = r + ids;
        i += maps;
        track_t *t = disk_track(d, c, h & 1, mode > 2);
        if (!t) return false;
        t->count = (uint8_t)count;
        for (int k = 0; k < count; k++) {
            if (i >= n) return false;
            int type = p[i++], code = size;
            if (size == 0xFF) { int l = sizes[2 * k] | sizes[2 * k + 1] << 8; for (code = 0; code < 4 && 128 << code != l; code++) { } }
            if (code > 3) return false;
            size_t len = 128u << code, want = !type ? 0 : type & 1 ? len : 1;
            sector_t *s = &t->s[k];
            *s = (sector_t){.c = cyl ? cyl[k] : (uint8_t)c, .h = head ? head[k] : (uint8_t)(h & 1), .r = r[k], .n = (uint8_t)code};
            if (type > 8 || n - i < want) return false;
            if (!type) { s->bad = true; continue; }
            s->deleted = (type - 1) / 2 & 1;
            s->bad = type > 4;
            if (type & 1) memcpy(s->data, p + i, len); else memset(s->data, p[i], len);
            i += want;
        }
    }
    return true;
}

static bool save_imd(const disk_t *d, FILE *f)
{
    fputs("IMD 1.18: 01/01/1985 00:00:00\r\nPhosquale\r\n\x1A", f);
    for (int c = 0; c < DISK_TRACKS; c++)
        for (int h = 0; h < 2; h++) {
            const track_t *t = d->t[c][h];
            if (!t) continue;
            bool mixed = false;
            for (int i = 1; i < t->count; i++) mixed |= t->s[i].n != t->s[0].n;
            uint8_t head[5] = {t->dd ? 5 : 2, (uint8_t)c, (uint8_t)(h | 0xC0), t->count, mixed ? 0xFF : t->count ? t->s[0].n : 0};
            fwrite(head, 1, 5, f);
            for (int m = 0; m < 3; m++)
                for (int i = 0; i < t->count; i++) fputc(!m ? t->s[i].r : m == 1 ? t->s[i].c : t->s[i].h, f);
            for (int i = 0; mixed && i < t->count; i++) { int l = 128 << t->s[i].n; fputc(l & 255, f); fputc(l >> 8, f); }
            for (int i = 0; i < t->count; i++) {
                const sector_t *s = &t->s[i];
                fputc(1 + 2 * s->deleted + 4 * s->bad, f);
                fwrite(s->data, 1, 128u << s->n, f);
            }
        }
    return !ferror(f);
}

/* ---------- fichiers ---------- */

disk_t *disk_open(const char *path)
{
    enum { MAX = 4 << 20 };
    FILE *f = fopen(path, "rb");
    uint8_t *p = malloc(MAX);
    size_t n = f && p ? fread(p, 1, MAX, f) : 0;
    if (f) fclose(f);
    disk_t *d = n && n < MAX ? disk_blank() : NULL;
    if (d && !(n > 4 && !memcmp(p, "IMD ", 4) ? load_imd(d, p, n) : load_dsk(d, p, n))) { disk_free(d); d = NULL; }
    if (d) {
        d->path = strdup(path);
        f = fopen(path, "r+b");            /* fichier en lecture seule : disquette protégée */
        d->protect = !f;
        if (f) fclose(f);
    }
    free(p);
    return d;
}

bool disk_save(disk_t *d, const char *path)
{
    size_t n = strlen(path);
    bool dsk = n > 4 && !strcasecmp(path + n - 4, ".dsk");
    if (dsk && !disk_dsk_ok(d)) return false;
    char *tmp = malloc(n + 5);             /* l'ancien fichier reste entier si l'écriture échoue */
    if (!tmp) return false;
    memcpy(tmp, path, n);
    memcpy(tmp + n, ".tmp", 5);
    FILE *f = fopen(tmp, "wb");
    bool ok = f && (dsk ? save_dsk(d, f) : save_imd(d, f));
    if (f && fclose(f)) ok = false;
    if (ok) ok = system_replace(tmp, path);
    if (f && !ok) remove(tmp);
    free(tmp);
    if (ok) d->dirty = false;
    return ok;
}
