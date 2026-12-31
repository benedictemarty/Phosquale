/* SPDX-License-Identifier: EUPL-1.2 */
/* Séance Dynastar sur la disquette du catalogue, un seul lecteur : aide, texte, Ctrl+N puis X, relecture.
 * test_paquet_dynastar ENTRÉE.imd SORTIE.imd IMAGES [MONITEUR] : la disquette obtenue et quatre images sont à juger. */
#include "squale.h"
#include <stdio.h>
#include <stdlib.h>

static squale_t *m;
static const char *images;
static void attends(int n) { while (n--) { squale_frame(m); m->audio_len = 0; } }
static void tape(const char *s, int apres)
{
    squale_type(m, s);
    for (int i = 0; m->type[m->type_pos] && i < 5000; i++) attends(1);
    attends(apres);
}
static void image(const char *nom)
{
    char p[400];
    snprintf(p, sizeof p, "%s-%s.ppm", images, nom);
    if (!squale_screenshot(m, p)) { perror(p); exit(2); }
}
int main(int argc, char **argv)
{
    if (argc < 4) return 2;
    m = calloc(1, sizeof *m);
    images = argv[3];
    squale_init(m);
    if (argc > 4) { if (!squale_load_rom(m, argv[4])) return 2; } else squale_open_rom(m);
    m->fdc_on = true;
    if (!(m->fdc.disk[0] = disk_open(argv[1]))) return 2;
    squale_reset(m);
    attends(900); tape("\n", 500);
    tape("LIST DYNASTAR\n", 900); image("aide");
    tape("DS LETTRE.TXT\n", 4000);
    tape("CHERS AMIS,\n", 300); tape("VOICI DYNASTAR SUR LE SQUALE.\n", 500); image("ecran");
    int r, b; bool maj;
    key_lookup('N', &r, &b, &maj);
    m->mods |= K_CTRL; attends(3); key_set(m, r, b, true); attends(5); key_set(m, r, b, false); attends(3); m->mods &= (uint8_t)~K_CTRL;
    attends(900); image("menu");
    tape("X", 3500);
    tape("LIST LETTRE.TXT\n", 900); image("fin");
    return !disk_save(m->fdc.disk[0], argv[2]);
}
