/* SPDX-License-Identifier: EUPL-1.2 */
/* Débogueur en mode texte et désassembleur 6809. */
#ifndef PHOSQUALE_DEBUG_H
#define PHOSQUALE_DEBUG_H
#include "squale.h"
#include <stdio.h>

typedef uint8_t (*peek_fn)(const void *ud, uint16_t a);
/* Écrit l'instruction placée en pc (64 caractères au plus) et rend sa longueur ; un code inconnu donne « FCB $xx ». */
int disasm6809(peek_fn peek, const void *ud, uint16_t pc, char out[64]);

void debug_open(FILE *in, FILE *out, bool interactive);   /* arrêté sur la première instruction */
void debug_break(void);                    /* s'arrête à la prochaine instruction ; appelable depuis un signal */
bool debug_active(void);
bool debug_quit(void);                     /* commande q, ou fin de l'entrée */
void debug_frame(squale_t *m);             /* comme squale_frame, en tenant compte des arrêts */
#endif
