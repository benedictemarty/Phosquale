/* SPDX-License-Identifier: EUPL-1.2 */
/* Cadre HDLC du coupleur Nanoréseau — « mode fidèle » (voir docs/mode-fidele.md).
 *
 * Le vrai Nanoréseau Thomson utilise un contrôleur MC6854 (ADLC) qui délimite les
 * trames par des fanions 0x7E et les protège par une séquence de contrôle de trame
 * (FCS). Ce module fournit ce FCS et l'encapsulation au niveau octet.
 *
 * FCS = CRC-16/X-25 tel que HDLC : polynôme 0x1021 réfléchi (0x8408), valeur
 * initiale 0xFFFF, complément final ; transmis octet de poids faible d'abord.
 * (La transparence par bit-stuffing et l'émission des fanions sont le rôle du
 * MC6854 lui-même ; ce module travaille sur le contenu encadré.) */
#ifndef NANORESEAU_HDLC_H
#define NANORESEAU_HDLC_H

#include <stddef.h>
#include <stdint.h>

#define HDLC_FANION 0x7Eu          /* fanion d'ouverture / de fermeture */

/* FCS calculé sur les n octets d'une trame (adresse + contrôle + information). */
uint16_t hdlc_fcs(const uint8_t *donnees, size_t n);

/* Recopie charge[0..n-1] dans out, puis ajoute les 2 octets de FCS (poids faible
 * d'abord). Renvoie le nombre d'octets écrits (n + 2), ou 0 si cap < n + 2. */
size_t hdlc_ferme(uint8_t *out, size_t cap, const uint8_t *charge, size_t n);

/* Vérifie une trame « charge + FCS » de `total` octets (total >= 2).
 * Renvoie 1 si le FCS est correct, 0 sinon. */
int hdlc_verifie(const uint8_t *trame, size_t total);

#endif
