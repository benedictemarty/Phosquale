/* SPDX-License-Identifier: EUPL-1.2 */
/* Bus RS-485 partagé du Nanoréseau — « mode fidèle » (voir docs/mode-fidele.md, F3).
 *
 * Médium unique en mémoire : ce qu'une station émet est vu par TOUTES les autres
 * (chacune filtre par adresse via son MC6854). L'accès est réparti en CSMA : une
 * station n'émet que si le médium est libre ; si plusieurs se présentent en même
 * temps, c'est une collision et chacune attend une temporisation aléatoire.
 *
 * Le temps est discret : chaque appel à bus_tourne() avance d'un « temps » (un octet
 * occupe le médium pendant un temps). Modèle déterministe : la temporisation utilise
 * une graine fournie à la création. */
#ifndef NANORESEAU_BUS_H
#define NANORESEAU_BUS_H

#include "mc6854.h"

#define BUS_MAX_STATIONS 32

typedef struct bus bus_t;

bus_t *bus_cree(unsigned graine);
void bus_libere(bus_t *b);

/* Attache un contrôleur au bus : le bus devient son rappel d'émission. Renvoie
 * l'indice de station (>= 0), ou -1 si le bus est plein. */
int bus_attache(bus_t *b, mc6854_t *adlc);

/* Avance d'un temps : arbitrage CSMA, occupation du médium, et livraison d'une
 * trame terminée à toutes les autres stations. */
void bus_tourne(bus_t *b);

/* Reste-t-il une émission en attente ou en cours ? (pour boucler jusqu'au repos.) */
int bus_actif(const bus_t *b);

/* Nombre de collisions détectées depuis la création. */
int bus_collisions(const bus_t *b);

#endif
