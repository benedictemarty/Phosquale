/* SPDX-License-Identifier: EUPL-1.2 */
#include "tete.h"
#include <stdlib.h>
#include <string.h>

struct logiciel {
    char nom[TETE_NOM_MAX + 1];
    size_t nomn;
    uint8_t data[NRP_INFO_MAX];
    size_t n;
};

struct tete {
    mc6854_t *adlc;                   /* contrôleur de la tête (station 0) */
    struct logiciel cat[TETE_CATALOGUE_MAX];
    int ncat;
    int servies, refusees;
};

tete_t *tete_cree(void) { return calloc(1, sizeof(tete_t)); }

void tete_libere(tete_t *t)
{
    if (!t) return;
    mc6854_libere(t->adlc);
    free(t);
}

int tete_ajoute(tete_t *t, const char *nom, const uint8_t *data, size_t n)
{
    if (!t || t->ncat >= TETE_CATALOGUE_MAX) return 0;
    size_t l = strlen(nom);
    if (l == 0 || l > TETE_NOM_MAX || n > NRP_INFO_MAX) return 0;
    struct logiciel *g = &t->cat[t->ncat++];
    memcpy(g->nom, nom, l);
    g->nom[l] = '\0';
    g->nomn = l;
    if (n) memcpy(g->data, data, n);
    g->n = n;
    return 1;
}

int tete_attache(tete_t *t, bus_t *bus)
{
    if (!t || t->adlc) return 0;
    t->adlc = mc6854_cree();
    if (!t->adlc) return 0;
    mc6854_adresse(t->adlc, 0);       /* maître = station 0 */
    return bus_attache(bus, t->adlc) >= 0;
}

static void emets(mc6854_t *m, const uint8_t *t, size_t n)
{
    if (!n) return;
    for (size_t i = 0; i + 1 < n; i++) mc6854_ecrit(m, 2, t[i]);
    mc6854_ecrit(m, 3, t[n - 1]);
}

static const struct logiciel *cherche(const tete_t *t, const uint8_t *nom, size_t n)
{
    for (int i = 0; i < t->ncat; i++)
        if (t->cat[i].nomn == n && memcmp(t->cat[i].nom, nom, n) == 0)
            return &t->cat[i];
    return NULL;
}

void tete_tourne(tete_t *t)
{
    if (!t || !t->adlc) return;
    if (!(mc6854_lit(t->adlc, 0) & SR1_RDA)) return;       /* rien reçu */

    uint8_t req[NRP_TRAME_MAX];
    size_t len = 0;
    while ((mc6854_lit(t->adlc, 0) & SR1_RDA) && len < sizeof req)
        req[len++] = mc6854_lit(t->adlc, 2);

    if (len < NRP_ENTETE || nrp_dst(req) != 0 || nrp_ctr(req) != NRP_CTR_INIT)
        return;                                            /* pas une requête pour nous */

    uint8_t demandeur = nrp_exp(req);
    const uint8_t *nom = nrp_charge(req);
    size_t nomn = len - NRP_ENTETE;

    const struct logiciel *g = cherche(t, nom, nomn);
    uint8_t rep[NRP_TRAME_MAX];
    if (g) {
        size_t f = nrp_info(rep, sizeof rep, demandeur,
                            nrp_controle(NRP_CTR_ECHANGE, 0), 0, g->data, g->n);
        emets(t->adlc, rep, f);
        t->servies++;
    } else {
        size_t f = nrp_service(rep, sizeof rep, demandeur,
                               nrp_controle(NRP_CTR_ECHANGE, 0), 0);  /* refus : sans information */
        emets(t->adlc, rep, f);
        t->refusees++;
    }
}

int tete_servies(const tete_t *t) { return t ? t->servies : 0; }
int tete_refusees(const tete_t *t) { return t ? t->refusees : 0; }
