/* SPDX-License-Identifier: EUPL-1.2 */
/* Imprimante : texte brut, ou papier simulé écrit en PNG. */
#ifndef PHOSQUALE_PRINTER_H
#define PHOSQUALE_PRINTER_H
#include <stdbool.h>
#include <stdint.h>

enum { PRN_NONE, PRN_TEXT, PRN_EPSON, PRN_COUNT };
extern const char *const printer_names[PRN_COUNT], *const printer_ids[PRN_COUNT];
typedef struct printer printer_t;

int printer_find(const char *id);                            /* -1 : inconnue */
/* path : fichier de texte, complété s'il existe, ou racine des images (« x.png » donne x-001.png, x-002.png...) ;
 * rien n'est créé avant le premier octet */
printer_t *printer_open(int type, const char *path);
void printer_byte(printer_t *p, uint8_t v);
void printer_frame(printer_t *p);                            /* à chaque image : écrit la page en cours après une seconde de repos */
void printer_close(printer_t *p);
const char *printer_file(const printer_t *p);                /* dernier fichier écrit, ou "" */
const uint8_t *printer_paper(const printer_t *p, int *w, int *h);     /* un octet par point, 0 : papier ; pour les tests */
/* PNG en palette, sans dépendance ; ppm : pixels par mètre */
bool png_write(const char *path, const uint8_t *px, int w, int h, const uint8_t (*pal)[3], int colors, uint32_t ppm);
#endif
