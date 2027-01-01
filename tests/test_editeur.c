/* SPDX-License-Identifier: EUPL-1.2 */
/* Éditeur de pages Vidéotex (E20.3c.1) : saisie G0, curseur, sérialisation .VDT. */
#include "check.h"
#include "state.h"
#include <stdio.h>
#include <stdlib.h>

/* adresses : grille et tampon .VDT de la cartouche, file clavier et variables du moniteur */
enum {
    GRID = 0x6000, VDTBUF = 0x6800,
    NFILE = 0xEF73, KFILE = 0xEF74, /* nfile, file[0] */
    CX = 0xC27D, CY = 0xC27E        /* variables de editeur.asm */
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
    frames(250);                                 /* amorce + page vide + affichage des 24 rangées */

    /* page vide : grille d'espaces, curseur en haut à gauche */
    CHECK_EQ(m->ram[GRID], 0x20);
    CHECK_EQ(m->ram[GRID + 40 * 24 - 1], 0x20);
    CHECK_EQ(m->ram[CX], 0);
    CHECK_EQ(m->ram[CY], 0);

    /* saisie « HI » : écrit dans la grille et avance le curseur */
    key('H');
    key('I');
    CHECK_EQ(m->ram[GRID + 0], 'H');
    CHECK_EQ(m->ram[GRID + 1], 'I');
    CHECK_EQ(m->ram[CX], 2);
    CHECK_EQ(m->ram[CY], 0);

    /* flèche bas : descend d'une ligne, colonne gardée */
    key(0x0A);
    CHECK_EQ(m->ram[CY], 1);
    CHECK_EQ(m->ram[CX], 2);
    key('X');
    CHECK_EQ(m->ram[GRID + 40 * 1 + 2], 'X');

    /* flèche gauche puis gauche : borne à la colonne 0 */
    key(0x08);
    CHECK_EQ(m->ram[CX], 2);                      /* X avait avancé à 3 ; retour à 2 */

    /* retour chariot : colonne 0, ligne suivante */
    key(0x0D);
    CHECK_EQ(m->ram[CX], 0);
    CHECK_EQ(m->ram[CY], 2);

    /* sérialisation (CTRL-C) : flux .VDT dans VDTBUF */
    key(0x03);
    CHECK_EQ(m->ram[VDTBUF + 0], 0x0C);          /* FF : efface */
    CHECK_EQ(m->ram[VDTBUF + 1], 0x1F);          /* US : positionnement */
    CHECK_EQ(m->ram[VDTBUF + 2], 0x40);          /* rangée 0 -> $40 */
    CHECK_EQ(m->ram[VDTBUF + 3], 0x41);          /* colonne 1 */
    CHECK_EQ(m->ram[VDTBUF + 4], 'H');
    CHECK_EQ(m->ram[VDTBUF + 5], 'I');

    squale_free(m);
    free(m);
    return done("editeur");
}
