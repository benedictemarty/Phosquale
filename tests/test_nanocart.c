/* SPDX-License-Identifier: EUPL-1.2 */
/* Pilote Nano-Réseau en cartouche (E21, étape 8) : du VRAI code 6809 conduit le MC6854.
 * La cartouche nanopost.rom demande le logiciel « JEU » à une tête de réseau locale,
 * reçoit la réponse par le coupleur et range la charge en RAM ($0400 = longueur,
 * $0401... = octets). On vérifie ce que la cartouche a rangé. */
#include "squale.h"
#include "check.h"
#include <stdlib.h>
#include <string.h>

int main(void)
{
    squale_t *m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);

    if (!squale_load_rom(m, "rom/moniteur.bin")) { printf("coupleur en cartouche : moniteur libre absent, non essayé\n"); squale_free(m); free(m); return 0; }
    if (!squale_load_cart(m, "cartouches/nanopost.rom")) { printf("coupleur en cartouche : cartouche absente, non essayé\n"); squale_free(m); free(m); return 0; }

    /* Coupleur station 3, tête locale détenant le logiciel « JEU ». */
    const uint8_t jeu[] = {0x20, 'J', 'E', 'U', 0x00, 0x42};
    squale_plug_nano(m, nano_open(3));
    CHECK(m->nano != NULL);
    CHECK(nano_tete(m->nano, "JEU", jeu, sizeof jeu));

    squale_reset(m);
    for (int i = 0; i < 120; i++) squale_frame(m);    /* amorce + requête + réponse */

    /* La cartouche a rangé la longueur en $0400 et la charge à partir de $0401. */
    CHECK_EQ(m->ram[0x0400], sizeof jeu);
    CHECK(!memcmp(&m->ram[0x0401], jeu, sizeof jeu));

    squale_free(m); free(m);
    return done("coupleur Nano-Réseau en cartouche");
}
