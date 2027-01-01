/* SPDX-License-Identifier: EUPL-1.2 */
#include "bus.h"
#include <stdlib.h>
#include <string.h>

#define BUS_TRAME_MAX (MC6854_TRAME_MAX + 2)
#define BUS_BACKOFF_MAX 8u            /* plage de la temporisation aléatoire (en temps) */

struct station {
    mc6854_t *adlc;
    uint8_t out[BUS_TRAME_MAX];       /* trame déposée par le contrôleur, en attente d'émission */
    size_t outn;
    int a_emettre;
    int backoff;
};

struct bus {
    struct station st[BUS_MAX_STATIONS];
    int n;
    int occupe;                       /* temps restant d'occupation du médium */
    int emetteur;                     /* station en cours d'émission, -1 sinon */
    uint8_t envoi[BUS_TRAME_MAX];     /* trame qui occupe le médium */
    size_t envoin;
    uint32_t graine;
    int collisions;
};

static uint32_t suivant(struct bus *b)
{
    b->graine = b->graine * 1664525u + 1013904223u;
    return b->graine >> 16;
}

/* Rappel d'émission du MC6854 : la trame est mise en attente, pas émise tout de suite
 * (le CSMA arbitre dans bus_tourne). */
static void bus_depose(void *ctx, const uint8_t *t, size_t n)
{
    struct station *s = ctx;
    if (n > BUS_TRAME_MAX) return;
    memcpy(s->out, t, n);
    s->outn = n;
    s->a_emettre = 1;
}

bus_t *bus_cree(unsigned graine)
{
    bus_t *b = calloc(1, sizeof *b);
    if (b) { b->emetteur = -1; b->graine = graine ? graine : 1u; }
    return b;
}

void bus_libere(bus_t *b) { free(b); }

int bus_attache(bus_t *b, mc6854_t *adlc)
{
    if (!b || b->n >= BUS_MAX_STATIONS) return -1;
    int i = b->n++;
    b->st[i].adlc = adlc;
    b->st[i].a_emettre = 0;
    b->st[i].backoff = 0;
    b->st[i].outn = 0;
    mc6854_rappel_emission(adlc, bus_depose, &b->st[i]);
    return i;
}

void bus_tourne(bus_t *b)
{
    if (!b) return;

    /* Écoulement des temporisations en début de temps. */
    for (int i = 0; i < b->n; i++)
        if (b->st[i].backoff > 0) b->st[i].backoff--;

    /* Médium occupé : on attend la fin, puis on livre à toutes les autres stations. */
    if (b->occupe > 0) {
        if (--b->occupe == 0) {
            for (int j = 0; j < b->n; j++)
                if (j != b->emetteur) mc6854_recoit(b->st[j].adlc, b->envoi, b->envoin);
            b->emetteur = -1;
        }
        return;
    }

    /* Médium libre : quelles stations veulent émettre et ne sont pas en attente ? */
    int cand[BUS_MAX_STATIONS], nc = 0;
    for (int i = 0; i < b->n; i++)
        if (b->st[i].a_emettre && b->st[i].backoff == 0) cand[nc++] = i;

    if (nc == 1) {                    /* une seule : elle prend la ligne */
        int i = cand[0];
        memcpy(b->envoi, b->st[i].out, b->st[i].outn);
        b->envoin = b->st[i].outn;
        b->st[i].a_emettre = 0;
        b->emetteur = i;
        b->occupe = (int)b->envoin;
        if (b->occupe < 1) b->occupe = 1;
    } else if (nc > 1) {              /* collision : chacune attend une temporisation */
        b->collisions++;
        for (int k = 0; k < nc; k++)
            b->st[cand[k]].backoff = 1 + (int)(suivant(b) % BUS_BACKOFF_MAX);
    }
}

int bus_actif(const bus_t *b)
{
    if (!b) return 0;
    if (b->occupe > 0) return 1;
    for (int i = 0; i < b->n; i++)
        if (b->st[i].a_emettre || b->st[i].backoff > 0) return 1;
    return 0;
}

int bus_collisions(const bus_t *b) { return b ? b->collisions : 0; }
