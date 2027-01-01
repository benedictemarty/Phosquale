/* SPDX-License-Identifier: EUPL-1.2 */
#include "mc6854.h"
#include "hdlc.h"
#include <stdlib.h>
#include <string.h>

struct mc6854 {
    mc6854_emet_fn emet;
    void *ctx;
    int adresse;                      /* -1 = accepte tout */

    uint8_t tx[MC6854_TRAME_MAX];     /* trame en cours d'émission (charge seule) */
    size_t  txn;

    uint8_t rx[MC6854_TRAME_MAX];     /* charge reçue offerte au processeur */
    size_t  rxn, rxpos;
    int     fv;                       /* trame valide lue en entier */
    int     err;                      /* FCS incorrect sur la dernière réception */
};

mc6854_t *mc6854_cree(void)
{
    mc6854_t *m = calloc(1, sizeof *m);
    if (m) m->adresse = MC6854_ACCEPTE_TOUT;
    return m;
}

void mc6854_libere(mc6854_t *m) { free(m); }

void mc6854_reset(mc6854_t *m)
{
    if (!m) return;
    m->txn = m->rxn = m->rxpos = 0;
    m->fv = m->err = 0;
}

void mc6854_rappel_emission(mc6854_t *m, mc6854_emet_fn fn, void *ctx)
{
    if (!m) return;
    m->emet = fn;
    m->ctx = ctx;
}

void mc6854_adresse(mc6854_t *m, int adresse)
{
    if (m) m->adresse = adresse;
}

void mc6854_recoit(mc6854_t *m, const uint8_t *trame, size_t n)
{
    if (!m || n < 2) return;
    if (!hdlc_verifie(trame, n)) { m->err = 1; return; }
    size_t charge = n - 2;                       /* le FCS est consommé par le contrôleur */
    if (charge > MC6854_TRAME_MAX) return;
    /* reconnaissance d'adresse : 1er octet de la trame = destinataire */
    if (m->adresse != MC6854_ACCEPTE_TOUT && charge > 0
        && trame[0] != (uint8_t)m->adresse)
        return;                                  /* trame non adressée à ce poste */
    memcpy(m->rx, trame, charge);
    m->rxn = charge;
    m->rxpos = 0;
    m->fv = 0;
    m->err = 0;
}

uint8_t mc6854_lit(mc6854_t *m, unsigned reg)
{
    if (!m) return 0;
    switch (reg & 3u) {
    case 0: {                                    /* SR1 */
        uint8_t s = SR1_TDRA;
        if (m->rxpos < m->rxn) s |= SR1_RDA;
        return s;
    }
    case 1: {                                    /* SR2 */
        uint8_t s = 0;
        if (m->rxn > 0 && m->rxpos == 0) s |= SR2_AP;
        if (m->fv) s |= SR2_FV;
        if (m->err) s |= SR2_ERR;
        return s;
    }
    default:                                     /* reg 2 et 3 : FIFO Rx */
        if (m->rxpos < m->rxn) {
            uint8_t b = m->rx[m->rxpos++];
            if (m->rxpos >= m->rxn) m->fv = 1;   /* dernier octet : trame valide lue */
            return b;
        }
        return 0;
    }
}

void mc6854_ecrit(mc6854_t *m, unsigned reg, uint8_t valeur)
{
    if (!m) return;
    switch (reg & 3u) {
    case 0:                                      /* CR1 : bits de reset */
        if (valeur & CR1_TX_RESET) m->txn = 0;
        if (valeur & CR1_RX_RESET) { m->rxn = m->rxpos = 0; m->fv = m->err = 0; }
        break;
    case 1:                                      /* CR2 : non modélisé (sans effet ici) */
        break;
    case 2:                                      /* FIFO Tx, suite de trame */
        if (m->txn < MC6854_TRAME_MAX) m->tx[m->txn++] = valeur;
        break;
    case 3: {                                    /* FIFO Tx, fin de trame */
        if (m->txn < MC6854_TRAME_MAX) m->tx[m->txn++] = valeur;
        uint8_t out[MC6854_TRAME_MAX + 2];
        size_t k = hdlc_ferme(out, sizeof out, m->tx, m->txn);
        if (k && m->emet) m->emet(m->ctx, out, k);
        m->txn = 0;
        break;
    }
    }
}
