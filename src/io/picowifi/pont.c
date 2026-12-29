/* SPDX-License-Identifier: EUPL-1.2 */
#include "pont.h"

static void ligne(struct carte *c, struct at_modem *m)
{
    c->ligne = (m->mode == AT_MODE_ONLINE ? 0 : E_SEULE) | (m->ops->wifi_connected(m->ops->ctx) ? 0 : E_SANS_WIFI);
}

void pont_zero(struct carte *c, struct at_modem *m)
{
    at_modem_hangup(m);
    carte_vide(c);
    ligne(c, m);
}

void pont_tourne(struct carte *c, struct at_modem *m)
{
    uint32_t n = c->demandes;
    BARRIERE();
    if (n != c->faites) {
        uint32_t d = c->demande;
        if (d & D_RACCROCHE) at_modem_hangup(m);
        if (d & D_VIDE) carte_vide(c);
        ligne(c, m);
        BARRIERE();
        c->faites = n;                          /* une demande arrivée entre-temps sera faite au tour suivant */
        return;
    }
    uint8_t b[128];
    size_t k = carte_recoit(c, b, sizeof b);
    if (k) at_modem_input(m, b, k);
    at_modem_poll(m);
    ligne(c, m);
}
