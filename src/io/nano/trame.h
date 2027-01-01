/* SPDX-License-Identifier: EUPL-1.2 */
/* Trames du Nano-Réseau : le format d'échange entre les postes et le maître.
 * Portable (C11, aucune dépendance) : sert l'hôte POSIX comme les cibles FPGA.
 *
 * Une trame = en-tête de 5 octets puis la charge :
 *   [dst] [src] [type] [long_h] [long_b] charge...
 *   dst, src : 0 = maître, 1 à 31 = postes, 255 = diffusion (dst seulement)
 *   type     : voir l'énumération ci-dessous
 *   long     : taille de la charge, 16 bits gros-boutien (0 à TRAME_CHARGE_MAX)
 *
 * Le maître fait autorité sur src : il le réécrit d'après la connexion émettrice. */
#ifndef TRAME_H
#define TRAME_H
#include <stddef.h>
#include <stdint.h>

enum { TRAME_ENTETE = 5, TRAME_CHARGE_MAX = 4096, TRAME_MAX = TRAME_ENTETE + TRAME_CHARGE_MAX };
enum { NANO_DIFFUSION = 255, NANO_MAITRE = 0, NANO_POSTE_MAX = 31 };
enum { T_BONJOUR = 1, T_DONNEES = 2 };      /* BONJOUR : charge = 1 octet, le numéro demandé par le poste */

/* Écrit une trame dans buf (cap octets). Renvoie sa taille totale, ou 0 si elle ne tient pas. */
size_t trame_ecrit(uint8_t *buf, size_t cap, uint8_t dst, uint8_t src, uint8_t type, const uint8_t *charge, size_t n);

/* Regarde le début de buf (avail octets disponibles) :
 *  1  : une trame complète est là ; *total reçoit sa taille (en-tête + charge) ;
 *  0  : il en manque (attendre plus d'octets) ;
 * -1  : en-tête invalide (charge trop grande). */
int trame_complete(const uint8_t *buf, size_t avail, size_t *total);

/* Lecture des champs d'une trame complète. */
static inline uint8_t trame_dst(const uint8_t *t) { return t[0]; }
static inline uint8_t trame_src(const uint8_t *t) { return t[1]; }
static inline uint8_t trame_type(const uint8_t *t) { return t[2]; }
static inline size_t trame_long(const uint8_t *t) { return (size_t)t[3] << 8 | t[4]; }
static inline const uint8_t *trame_charge(const uint8_t *t) { return t + TRAME_ENTETE; }
#endif
