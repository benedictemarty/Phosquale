/* SPDX-License-Identifier: EUPL-1.2 */
/* Version pour navigateur : ce que la page web/phosquale.js appelle. Les fichiers passent par le système de fichiers en mémoire d'Emscripten. */
#include "config.h"
#include <emscripten.h>
#include <stdlib.h>
#include <string.h>
#define PAPIER "/papier.txt"
#define EXPORTE EMSCRIPTEN_KEEPALIVE

static squale_t *m;
static config_t c;
static char msg[MSG_CAP];
static uint8_t points[65536 * 4];

EXPORTE bool web_debut(void)
{
    if (m) return true;
    if (!(m = calloc(1, sizeof *m))) return false;
    squale_init(m);
    config_init(&c);
    media_set_rom(m, ROM_OPEN);
    squale_plug_printer(m, printer_open(PRN_TEXT, PAPIER));
    squale_plug_wifi(m, wifi_open());                         /* pour N: ; net.c n'y laisse passer que le site de la page */
    media_restart(m);
    return true;
}

/* Une image de la machine ; rend le nombre d'échantillons de son, -1 si la bande est en train d'être lue (à passer en accéléré) */
EXPORTE int web_image(void)
{
    m->audio_len = 0;
    squale_frame(m);
    return squale_tape_busy(m) ? -1 : (int)m->audio_len;
}
EXPORTE int16_t *web_son(void) { return m->audio; }
EXPORTE uint8_t *web_points(void)
{
    for (int i = 0; i < 65536; i++) { memcpy(points + i * 4, palette[m->gdp.seen[i] & 15], 3); points[i * 4 + 3] = 255; }
    return points;
}

/* Touche qui donne ce caractère : rangée * 16 + place, plus 256 s'il faut Shift ; -1 : absent du clavier */
EXPORTE int web_cherche(int car)
{
    int r, b;
    bool s;
    return car > 0 && car < 128 && key_lookup((char)car, &r, &b, &s) ? r << 4 | b | (s ? 256 : 0) : -1;
}
EXPORTE void web_touche(int t, bool bas) { key_set(m, t >> 4 & 7, t & 7, bas); }
EXPORTE void web_mods(int v) { m->mods = (uint8_t)v; squale_inputs(m); }
EXPORTE void web_manette(int i, int v) { m->joy[i & 1] = (uint8_t)v; squale_inputs(m); }
EXPORTE void web_crayon(int x, int y) { squale_pen(m, x, y); }

/* Supports. Le message se lit par web_message */
EXPORTE const char *web_message(void) { return msg; }
EXPORTE bool web_disquette(int lecteur, const char *path) { return media_disk(m, &c, lecteur, *path ? path : NULL, msg); }
EXPORTE bool web_ouvre(const char *path) { return media_drop(m, &c, path, msg); }     /* cartouche, cassette ou moniteur, d'après le nom */
EXPORTE void web_vide(void)
{
    squale_remove_cart(m);
    squale_remove_tape(m);
    for (int i = 0; i < 2; i++) { disk_free(m->fdc.disk[i]); m->fdc.disk[i] = NULL; }
    config_init(&c);
}
EXPORTE int web_etat(int lecteur) { const disk_t *d = m->fdc.disk[lecteur]; return !d ? 0 : d->dirty ? 2 : 1; }    /* 2 : modifiée */
EXPORTE bool web_enregistre(int lecteur, const char *path) { return m->fdc.disk[lecteur] && disk_save(m->fdc.disk[lecteur], path); }
EXPORTE void web_relance(void) { media_restart(m); }
EXPORTE bool web_verrou(void) { return !(m->reg1 & 0x40); }                       /* voyant de verrouillage du clavier */
EXPORTE int web_duree(void) { return (int)(1000000.0 * FRAME_CYCLES / CPU_HZ + 0.5); }   /* une image, en microsecondes */
