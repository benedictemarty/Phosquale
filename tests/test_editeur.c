/* SPDX-License-Identifier: EUPL-1.2 */
/* Éditeur de pages Vidéotex (E20.3c) : saisie G0/G1, curseur, couleurs, sérialisation .VDT. */
#include "check.h"
#include "state.h"
#include <stdio.h>
#include <stdlib.h>

/* adresses : grille, plan de couleurs et tampon .VDT de la cartouche, file clavier et variables */
enum {
    GRID = 0x6000, COLGRID = 0x6400, VDTBUF = 0x6800,
    NFILE = 0xEF73, KFILE = 0xEF74,   /* nfile, file[0] du moniteur */
    CX = 0xC3B3, CY = 0xC3B4, CURCOL = 0xC3B6 /* variables de editeur.asm */
};

static squale_t *m;
static config_t c;

static void frames(int n) { while (n-- > 0) squale_frame(m); }

/* injecte une touche dans la file du moniteur, attend qu'elle soit lue, puis laisse traiter */
static void key(uint8_t k)
{
    m->ram[KFILE] = k;
    m->ram[NFILE] = 1;
    for (int i = 0; i < 80 && m->ram[NFILE]; i++) squale_frame(m);
    frames(6);
}

int main(void)
{
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    config_init(&c);
    if (!squale_load_rom(m, "rom/moniteur.bin")) { printf("editeur : moniteur libre absent, cartouche non essayée\n"); squale_free(m); free(m); return 0; }
    if (!squale_load_cart(m, "cartouches/editeur.rom")) { printf("editeur : cartouche absente\n"); squale_free(m); free(m); return 0; }
    squale_reset(m);
    frames(300);                                 /* amorce + page vide + affichage des 24 rangées */

    /* page vide : grille d'espaces, couleur par défaut (blanc sur noir), curseur en haut à gauche */
    CHECK_EQ(m->ram[GRID], 0x20);
    CHECK_EQ(m->ram[GRID + 40 * 24 - 1], 0x20);
    CHECK_EQ(m->ram[COLGRID], 0x70);
    CHECK_EQ(m->ram[CURCOL], 0x70);
    CHECK_EQ(m->ram[CX], 0);
    CHECK_EQ(m->ram[CY], 0);

    /* saisie « HI » en couleur par défaut */
    key('H');
    key('I');
    CHECK_EQ(m->ram[GRID + 0], 'H');
    CHECK_EQ(m->ram[GRID + 1], 'I');
    CHECK_EQ(m->ram[COLGRID + 0], 0x70);
    CHECK_EQ(m->ram[CX], 2);

    /* encre verte (Télétel 2) par ESC $42, puis « G » */
    key(0x1B);
    key(0x42);
    CHECK_EQ(m->ram[CURCOL], 0x20);              /* encre 2, fond 0 */
    key('G');
    CHECK_EQ(m->ram[GRID + 2], 'G');
    CHECK_EQ(m->ram[COLGRID + 2], 0x20);
    CHECK_EQ(m->ram[CX], 3);

    /* flèche bas : descend d'une ligne, colonne gardée ; la couleur courante reste verte */
    key(0x0A);
    CHECK_EQ(m->ram[CY], 1);
    CHECK_EQ(m->ram[CX], 3);
    key('X');
    CHECK_EQ(m->ram[GRID + 40 * 1 + 3], 'X');
    CHECK_EQ(m->ram[COLGRID + 40 * 1 + 3], 0x20);

    /* retour en haut puis retour chariot : colonne 0, ligne suivante */
    key(0x0B);
    CHECK_EQ(m->ram[CY], 0);
    key(0x0D);
    CHECK_EQ(m->ram[CX], 0);
    CHECK_EQ(m->ram[CY], 1);

    /* première sérialisation (CTRL-C) : flux .VDT avec attributs Télétel ESC (rangée 0, tout en G0) */
    key(0x03);
    CHECK_EQ(m->ram[VDTBUF + 0], 0x0C);          /* FF : efface */
    CHECK_EQ(m->ram[VDTBUF + 1], 0x1F);          /* US */
    CHECK_EQ(m->ram[VDTBUF + 2], 0x40);          /* rangée 0 */
    CHECK_EQ(m->ram[VDTBUF + 3], 0x41);          /* colonne 1 */
    CHECK_EQ(m->ram[VDTBUF + 4], 0x1B);          /* ESC */
    CHECK_EQ(m->ram[VDTBUF + 5], 0x47);          /* encre blanc (7) : $40+7 */
    CHECK_EQ(m->ram[VDTBUF + 6], 0x1B);          /* ESC */
    CHECK_EQ(m->ram[VDTBUF + 7], 0x50);          /* fond noir (0) : $50+0 */
    CHECK_EQ(m->ram[VDTBUF + 8], 'H');
    CHECK_EQ(m->ram[VDTBUF + 9], 'I');           /* même couleur : pas de ré-émission */
    CHECK_EQ(m->ram[VDTBUF + 10], 0x1B);         /* ESC : couleur changée */
    CHECK_EQ(m->ram[VDTBUF + 11], 0x42);         /* encre verte (2) : $40+2 */
    CHECK_EQ(m->ram[VDTBUF + 14], 'G');

    /* mode graphique G1 (SO) : drapeau bit 7 dans la couleur courante, reporté sur la case */
    key(0x0E);                                   /* SO = CTRL-N */
    CHECK_EQ(m->ram[CURCOL], 0xA0);              /* G1 + encre verte */
    key('a');                                    /* caractère mosaïque en (1,0) */
    CHECK_EQ(m->ram[GRID + 40 * 1 + 0], 'a');
    CHECK_EQ(m->ram[COLGRID + 40 * 1 + 0], 0xA0);
    key(0x0F);                                   /* SI = CTRL-O : retour en G0 */
    CHECK_EQ(m->ram[CURCOL], 0x20);

    /* seconde sérialisation : la case G1 est précédée de SO ($0E) dans le flux .VDT */
    key(0x03);
    int p = -1;
    for (int i = 0; i < 2000; i++)
        if (m->ram[VDTBUF + i] == 0x0E) { p = i; break; }
    CHECK(p >= 0);                               /* SO présent */
    CHECK_EQ(m->ram[VDTBUF + p + 1], 0x1B);      /* puis couleur ESC ... */
    CHECK_EQ(m->ram[VDTBUF + p + 2], 0x42);      /* encre verte */
    CHECK_EQ(m->ram[VDTBUF + p + 3], 0x1B);
    CHECK_EQ(m->ram[VDTBUF + p + 4], 0x50);      /* fond noir */
    CHECK_EQ(m->ram[VDTBUF + p + 5], 'a');       /* le code mosaïque */

    squale_free(m);
    free(m);
    return done("editeur");
}
