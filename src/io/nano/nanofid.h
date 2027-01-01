/* SPDX-License-Identifier: EUPL-1.2 */
/* Coupleur Nano-Réseau « fidèle » vu du bus du Squale (option --nano-fidele).
 *
 * À la différence du coupleur inventé (nano.h), celui-ci reproduit le vrai
 * protocole Nanoréseau Thomson : un contrôleur MC6854 (ADLC) sur un bus RS-485
 * partagé en CSMA, trames HDLC, protocole à en-tête de 3 octets. Le Squale le voit
 * par les registres du MC6854.
 *
 * Registres sur la fenêtre $F0B0 (indice = a & 7) :
 *   0..3 : les 4 registres du MC6854 (état/contrôle, FIFO Rx/Tx)
 *   4    : numéro de station (lecture)
 * Une tête de réseau locale peut être attachée (nanofid_tete) pour servir des
 * chargements de logiciels à l'intérieur d'un seul émulateur. */
#ifndef PHOSQUALE_NANOFID_H
#define PHOSQUALE_NANOFID_H

#include <stddef.h>
#include <stdint.h>

typedef struct nanofid nanofid_t;

nanofid_t *nanofid_open(uint8_t station);
void nanofid_close(nanofid_t *c);
void nanofid_reset(nanofid_t *c);

/* Fait avancer le bus interne (draine le trafic en attente). */
void nanofid_run(nanofid_t *c, uint32_t cycles);

uint8_t nanofid_peek(nanofid_t *c, unsigned reg);   /* sans effet de bord (débogueur) */
uint8_t nanofid_read(nanofid_t *c, unsigned reg);
void nanofid_write(nanofid_t *c, unsigned reg, uint8_t valeur);

uint8_t nanofid_station(const nanofid_t *c);

/* Attache (au besoin crée) une tête de réseau locale et lui ajoute un logiciel.
 * Renvoie 1, ou 0 en cas d'échec. */
int nanofid_tete(nanofid_t *c, const char *nom, const uint8_t *data, size_t n);

/* Relie le coupleur à un bus fidèle distant (serveur nanobus sur HOTE:PORT) au lieu
 * du bus interne : plusieurs émulateurs partagent alors un même bus. Renvoie 1, ou 0
 * en cas d'échec de connexion. */
int nanofid_relie(nanofid_t *c, const char *hote, uint16_t port);

#endif
