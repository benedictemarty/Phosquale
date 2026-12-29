/* SPDX-License-Identifier: EUPL-1.2 */
/* Processeur graphique EF9365, monté comme sur le Squale : 256 x 256, quatre plans. */
#ifndef PHOSQUALE_EF9365_H
#define PHOSQUALE_EF9365_H
#include <stdbool.h>
#include <stdint.h>

#define EF_LINE 112u                       /* périodes de 1,75 MHz par ligne : 64 us */
#define EF_LINES 312u
#define EF_FIRST 37u                       /* lignes affichées : 38 à 293 sur la notice, qui compte depuis 1 */
#define EF_VISIBLE 256u
#define EF_CHARSET 480                     /* 96 caractères de 5 x 8 points, 5 octets chacun */

typedef struct {                           /* commande en cours */
    uint8_t op, code, p, q, seg, run;      /* nature ; caractère et agrandissement ; morceau du pointillé et points faits */
    int16_t dx, dy;                        /* vecteur : projections ; caractère : point de départ */
    int32_t err;
    uint32_t left;                         /* vecteur : points restants ; caractère : points faits */
} ef_trace_t;

typedef struct {
    uint8_t reg[16];
    uint8_t vram[256 * 256];               /* une couleur par point, ligne 0 en haut */
    uint8_t seen[256 * 256];               /* ce que l'écran a montré : chaque ligne telle qu'au passage du faisceau */
    uint8_t color;                         /* bits 0 à 3 de REG1 */
    uint8_t latch[4];                      /* quatre points lus par la commande $0F */
    uint8_t irq;                           /* bits 4 à 6 du registre d'état */
    uint32_t tick;                         /* position dans l'image */
    uint32_t start, busy, frames;          /* commande en cours : mise en route, cycles de tracé restants, débuts d'affichage attendus */
    ef_trace_t trace;
    uint8_t charset[EF_CHARSET];
    uint8_t lp;                            /* séquence du crayon : 0 finie, 1 attend l'affichage, 2 en cours */
    bool lp_white;                         /* commande $08 : écran tout blanc jusqu'au passage du faisceau */
    uint32_t lp_at;                        /* instant où le crayon voit le faisceau, 0 : jamais */
    uint32_t pen;                          /* 0 : écarté de l'écran ; sinon 1 + (ligne depuis le haut << 8 | colonne) */
} ef9365_t;

bool ef_ready(const ef9365_t *e);
void ef_reset(ef9365_t *e);
void ef_run(ef9365_t *e, uint32_t ticks);  /* avance de ticks périodes de 1,75 MHz */
uint8_t ef_peek(const ef9365_t *e, int r);
uint8_t ef_read(ef9365_t *e, int r);
void ef_write(ef9365_t *e, int r, uint8_t v);
bool ef_valid(const ef9365_t *e);          /* contenu repris d'un instantané */
extern const uint8_t open_charset[EF_CHARSET];               /* rom/caracteres.txt */
void ef_builtin_charset(ef9365_t *e);      /* caractères libres, pas ceux de la puce */
#endif
