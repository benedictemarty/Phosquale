/* SPDX-License-Identifier: EUPL-1.2 */
/* Transport du Nano-Réseau côté hôte (POSIX), sur la boucle locale (127.0.0.1) : rien n'est exposé au réseau.
 * Deux rôles :
 *   maitre : concentrateur. Il écoute, accepte les postes, apprend leur numéro (trame BONJOUR) et relaie
 *            les trames DONNEES (unicast selon dst, ou diffusion si dst = 255), en faisant autorité sur src.
 *   poste  : relie un coupleur nano_t au maître. Il expédie les trames que le Squale a écrites dans la file
 *            d'émission du coupleur, et livre dans la file de réception les trames venues du maître.
 *
 * Tout est non bloquant : appeler maitre_tourne / poste_tourne régulièrement (boucle de l'émulateur).
 * Une cible FPGA fournirait son propre transport ; seule cette partie dépend de POSIX. */
#ifndef HOTE_H
#define HOTE_H
#include "nano.h"
#include "trame.h"
#include <stdbool.h>
#include <stdint.h>

typedef struct maitre maitre_t;
typedef struct poste poste_t;

/* ---------- maître ---------- */
maitre_t *maitre_ouvre(uint16_t port);     /* port 0 : le système en choisit un (voir maitre_port) ; NULL si échec */
uint16_t maitre_port(const maitre_t *m);   /* le port réellement écouté */
void maitre_tourne(maitre_t *m);           /* accepte, lit, relaie ; non bloquant */
void maitre_ferme(maitre_t *m);

/* ---------- poste ---------- */
poste_t *poste_ouvre(nano_t *nano, const char *hote, uint16_t port, uint8_t numero);   /* NULL si échec */
void poste_tourne(poste_t *p);             /* draine le coupleur vers le maître, et le maître vers le coupleur */
bool poste_connecte(const poste_t *p);
void poste_ferme(poste_t *p);
#endif
