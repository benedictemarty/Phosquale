/* SPDX-License-Identifier: EUPL-1.2 */
/* Coupleur Nano-Réseau vu du bus du Squale. Voir include/nano.h et docs/squale/nano-reseau.md.
 * Carte autonome : aucune dépendance à picowifi/. Deux files d'octets entre le poste et le maître :
 *   rx  maître -> poste, lue par le Squale dans NR_DONNEE ;
 *   tx  poste -> maître, écrite par le Squale dans NR_DONNEE.
 * Les indices montent sans fin ; la différence tête - queue donne le nombre d'octets en attente, tant
 * qu'il ne dépasse pas la capacité (même schéma que picowifi/carte.h). */
#include "nano.h"
#include <stdlib.h>

enum { VERS_POSTE = 4096, DU_POSTE = 1024 };     /* tailles des deux files (puissances de deux) */

struct nano {
    uint8_t rx[VERS_POSTE];                /* maître -> poste */
    uint8_t tx[DU_POSTE];                  /* poste -> maître */
    size_t rx_h, rx_t, tx_h, tx_t;         /* tête (écriture) et queue (lecture) de chaque file */
    bool connecte, maitre;
    uint8_t station;                       /* 0 = maître, 1 à 31 = postes */
};

static size_t rx_count(const nano_t *n) { return n->rx_h - n->rx_t; }
static size_t tx_count(const nano_t *n) { return n->tx_h - n->tx_t; }

static uint8_t etat(const nano_t *n)
{
    uint8_t e = 0;
    if (rx_count(n)) e |= N_RECU;
    if (tx_count(n) < DU_POSTE) e |= N_LIBRE;
    if (n->connecte) e |= N_CONNECTE;
    if (n->maitre) e |= N_MAITRE;
    return e;
}

nano_t *nano_open(void) { return calloc(1, sizeof(nano_t)); }

void nano_close(nano_t *n) { free(n); }

void nano_reset(nano_t *n)
{
    if (!n) return;
    n->rx_h = n->rx_t = n->tx_h = n->tx_t = 0;
}

void nano_run(nano_t *n, uint32_t cycles) { (void)n; (void)cycles; }   /* transport : US suivante */

uint8_t nano_peek(const nano_t *n, int a)
{
    switch (a & 3) {
    case NR_ETAT: return etat(n);
    case NR_DONNEE: return rx_count(n) ? n->rx[n->rx_t % VERS_POSTE] : 0xFF;
    case NR_SIGNATURE: return NR_SIGNATURE_VAL;
    default: return NR_VERSION_VAL;
    }
}

uint8_t nano_read(nano_t *n, int a)
{
    if ((a & 3) == NR_DONNEE && rx_count(n)) return n->rx[n->rx_t++ % VERS_POSTE];
    return nano_peek(n, a);
}

void nano_write(nano_t *n, int a, uint8_t v)
{
    switch (a & 3) {
    case NR_ETAT:                                            /* commande */
        if (v == N_CMD_RAZ) nano_reset(n);
        break;
    case NR_DONNEE:
        if (tx_count(n) < DU_POSTE) n->tx[n->tx_h++ % DU_POSTE] = v;
        break;
    default: break;                                          /* signature, version : lecture seule */
    }
}

size_t nano_deliver(nano_t *n, const uint8_t *d, size_t len)
{
    size_t i = 0;
    for (; i < len && rx_count(n) < VERS_POSTE; i++) n->rx[n->rx_h++ % VERS_POSTE] = d[i];
    return i;
}

size_t nano_take(nano_t *n, uint8_t *d, size_t len)
{
    size_t i = 0;
    for (; i < len && tx_count(n); i++) d[i] = n->tx[n->tx_t++ % DU_POSTE];
    return i;
}

void nano_set_link(nano_t *n, bool up) { n->connecte = up; }
void nano_set_master(nano_t *n, bool master) { n->maitre = master; }
void nano_set_station(nano_t *n, uint8_t station) { n->station = station; }
uint8_t nano_station(const nano_t *n) { return n->station; }
