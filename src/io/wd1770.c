/* SPDX-License-Identifier: EUPL-1.2 */
#include "wd1770.h"
#include <string.h>

enum { IDLE, SPIN, STEPPED, SEARCH, READ, WRITE_FIRST, WRITE, ADDRESS, TRACK_FIRST, TRACK };
#define MS 875

static int byte_time(const wd1770_t *f) { return f->dd ? 28 : 56; }         /* 250 ou 125 kbit/s */
static disk_t *disk(const wd1770_t *f) { return f->drive < 0 ? NULL : f->disk[f->drive]; }
static track_t *track(const wd1770_t *f)
{
    disk_t *d = disk(f);
    track_t *t = d ? d->t[f->head[f->drive]][f->side] : NULL;
    return t && t->dd == f->dd && t->count ? t : NULL;    /* autre densité : rien de lisible */
}

static void end(wd1770_t *f, uint8_t flags)
{
    f->status = (uint8_t)((f->status & ~(FDC_BUSY | FDC_DRQ)) | flags);
    f->state = IDLE;
    f->idle = 0;
}

void fdc_reset(wd1770_t *f)
{
    f->status = f->cmd = f->data = f->track = 0;
    f->sector = 1;
    f->dir = 1;
    f->type1 = true;
    f->motor = false;
    f->state = IDLE;
    f->left = f->rot = f->idle = 0;
}

/* ---------- recherche d'un secteur : les secteurs sont répartis également sur le tour ---------- */

static int angle(const track_t *t, int i) { return 2 * MS + i * (FDC_REV / t->count); }

static void search(wd1770_t *f, int state, bool any)
{
    const track_t *t = track(f);
    int best = -1, when = 0;
    for (int i = 0; t && i < t->count; i++) {
        const sector_t *s = &t->s[i];
        if (!any && (s->c != f->track || s->r != f->sector)) continue;
        int d = (angle(t, i) - f->rot + FDC_REV) % FDC_REV;
        if (best < 0 || d < when) { best = i; when = d; }
    }
    f->at = best;
    f->pos = 0;
    f->state = best < 0 ? SEARCH : state;
    if (best < 0) f->left += 5 * FDC_REV;                  /* identification introuvable après cinq tours */
    else f->left += when + byte_time(f) * (state == ADDRESS ? 8 : state == READ ? 60 : 10);
}

/* ---------- commandes ---------- */

static void type1(wd1770_t *f)
{
    static const int rate[4] = {6, 12, 20, 30};
    int steps = 0, target = f->data, op = f->cmd >> 4;
    uint8_t *head = f->drive < 0 ? NULL : &f->head[f->drive];
    if (op < 2) {
        if (op == 0) {                     /* retour en piste 0 */
            if (head) { steps = *head; *head = 0; f->track = 0; }
            else { f->left += 255 * rate[f->cmd & 3] * MS; f->state = STEPPED; f->status |= FDC_RNF; return; }
        } else {
            int d = target - f->track;
            steps = d < 0 ? -d : d;
            f->dir = d < 0 ? -1 : 1;
            if (head) { int h = *head + d; *head = (uint8_t)(h < 0 ? 0 : h >= DISK_TRACKS ? DISK_TRACKS - 1 : h); }
            f->track = (uint8_t)target;
        }
    } else {                               /* un pas : même sens, vers le centre, vers le bord */
        if (op >= 6) f->dir = -1; else if (op >= 4) f->dir = 1;
        steps = 1;
        if (head) { int h = *head + f->dir; *head = (uint8_t)(h < 0 ? 0 : h >= DISK_TRACKS ? DISK_TRACKS - 1 : h); }
        if (f->cmd & 0x10) f->track = (uint8_t)(f->track + f->dir);
    }
    f->left += (steps * rate[f->cmd & 3] + (f->cmd & 4 ? 30 : 0)) * MS;
    f->state = STEPPED;
}

static void start(wd1770_t *f)             /* le moteur tourne */
{
    if (f->type1) { f->status |= FDC_SPUN; type1(f); return; }
    if (f->cmd & 4) f->left += 30 * MS;
    int op = f->cmd >> 4;
    bool writes = op == 10 || op == 11 || op == 15;
    if (writes && (!disk(f) || disk(f)->protect)) { end(f, FDC_WP); return; }
    if (op < 10) search(f, READ, false);
    else if (op < 12) search(f, WRITE_FIRST, false);
    else if (op == 12) search(f, ADDRESS, true);
    else if (op == 15) {
        f->status |= FDC_DRQ;
        f->pos = 0;
        f->state = TRACK_FIRST;
        f->left += FDC_REV - f->rot;
    } else { f->state = SEARCH; f->left += FDC_REV; }      /* lecture de piste : absente, rend « introuvable » */
}

static void command(wd1770_t *f, uint8_t v)
{
    if ((v & 0xF0) == 0xD0) {              /* interruption forcée */
        if (f->status & FDC_BUSY) end(f, 0);
        else f->type1 = true, f->status = 0;
        return;
    }
    if (f->status & FDC_BUSY) return;
    f->cmd = v;
    f->type1 = v < 0x80;
    f->status = FDC_BUSY;
    f->state = SPIN;
    f->left = !(v & 8) && !f->motor ? 6 * FDC_REV : 32;    /* bit 3 à 0 : attend six tours si le moteur était arrêté */
    f->motor = true;
    f->idle = 0;
}

/* ---------- formatage : relit ce que le programme a écrit sur la piste ---------- */

static void format(wd1770_t *f)
{
    disk_t *d = disk(f);
    track_t *t = disk_track(d, f->head[f->drive], f->side, f->dd);
    const uint8_t *p = f->raw;
    int n = f->pos;
    d->dirty = true;
    for (int i = 0; t && i + 5 < n && t->count < TRACK_SECTORS; i++) {
        if (p[i] != 0xFE || (f->dd && (!i || p[i - 1] != 0xF5))) continue;
        sector_t s = {.c = p[i + 1], .h = p[i + 2], .r = p[i + 3], .n = p[i + 4] & 3};
        if (p[i + 5] != 0xF7) continue;                    /* identification sans contrôle : illisible */
        int k = i + 6, size = 128 << s.n, lim = k + (f->dd ? 43 : 30);
        while (k < n && k <= lim && !((p[k] == 0xFB || p[k] == 0xF8) && (!f->dd || p[k - 1] == 0xF5))) k++;
        if (k >= n || k > lim || k + 1 + size >= n) continue;
        s.deleted = p[k] == 0xF8;
        memcpy(s.data, p + k + 1, (size_t)size);
        s.bad = p[k + 1 + size] != 0xF7;
        t->s[t->count++] = s;
        i = k + size;
    }
}

/* ---------- déroulement ---------- */

static void next(wd1770_t *f)
{
    track_t *t = track(f);
    sector_t *s = t && f->at >= 0 && f->at < t->count ? &t->s[f->at] : NULL;
    int size = s ? 128 << s->n : 0;
    if ((f->state == READ || f->state == WRITE || f->state == WRITE_FIRST || f->state == ADDRESS) && !s) { end(f, FDC_RNF); return; }
    switch (f->state) {
    case SPIN: start(f); break;
    case STEPPED:
        if (f->cmd & 4) {                  /* vérification : une identification de la piste attendue */
            bool ok = false;
            for (int i = 0; t && i < t->count; i++) ok |= t->s[i].c == f->track;
            if (!ok) f->status |= FDC_RNF;
        }
        end(f, 0);
        break;
    case SEARCH:
        if (disk(f)) end(f, FDC_RNF);
        else f->left += FDC_REV;           /* sans disquette, pas d'impulsion d'index : la commande ne finit pas */
        break;
    case READ:
        if (f->status & FDC_DRQ) f->status |= FDC_LOST;
        if (f->pos < size) {
            f->data = s->data[f->pos++];
            f->status |= FDC_DRQ;
            f->left += byte_time(f) * (f->pos == size ? 3 : 1);            /* puis les deux octets de contrôle */
            break;
        }
        if (s->deleted) f->status |= FDC_SPUN;
        if (s->bad) { end(f, FDC_CRC); break; }
        if (f->cmd & 0x10) { f->sector++; f->status &= (uint8_t)~FDC_DRQ; search(f, READ, false); }
        else end(f, 0);
        break;
    case ADDRESS: {
        uint8_t id[6] = {s->c, s->h, s->r, s->n, 0, 0};    /* contrôle non calculé */
        if (f->status & FDC_DRQ) f->status |= FDC_LOST;
        if (f->pos == 6) { f->sector = s->c; end(f, 0); break; }
        f->data = id[f->pos++];
        f->status |= FDC_DRQ;
        f->left += byte_time(f);
        break;
    }
    case WRITE_FIRST:                      /* neuf octets pour fournir le premier */
        if (!f->pos) { f->pos = 1; f->status |= FDC_DRQ; f->left += 9 * byte_time(f); break; }
        f->pos = 0;
        if (f->status & FDC_DRQ) { end(f, FDC_LOST); break; }
        f->state = WRITE;
        f->left += byte_time(f) * (f->dd ? 28 : 10);
        break;
    case WRITE:
        if (f->pos < size) {
            if (f->status & FDC_DRQ) { f->status |= FDC_LOST; f->data = 0; }
            s->data[f->pos++] = f->data;
            if (f->pos < size) f->status |= FDC_DRQ;
            f->left += byte_time(f) * (f->pos == size ? 4 : 1);
            break;
        }
        s->deleted = f->cmd & 1;
        s->bad = false;
        disk(f)->dirty = true;
        if (f->cmd & 0x10) { f->sector++; search(f, WRITE_FIRST, false); }
        else end(f, 0);
        break;
    case TRACK_FIRST:
        if (!disk(f)) { f->left += FDC_REV; break; }
        if (f->status & FDC_DRQ) { end(f, FDC_LOST); break; }
        f->state = TRACK;
        f->at = FDC_REV / byte_time(f);    /* octets restant à écrire avant l'index */
        break;
    case TRACK:
        if (!disk(f)) { end(f, FDC_LOST); break; }           /* disquette retirée pendant le formatage */
        if (f->status & FDC_DRQ) { f->status |= FDC_LOST; f->data = 0; }
        f->raw[f->pos++] = f->data;
        {
            int n = f->data == 0xF7 ? 2 : 1;
            f->at -= n;
            f->left += n * byte_time(f);
        }
        if (f->at <= 0 || f->pos == (int)sizeof f->raw) { format(f); end(f, 0); break; }
        f->status |= FDC_DRQ;
        break;
    default: f->state = IDLE; break;
    }
}

bool fdc_valid(const wd1770_t *f)
{
    for (int i = 0; i < FDC_DRIVES; i++) if (f->head[i] >= DISK_TRACKS) return false;
    return f->drive >= -1 && f->drive < FDC_DRIVES && (f->dir == 1 || f->dir == -1) && f->state >= IDLE && f->state <= TRACK &&
           f->left > -FDC_REV && f->left < 1000 * FDC_REV && f->rot >= 0 && f->rot < FDC_REV && f->idle >= 0 && f->idle <= 10 &&
           f->pos >= 0 && f->pos < (int)sizeof f->raw && (f->state != ADDRESS || f->pos <= 6) && f->at >= -2 && f->at <= FDC_REV;
}

void fdc_run(wd1770_t *f, int cycles)
{
    if (!f->motor) return;
    f->rot += cycles;
    if (f->rot >= FDC_REV) {
        f->rot -= FDC_REV;
        if (f->state == IDLE && disk(f) && ++f->idle >= 10) f->motor = false;
    }
    if (f->state == IDLE) return;
    f->left -= cycles;
    while (f->state != IDLE && f->left <= 0) next(f);
}

/* ---------- registres ---------- */

uint8_t fdc_peek(const wd1770_t *f, int r)
{
    if (r) return r == 1 ? f->track : r == 2 ? f->sector : f->data;
    uint8_t v = (uint8_t)(f->status | (f->motor ? FDC_MOTOR : 0));
    if (!f->type1) return v;
    v &= (uint8_t)~(FDC_WP | FDC_LOST | FDC_DRQ);
    if (disk(f) && disk(f)->protect) v |= FDC_WP;
    if (f->drive >= 0 && !f->head[f->drive]) v |= FDC_LOST;                /* piste 0 */
    if (disk(f) && f->motor && f->rot < 4 * MS) v |= FDC_DRQ;             /* index */
    return v;
}

uint8_t fdc_read(wd1770_t *f, int r)
{
    uint8_t v = fdc_peek(f, r);
    if (r == 3) f->status &= (uint8_t)~FDC_DRQ;
    return v;
}

void fdc_write(wd1770_t *f, int r, uint8_t v)
{
    if (!r) command(f, v);
    else if (r == 1) { if (!(f->status & FDC_BUSY)) f->track = v; }
    else if (r == 2) { if (!(f->status & FDC_BUSY)) f->sector = v; }
    else { f->data = v; f->status &= (uint8_t)~FDC_DRQ; }
}
