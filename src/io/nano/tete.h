/* SPDX-License-Identifier: EUPL-1.2 */
/* Tête de réseau (serveur) du Nanoréseau — « mode fidèle » (docs/mode-fidele.md, F5).
 *
 * La tête tient le rôle du maître (station 0) sur le bus. Elle détient un petit
 * catalogue de logiciels et répond aux requêtes de chargement : un poste envoie une
 * trame d'initialisation (destinataire 0, CTR = NRP_CTR_INIT) dont l'information est
 * le nom du logiciel ; la tête renvoie au demandeur le contenu du logiciel dans une
 * trame d'information (ou, si le nom est inconnu, une trame de service sans
 * information, valant refus). */
#ifndef NANORESEAU_TETE_H
#define NANORESEAU_TETE_H

#include "bus.h"
#include "mc6854.h"
#include "nrp.h"

#define TETE_CATALOGUE_MAX 16
#define TETE_NOM_MAX 16

typedef struct tete tete_t;

tete_t *tete_cree(void);
void tete_libere(tete_t *t);

/* Ajoute un logiciel au catalogue (copie le nom et le contenu). Renvoie 1, ou 0 si
 * le catalogue est plein, le nom trop long ou le contenu trop grand. */
int tete_ajoute(tete_t *t, const char *nom, const uint8_t *data, size_t n);

/* Attache la tête au bus comme maître (station 0). Renvoie 1, ou 0 en cas d'échec. */
int tete_attache(tete_t *t, bus_t *bus);

/* Traite une éventuelle requête reçue (à appeler après chaque bus_tourne). */
void tete_tourne(tete_t *t);

/* Diagnostics : requêtes servies (logiciel trouvé) et refusées (nom inconnu). */
int tete_servies(const tete_t *t);
int tete_refusees(const tete_t *t);

#endif
