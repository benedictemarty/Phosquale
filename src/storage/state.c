/* SPDX-License-Identifier: EUPL-1.2 */
#include "state.h"
#include "systeme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#define FORMAT 4u                          /* à augmenter à chaque changement de contenu ; 2 : imprimante, 3 : crayon, 4 : tracé en cours. Les anciens restent lisibles */
enum { HEAD = 16, MAX_FILE = 64 << 20, MAX_TAPE = 1 << 28 };
static const char magic[4] = {'S', 'Q', 'S', 'T'};

/* ---------- les mêmes fonctions écrivent et lisent : l'ordre ne peut pas différer ---------- */

typedef struct { uint8_t *d; size_t n, cap; bool load, ok; uint32_t format; } io_t;           /* n : position */

static void bytes(io_t *io, void *p, size_t n)
{
    if (!io->ok) return;
    if (io->load) {
        if (io->cap - io->n < n) { io->ok = false; return; }
        memcpy(p, io->d + io->n, n);
    } else {
        if (io->cap - io->n < n) {
            size_t cap = (io->n + n) * 2 + 4096;
            uint8_t *d = realloc(io->d, cap);
            if (!d) { io->ok = false; return; }
            io->d = d;
            io->cap = cap;
        }
        memcpy(io->d + io->n, p, n);
    }
    io->n += n;
}

static uint64_t number(io_t *io, uint64_t v, size_t size)    /* petit-boutiste */
{
    uint8_t b[8] = {0};
    for (size_t i = 0; i < size; i++) b[i] = (uint8_t)(v >> 8 * i);
    bytes(io, b, size);
    for (size_t i = v = 0; i < size; i++) v |= (uint64_t)b[i] << 8 * i;
    return v;
}

#define N(x) do { uint64_t v_ = number(io, (uint64_t)(x), sizeof(x)); if (io->load && io->ok) (x) = v_; } while (0)
#define ARRAY(a) do { for (size_t i_ = 0; i_ < sizeof(a) / sizeof *(a); i_++) N((a)[i_]); } while (0)
#define REQUIRE(c) do { if (io->load && !(c)) io->ok = false; } while (0)

static void text(io_t *io, char *s)        /* PATH_CAP octets au plus, zéro compris */
{
    uint16_t n = io->load ? 0 : (uint16_t)strlen(s);
    N(n);
    REQUIRE(n < PATH_CAP);
    bytes(io, s, io->ok ? n : 0);
    if (io->load) s[io->ok ? n : 0] = 0;
}

static void chips(io_t *io, squale_t *m)
{
    m6809_t *c = &m->cpu;
    N(c->x); N(c->y); N(c->u); N(c->s); N(c->pc); N(c->a); N(c->b); N(c->dp); N(c->cc);
    N(c->irq); N(c->firq); N(c->nmi); N(c->nmi_armed); N(c->wait); N(c->illegal); N(c->cyc);
    REQUIRE(c->wait <= 2);

    ef9365_t *e = &m->gdp;
    ARRAY(e->reg); bytes(io, e->vram, sizeof e->vram); N(e->color); ARRAY(e->latch); N(e->irq);
    N(e->tick); N(e->start); N(e->busy); N(e->frames); bytes(io, e->charset, sizeof e->charset);
    if (io->format >= 3) { N(e->lp); N(e->lp_white); N(e->lp_at); }
    if (io->format >= 4) {
        ef_trace_t *t = &e->trace;
        N(t->op); N(t->code); N(t->p); N(t->q); N(t->seg); N(t->run); N(t->dx); N(t->dy); N(t->err); N(t->left);
    }
    REQUIRE(ef_valid(e));

    pia6821_t *pia[3] = {&m->kbd, &m->cart_pia, &m->fdc_pia};
    for (int i = 0; i < 6; i++) {
        pia_port_t *p = &pia[i / 2]->p[i % 2];
        N(p->out); N(p->ddr); N(p->ctl); N(p->in); N(p->c2);
    }

    ay8910_t *a = &m->ay;
    ARRAY(a->reg); N(a->addr); ARRAY(a->in); ARRAY(a->tone); N(a->noise); N(a->env); N(a->lfsr);
    N(a->out); N(a->nout); N(a->step); N(a->hold); N(a->attack);
    REQUIRE(a->step < 16 && a->hold <= 2 && (a->attack == 0 || a->attack == 15));

    acia6850_t *s = &m->acia;
    N(s->ctl); N(s->rdr); N(s->tdr); N(s->rdrf); N(s->tdre); N(s->fe); N(s->ovrn); N(s->pe); N(s->dcd); N(s->dcd_seen);
    N(s->status_read); N(s->txd); N(s->rx_shift); N(s->tx_shift); N(s->rx_n); N(s->tx_n); N(s->rx_busy); N(s->rx_left); N(s->tx_left);
    REQUIRE(s->rx_n <= 16 && s->tx_n <= 16 && llabs(s->rx_left) < 1LL << 40 && llabs(s->tx_left) < 1LL << 40);

    wd1770_t *f = &m->fdc;
    ARRAY(f->head); N(f->drive); N(f->side); N(f->dd); N(f->cmd); N(f->track); N(f->sector); N(f->data); N(f->status);
    N(f->type1); N(f->motor); N(f->dir); N(f->state); N(f->left); N(f->rot); N(f->idle); N(f->pos); N(f->at); bytes(io, f->raw, sizeof f->raw);
    REQUIRE(fdc_valid(f));
}

static void board(io_t *io, squale_t *m)
{
    bytes(io, m->ram, sizeof m->ram); bytes(io, m->rom, sizeof m->rom); N(m->reg1); N(m->rom_banked); N(m->internal); N(m->fdc_on);
    if (io->format >= 2) N(m->ack);
    N(m->cart_addr); ARRAY(m->key); N(m->mods); ARRAY(m->joy);
    N(m->frames); N(m->frame_pos); N(m->cycles); N(m->polled); N(m->ay_acc);
    REQUIRE(m->frame_pos < 2 * FRAME_CYCLES && m->ay_acc < 4);
    bytes(io, m->type, sizeof m->type); N(m->type_pos); N(m->type_wait); N(m->type_down); N(m->type_unlock);
    REQUIRE(memchr(m->type, 0, sizeof m->type) && m->type_pos <= strlen(m->type) && m->type_unlock <= 2);

    N(m->cart_size);
    REQUIRE(m->cart_size <= 0x10000);
    if (io->load && io->ok && m->cart_size && !(m->cart = malloc(m->cart_size))) io->ok = false;
    if (m->cart_size) bytes(io, m->cart, m->cart_size);
}

static void tape(io_t *io, squale_t *m)    /* suites d'échantillons égaux : octet, longueur */
{
    tape_t *t = &m->tape;
    N(t->len); N(t->rate); N(m->tape_pos); N(m->tape_acc); N(m->playing);
    REQUIRE(t->len <= MAX_TAPE && t->rate <= 200000 && (!t->len || t->rate) && m->tape_pos <= t->len && m->tape_acc < CPU_HZ);
    if (io->load) {
        if (!io->ok) { t->len = 0; return; }
        if (t->len && !(t->state = malloc(t->len))) { t->len = 0; io->ok = false; return; }
    }
    for (uint32_t i = 0; io->ok && i < t->len;) {
        uint8_t v = io->load ? 0 : t->state[i];
        uint32_t n = 0;
        if (!io->load) while (i + n < t->len && t->state[i + n] == v) n++;
        N(v); N(n);
        REQUIRE(n && n <= t->len - i);
        if (io->load && io->ok) memset(t->state + i, v, n);
        i += n;
    }
}

static void disk(io_t *io, disk_t **slot)
{
    char path[PATH_CAP] = "";
    bool present = *slot != NULL;
    N(present);
    if (!io->ok || !present) return;
    if (io->load && !(*slot = disk_blank())) { io->ok = false; return; }
    disk_t *d = *slot;
    if (!io->load && d->path) snprintf(path, sizeof path, "%s", d->path);
    text(io, path);
    if (io->load && io->ok && !(d->path = strdup(path))) io->ok = false;
    for (int i = 0; io->ok && i < DISK_TRACKS * 2; i++) {
        track_t *t = d->t[i / 2][i % 2];
        present = t != NULL;
        N(present);
        if (!io->ok || !present) continue;
        if (io->load && !(t = disk_track(d, i / 2, i % 2, false))) { io->ok = false; return; }
        N(t->dd); N(t->count);
        REQUIRE(t->count <= TRACK_SECTORS);
        if (!io->ok) { t->count = 0; return; }
        for (int k = 0; k < t->count; k++) {
            sector_t *s = &t->s[k];
            N(s->c); N(s->h); N(s->r); N(s->n); N(s->deleted); N(s->bad);
            REQUIRE(s->n <= 3);
            if (!io->ok) return;
            bytes(io, s->data, 128u << s->n);
        }
    }
}

static void all(io_t *io, squale_t *m, config_t *c)
{
    text(io, c->rom); text(io, c->cart); text(io, c->tape);
    chips(io, m);
    board(io, m);
    tape(io, m);
    for (int i = 0; i < FDC_DRIVES; i++) disk(io, &m->fdc.disk[i]);
}

/* ---------- fichiers ---------- */

static bool say(char *msg, bool ok, const char *t, const char *what)
{
    snprintf(msg, MSG_CAP, "%s%.200s", t, what);
    return ok;
}

bool state_save(squale_t *m, const config_t *c, const char *path, char msg[MSG_CAP])
{
    io_t io = {.ok = true, .format = FORMAT};
    config_t names = *c;
    char tmp[PATH_CAP + 8];
    uint8_t head[HEAD];
    if (!strncmp(path, STATE_DIR "/", sizeof STATE_DIR)) system_folder(STATE_DIR);
    all(&io, m, &names);
    bool ok = io.ok && io.n < MAX_FILE && snprintf(tmp, sizeof tmp, "%s.tmp", path) < (int)sizeof tmp;
    FILE *f = ok ? fopen(tmp, "wb") : NULL;                  /* l'ancien fichier reste entier si l'écriture échoue */
    ok = f != NULL;
    if (ok) {
        uint32_t v[3] = {FORMAT, (uint32_t)io.n, crc32_of(io.d, io.n)};
        memcpy(head, magic, 4);
        for (int i = 0; i < 12; i++) head[4 + i] = (uint8_t)(v[i / 4] >> 8 * (i % 4));
        ok = fwrite(head, 1, HEAD, f) == HEAD && fwrite(io.d, 1, io.n, f) == io.n;
        ok = !fclose(f) && ok;
        ok = ok && system_replace(tmp, path);
        if (!ok) remove(tmp);
    }
    free(io.d);
    return ok ? say(msg, true, "Instantané enregistré : ", path) : say(msg, false, "Instantané impossible à écrire : ", path);
}

bool state_save_new(squale_t *m, const config_t *c, char msg[MSG_CAP])
{
    char p[32];
    int i = 1;
    do snprintf(p, sizeof p, STATE_DIR "/etat%04d.sqs", i); while (!access(p, F_OK) && ++i <= 9999);
    return i <= 9999 ? state_save(m, c, p, msg) : say(msg, false, "Trop d'instantanés dans ", STATE_DIR);
}

static uint8_t *read_file(const char *path, size_t *n, uint32_t *format)       /* contenu sans l'en-tête, ou NULL */
{
    FILE *f = fopen(path, "rb");
    struct stat s;
    uint8_t head[HEAD], *d = NULL;
    uint32_t v[3] = {0};
    if (f && !fstat(fileno(f), &s) && S_ISREG(s.st_mode) && s.st_size > HEAD && s.st_size < MAX_FILE && fread(head, 1, HEAD, f) == HEAD && !memcmp(head, magic, 4)) {
        for (int i = 0; i < 12; i++) v[i / 4] |= (uint32_t)head[4 + i] << 8 * (i % 4);
        *n = (size_t)s.st_size - HEAD;
        *format = v[0];
        if (v[0] >= 1 && v[0] <= FORMAT && v[1] == *n && (d = malloc(*n)) && (fread(d, 1, *n, f) != *n || crc32_of(d, *n) != v[2])) { free(d); d = NULL; }
    }
    if (f) fclose(f);
    return d;
}

/* Le fichier de la disquette a pu changer depuis l'instantané : il n'est alors pas touché, et les prochaines écritures iront
 * dans un autre, FICHIER.etatN.imd. L'instantané garde de toute façon son contenu. */
static bool settle(disk_t *d)
{
    char p[PATH_CAP + 24];
    if (!*d->path) { d->dirty = false; return true; }
    if (access(d->path, F_OK)) { d->dirty = true; return true; }             /* fichier disparu : il sera refait */
    d->dirty = false;
    disk_t *now = disk_open(d->path);
    bool same = now && disk_same(now, d);
    disk_free(now);
    if (same) return true;
    for (int i = 1; i <= 9999; i++) {
        snprintf(p, sizeof p, "%s.etat%d.imd", d->path, i);
        same = false;
        if (!access(p, F_OK)) {
            if ((now = disk_open(p))) same = disk_same(now, d);
            disk_free(now);
            if (!same) continue;
        }
        break;
    }
    char *n = strdup(p);
    if (n) { free(d->path); d->path = n; }
    return false;
}

state_result_t state_load(squale_t *m, config_t *c, const char *path, char msg[MSG_CAP])
{
    size_t n = 0;
    uint32_t format = 0;
    uint8_t *data = read_file(path, &n, &format);
    squale_t *t = calloc(1, sizeof *t);
    config_t names = *c;
    char note[MSG_CAP] = "";
    bool ok = data && t, notice = false;
    if (ok) {
        io_t io = {.d = data, .cap = n, .load = true, .ok = true, .format = format};
        all(&io, t, &names);
        ok = io.ok && io.n == n;
    }
    free(data);
    if (!ok) {
        if (t) squale_free(t);
        free(t);
        say(msg, false, "Instantané refusé (abîmé, ou d'une autre version) : ", path);
        return STATE_FAILED;
    }
    for (int i = 0; i < FDC_DRIVES; i++) {
        if (!media_flush(m, i, msg)) { squale_free(t); free(t); return STATE_FAILED; }
        if (*msg) strcpy(note, msg);
    }
    snprintf(msg, MSG_CAP, "Instantané repris : %.200s", path);
    for (int i = 0; i < FDC_DRIVES; i++) {
        disk_t *d = t->fdc.disk[i];
        if (!d || settle(d)) continue;
        notice = true;
        snprintf(msg, MSG_CAP, "Disquette %d changée depuis ; écritures dans %.200s", i + 1, d->path);
    }
    if (*note && !notice) { notice = true; strcpy(msg, note); }
    /* ce qui appartient au programme et non à la machine */
    t->cpu.rd = m->cpu.rd; t->cpu.wr = m->cpu.wr; t->cpu.ud = m->cpu.ud;
    t->kbd.c2 = m->kbd.c2; t->kbd.ud = m->kbd.ud;
    t->cart_pia.c2 = m->cart_pia.c2; t->cart_pia.ud = m->cart_pia.ud;
    t->rec = m->rec; m->rec = (tape_rec_t){0};
    t->gdp.pen = m->gdp.pen;
    memcpy(t->gdp.seen, t->gdp.vram, sizeof t->gdp.seen);
    t->printer = m->printer; m->printer = NULL;
    t->modem = m->modem; m->modem = NULL;
    if (t->modem) modem_hangup(t->modem);                    /* une communication ne se reprend pas */
    t->wifi = m->wifi; m->wifi = NULL;
    if (t->wifi) wifi_reset(t->wifi);
    t->nano = m->nano; m->nano = NULL;
    if (t->nano) nano_reset(t->nano);
    t->nano_poste = m->nano_poste; m->nano_poste = NULL;     /* le transport suit le coupleur */
    t->nanofid = m->nanofid; m->nanofid = NULL;              /* coupleur fidèle conservé */
    if (t->nanofid) nanofid_reset(t->nanofid);
    t->recording = m->recording;
    t->audio_dc = m->audio_dc;
    squale_free(m);
    *m = *t;
    free(t);
    strcpy(c->rom, names.rom); strcpy(c->cart, names.cart); strcpy(c->tape, names.tape);
    for (int i = 0; i < 2; i++) snprintf(c->disk[i], PATH_CAP, "%s", m->fdc.disk[i] ? m->fdc.disk[i]->path : "");
    squale_inputs(m);
    media_protect(m, c);
    return notice ? STATE_NOTICE : STATE_OK;
}
