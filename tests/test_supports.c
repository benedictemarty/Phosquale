/* SPDX-License-Identifier: EUPL-1.2 */
/* Invasion en cassette, en disquette qui démarre seule et en commande de SQLDOS : test_supports JEU SYMBOLES IMAGE CASSETTE DISQUETTE DISQUETTE_SQLDOS.
 * SQLDOS ne démarre pas encore avec le moniteur d'origine : essayé avec le moniteur libre seulement. Avec chaque moniteur : le jeu arrive au titre, sa mémoire est celle de la cartouche, une partie commence, Échap rend la main. */
#include "check.h"
#include "squale.h"
#include <stdlib.h>
#include <string.h>

static uint8_t jeu[0x3000];
static uint8_t image[0x8000];
static size_t taille, timage;
static struct { char nom[32]; unsigned v; } s[1024];
static int ns;

static unsigned S(const char *n)
{
    for (int i = 0; i < ns; i++) if (!strcmp(s[i].nom, n)) return s[i].v;
    printf("symbole absent : %s\n", n);
    exit(1);
}
static void images(squale_t *m, int n) { while (n--) { type_tick(m); squale_frame(m); } }
static void touche(squale_t *m, int row, int bit, int n) { key_set(m, row, bit, true); images(m, n); key_set(m, row, bit, false); images(m, 30); }

static void essai(const char *nom, const char *rom, const char *bande, const char *disque, bool dos, const char *texte)
{
    squale_t *m = calloc(1, sizeof *m);
    if (!m) exit(1);
    squale_init(m);
    if (rom) CHECK(squale_load_rom(m, rom)); else squale_open_rom(m);
    if (bande) CHECK(squale_load_tape(m, bande));
    if (disque) CHECK(squale_load_disk(m, 0, disque));
    squale_reset(m);
    images(m, 1000);
    if (dos) { CHECK(squale_type(m, "\n")); images(m, 400); }
    if (texte) CHECK(squale_type(m, texte));
    int i = 0;
    for (; i < 20000 && (memcmp(m->ram + 0xC100, jeu, taille) || memcmp(m->ram + 0x4000, image, timage)); i++) images(m, 1);
    /* pas pendant un changement de page du titre */
    for (int k = 0; k < 600; k++) { int d = m->ram[S("duree")] << 8 | m->ram[S("duree") + 1]; if (d > 20 && d < 300) break; images(m, 1); }
    bool charge = !memcmp(m->ram + 0xC100, jeu, taille) && !memcmp(m->ram + 0x4000, image, timage), titre = m->ram[S("duree")] < 2 && m->ram[S("duree") + 1];
    CHECK(charge); CHECK(titre);
    touche(m, 4, 4, 5);
    images(m, 330);                                         /* l'annonce de la manche */
    CHECK_EQ(m->ram[S("vies")], 3); CHECK_EQ(m->ram[S("nenv")], 55);
    CHECK(m->ram[S("tictac")] << 8 | m->ram[S("tictac") + 1]);
    touche(m, 2, 1, 4); touche(m, 2, 1, 5);
    CHECK(m->cpu.pc >= 0xF000 || m->cpu.pc < 0xC100 || memcmp(m->ram + 0xC100, jeu, taille));
    if (failures) printf("  %s, moniteur %s : %d images, PC %04X\n", nom, rom ? "d'origine" : "libre", i, m->cpu.pc);
    squale_free(m);
    free(m);
}

int main(int argc, char **argv)
{
    if (argc != 7) return 2;
    FILE *f = fopen(argv[1], "rb");
    if (!f) return 1;
    taille = fread(jeu, 1, sizeof jeu, f);
    fclose(f);
    f = fopen(argv[3], "rb");
    if (!f) return 1;
    timage = fread(image, 1, sizeof image, f);
    fclose(f);
    f = fopen(argv[2], "r");
    if (!f) return 1;
    while (ns < 1024 && fscanf(f, "%31s %x", s[ns].nom, &s[ns].v) == 2) ns++;
    fclose(f);
    CHECK(taille > 4000 && timage > 4000);
    const char *origine = "roms/sqmon_2r1.bin";
    f = fopen(origine, "rb");
    if (f) fclose(f);
    for (int k = 0; k < (f ? 2 : 1); k++) {
        const char *rom = k ? origine : NULL;
        essai("cassette", rom, argv[4], NULL, false, "e");
        essai("disquette", rom, NULL, argv[5], false, NULL);
        if (!rom) essai("SQLDOS", rom, NULL, argv[6], true, "INVASION\n");
    }
    return done("Invasion en cassette et en disquette");
}
