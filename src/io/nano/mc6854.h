/* SPDX-License-Identifier: EUPL-1.2 */
/* Modèle du contrôleur MC6854 (ADLC) du coupleur Nanoréseau — « mode fidèle »
 * (voir docs/mode-fidele.md, incrément F2).
 *
 * On modélise le MC6854 AU NIVEAU DE LA TRAME (comme l'émulation MAME) : le
 * bit-stuffing et l'émission bit à bit des fanions ne sont pas simulés, mais le FCS
 * (module hdlc) est calculé pour de vrai et la reconnaissance d'adresse est assurée.
 *
 * Carte des 4 registres vus du bus (indice 0 à 3), conforme au vrai MC6854 :
 *   reg 0 : lecture = état SR1,   écriture = contrôle CR1
 *   reg 1 : lecture = état SR2,   écriture = contrôle CR2
 *   reg 2 : lecture = FIFO Rx,    écriture = FIFO Tx « suite de trame »
 *   reg 3 : lecture = FIFO Rx,    écriture = FIFO Tx « fin de trame »
 * Écrire le dernier octet dans le reg 3 termine la trame : le contrôleur ajoute le
 * FCS et remet la trame complète (charge + FCS) au rappel d'émission.
 *
 * Côté bus partagé (RS-485) : mc6854_recoit() présente au contrôleur une trame vue
 * sur la ligne (charge + FCS). Si le FCS est bon et l'adresse reconnue, la charge
 * est offerte au processeur par la FIFO Rx. */
#ifndef NANORESEAU_MC6854_H
#define NANORESEAU_MC6854_H

#include <stddef.h>
#include <stdint.h>

/* Bits d'état (sous-ensemble documenté du vrai MC6854). */
#define SR1_RDA  0x01u   /* octet reçu disponible (Receiver Data Available) */
#define SR1_TDRA 0x40u   /* registre d'émission disponible (toujours prêt ici) */
#define SR2_AP   0x01u   /* adresse présente : l'octet à lire est le 1er d'une trame */
#define SR2_FV   0x02u   /* trame valide reçue en entier (Frame Valid, FCS correct) */
#define SR2_ERR  0x08u   /* FCS incorrect sur la dernière trame présentée */

/* Bits de contrôle CR1 gérés (reset). */
#define CR1_RX_RESET 0x40u
#define CR1_TX_RESET 0x80u

#define MC6854_ACCEPTE_TOUT (-1)   /* pas de filtrage d'adresse */
#define MC6854_TRAME_MAX 4100u     /* charge + FCS d'une trame */

typedef void (*mc6854_emet_fn)(void *ctx, const uint8_t *trame, size_t n);

typedef struct mc6854 mc6854_t;

mc6854_t *mc6854_cree(void);
void mc6854_libere(mc6854_t *m);
void mc6854_reset(mc6854_t *m);

/* Rappel appelé quand une trame complète (charge + FCS) est prête à partir sur le bus. */
void mc6854_rappel_emission(mc6854_t *m, mc6854_emet_fn fn, void *ctx);

/* Adresse de station pour la reconnaissance en réception (0 à 255), ou
 * MC6854_ACCEPTE_TOUT pour tout recevoir. Comparée au 1er octet de la trame. */
void mc6854_adresse(mc6854_t *m, int adresse);

/* Présente une trame reçue sur le bus (charge + FCS). */
void mc6854_recoit(mc6854_t *m, const uint8_t *trame, size_t n);

/* Accès processeur : 4 registres (reg 0 à 3). */
uint8_t mc6854_lit(mc6854_t *m, unsigned reg);
void mc6854_ecrit(mc6854_t *m, unsigned reg, uint8_t valeur);

#endif
