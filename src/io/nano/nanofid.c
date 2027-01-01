/* SPDX-License-Identifier: EUPL-1.2 */
#include "nanofid.h"
#include "bus.h"
#include "busnet.h"
#include "mc6854.h"
#include "tete.h"
#include <stdlib.h>

struct nanofid {
    uint8_t station;
    mc6854_t *adlc;       /* contrôleur vu du bus du Squale */
    bus_t *bus;           /* médium RS-485 partagé (interne à cet émulateur) */
    tete_t *tete;         /* tête de réseau locale optionnelle */
    busposte_t *poste;    /* lien vers un bus distant (nanobus) ; NULL : bus interne */
};

nanofid_t *nanofid_open(uint8_t station)
{
    nanofid_t *c = calloc(1, sizeof *c);
    if (!c) return NULL;
    c->station = station;
    c->bus = bus_cree(1u);
    c->adlc = mc6854_cree();
    if (!c->bus || !c->adlc) { nanofid_close(c); return NULL; }
    mc6854_adresse(c->adlc, station);
    bus_attache(c->bus, c->adlc);
    return c;
}

void nanofid_close(nanofid_t *c)
{
    if (!c) return;
    busposte_ferme(c->poste);
    tete_libere(c->tete);     /* libère aussi le MC6854 de la tête */
    mc6854_libere(c->adlc);
    bus_libere(c->bus);
    free(c);
}

void nanofid_reset(nanofid_t *c)
{
    if (c) mc6854_reset(c->adlc);
}

void nanofid_run(nanofid_t *c, uint32_t cycles)
{
    (void)cycles;             /* le modèle de bus n'est pas au cycle près : on draine */
    if (!c) return;
    if (c->poste) { busposte_tourne(c->poste); return; }   /* bus distant */
    for (int g = 0; g < 200000 && bus_actif(c->bus); g++) {
        bus_tourne(c->bus);
        if (c->tete) tete_tourne(c->tete);
    }
}

uint8_t nanofid_peek(nanofid_t *c, unsigned reg)
{
    if (!c) return 0xFF;
    reg &= 7u;
    if (reg == 0 || reg == 1) return mc6854_lit(c->adlc, reg);   /* SR1/SR2 : sans effet */
    if (reg == 4) return c->station;
    return 0xFF;              /* FIFO : pas de lecture sans effet de bord */
}

uint8_t nanofid_read(nanofid_t *c, unsigned reg)
{
    if (!c) return 0xFF;
    reg &= 7u;
    if (reg < 4) return mc6854_lit(c->adlc, reg);
    if (reg == 4) return c->station;
    return 0xFF;
}

void nanofid_write(nanofid_t *c, unsigned reg, uint8_t valeur)
{
    if (!c) return;
    reg &= 7u;
    if (reg < 4) mc6854_ecrit(c->adlc, reg, valeur);
}

uint8_t nanofid_station(const nanofid_t *c) { return c ? c->station : 0; }

int nanofid_tete(nanofid_t *c, const char *nom, const uint8_t *data, size_t n)
{
    if (!c) return 0;
    if (!c->tete) {
        c->tete = tete_cree();
        if (!c->tete || !tete_attache(c->tete, c->bus)) return 0;
    }
    return tete_ajoute(c->tete, nom, data, n);
}

int nanofid_relie(nanofid_t *c, const char *hote, uint16_t port)
{
    if (!c || c->poste) return 0;
    c->poste = busposte_ouvre(c->adlc, hote, port);   /* s'empare du rappel d'émission du MC6854 */
    return c->poste != NULL;
}
