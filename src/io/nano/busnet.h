/* SPDX-License-Identifier: EUPL-1.2 */
/* Transport du bus RS-485 fidèle par TCP — « mode fidèle » (docs/mode-fidele.md, F7).
 *
 * Permet de relier plusieurs émulateurs sur un même bus fidèle : le « maître de bus »
 * est un simple RÉPÉTEUR (le vrai bus RS-485 est un médium bête, sans adressage : il
 * recopie chaque trame à toutes les autres stations, qui filtrent par leur MC6854).
 * Chaque poste relie un MC6854 local au répéteur : ses émissions partent sur la
 * socket, et les trames reçues sont remises à mc6854_recoit.
 *
 * Sur la boucle locale (127.0.0.1). Cadrage sur le flux TCP : préfixe de 2 octets
 * (longueur, poids fort d'abord) suivi de la trame (charge + FCS). */
#ifndef NANORESEAU_BUSNET_H
#define NANORESEAU_BUSNET_H

#include "mc6854.h"
#include <stdint.h>

typedef struct busmaitre busmaitre_t;
typedef struct busposte busposte_t;

busmaitre_t *busmaitre_ouvre(uint16_t port);       /* port 0 : choisi par le système */
uint16_t busmaitre_port(const busmaitre_t *m);
void busmaitre_tourne(busmaitre_t *m);             /* accepte les postes, recopie les trames */
void busmaitre_ferme(busmaitre_t *m);

busposte_t *busposte_ouvre(mc6854_t *adlc, const char *hote, uint16_t port);
void busposte_tourne(busposte_t *p);               /* socket -> mc6854_recoit */
void busposte_ferme(busposte_t *p);

#endif
