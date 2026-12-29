/* SPDX-License-Identifier: EUPL-1.2 */
/* Relie les registres de la carte au modem AT. Portable : le même code sert sur le Pico, dans les essais, et peut servir à un émulateur. */
#ifndef PONT_H
#define PONT_H
#include "at_modem.h"
#include "carte.h"

/* un tour : demandes du Squale, octets tapés, octets reçus, état */
void pont_tourne(struct carte *c, struct at_modem *m);
/* remise à zéro du Squale : raccroche et vide */
void pont_zero(struct carte *c, struct at_modem *m);
#endif
