/* SPDX-License-Identifier: EUPL-1.2 */
/* Coupleur Nano-Réseau pour le Squale d'Apollo 7, vu du bus en F0B0-F0BF : un réseau local de salle de
 * classe, un maître et des postes.
 * Inventé pour le Squale (aucun matériel d'époque ne l'a eu), dans l'esprit du Nano-Réseau Léanord du
 * Plan Informatique pour Tous : le maître distribue les logiciels aux postes, sert un disque commun et
 * relaie les messages. Voir README.md.
 * Code autonome et portable (C11, aucune dépendance) : il sert l'émulateur Phosquale comme les cibles
 * FPGA du Squale (nano20k_squale, ulx3s_squale). Ici, seule la carte vue du bus ; le transport entre
 * postes vient dans une version suivante. */
#ifndef NANO_H
#define NANO_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct nano nano_t;

/* Les quatre registres vus par le Squale en F0B0-F0BF (indice a & 3). */
enum { NR_ETAT, NR_DONNEE, NR_SIGNATURE, NR_VERSION };       /* NR_ETAT en écriture : commande */
enum { NR_SIGNATURE_VAL = 0x4E, NR_VERSION_VAL = 1 };        /* 'N' comme Nano ; distinct de la Wi-Fi (0x50) */
enum { N_RECU = 1, N_LIBRE = 2, N_CONNECTE = 4, N_MAITRE = 8 };   /* bits de l'état */
enum { N_CMD_RAZ = 1 };                                      /* commandes écrites dans NR_ETAT */

nano_t *nano_open(void);
void nano_close(nano_t *n);
void nano_reset(nano_t *n);                /* remise à zéro du Squale : vide les deux files */
void nano_run(nano_t *n, uint32_t cycles); /* pas de la machine ; servira au transport (version suivante) */
uint8_t nano_peek(const nano_t *n, int a); /* a : 0 à 3 ; sans effet de bord */
uint8_t nano_read(nano_t *n, int a);
void nano_write(nano_t *n, int a, uint8_t v);

/* Côté hôte (transport, maître, essais) : livre à la station / prend ce qu'elle a émis. */
size_t nano_deliver(nano_t *n, const uint8_t *d, size_t len);  /* vers le Squale ; renvoie le nombre pris */
size_t nano_take(nano_t *n, uint8_t *d, size_t len);           /* du Squale ; renvoie le nombre rendu */
void nano_set_link(nano_t *n, bool up);                        /* liaison au maître montée ou coupée */
void nano_set_master(nano_t *n, bool master);                  /* ce poste joue-t-il le rôle de maître */
void nano_set_station(nano_t *n, uint8_t station);             /* 0 = maître, 1 à 31 = postes */
uint8_t nano_station(const nano_t *n);
#endif
