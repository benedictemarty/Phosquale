/* SPDX-License-Identifier: EUPL-1.2 */
/* Séance au clavier sur une disquette : seance ENTRÉE.imd SORTIE.imd PAPIER [MONITEUR] < pas, PAPIER « - » : pas d'imprimante.
 * Écrit pour la disquette atelier (test_paquet_atelier.sh). Pas : t TEXTE (\n : Ret) ; c X : Ctrl+X ; a N : attend N images ; p FICHIER : image de l'écran. */
#include "squale.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static squale_t *m;
static void attends(int n) { while (n--) { squale_frame(m); m->audio_len = 0; } }
int main(int argc, char **argv)
{
    char l[300], *p;
    if (argc < 4) return 2;
    m = calloc(1, sizeof *m);
    squale_init(m);
    if (argc > 4) { if (!squale_load_rom(m, argv[4])) return 2; } else squale_open_rom(m);
    m->fdc_on = true;
    if (!(m->fdc.disk[0] = disk_open(argv[1]))) return 2;
    if (strcmp(argv[3], "-")) squale_plug_printer(m, printer_open(PRN_TEXT, argv[3]));
    squale_reset(m);
    while (fgets(l, sizeof l, stdin)) {
        l[strcspn(l, "\n")] = 0;
        if (*l == 't') {
            while ((p = strstr(l, "\\n"))) { *p = '\n'; memmove(p + 1, p + 2, strlen(p + 2) + 1); }
            if (!squale_type(m, l + 2)) return 2;
            for (int i = 0; m->type[m->type_pos] && i < 5000; i++) attends(1);
        } else if (*l == 'c') {
            int r, b; bool maj;
            if (!key_lookup(l[2], &r, &b, &maj)) return 2;
            m->mods |= K_CTRL; attends(3); key_set(m, r, b, true); attends(5); key_set(m, r, b, false); attends(3); m->mods &= (uint8_t)~K_CTRL;
        } else if (*l == 'a') attends(atoi(l + 2));
        else if (*l == 'p') { if (!squale_screenshot(m, l + 2)) return 2; }
        else return 2;
    }
    attends(60);
    if (m->printer) squale_plug_printer(m, NULL);
    return !disk_save(m->fdc.disk[0], argv[2]);
}
