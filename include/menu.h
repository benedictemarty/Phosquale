/* SPDX-License-Identifier: EUPL-1.2 */
/* Écran de configuration (F1) : 80 x 30 caractères, indépendant de SDL. La machine est arrêtée pendant qu'il est ouvert. */
#ifndef PHOSQUALE_MENU_H
#define PHOSQUALE_MENU_H
#include "config.h"

enum { MENU_W = 640, MENU_H = 480, MENU_FILES = 512 };
enum { K_UP = 256, K_DOWN, K_LEFT, K_RIGHT, K_ENTER, K_DEL, K_ESC, K_HOME, K_END, K_PGUP, K_PGDN };     /* sinon : une lettre */
enum { I_ROM, I_CART, I_TAPE, I_PLAY, I_TURBO, I_DISK1, I_DISK2, I_PROTECT, I_VOLUME, I_SCALE, I_FULL, I_PRINTER, I_MODEM, I_STATE, I_RESET, I_SAVE, I_RESUME, I_COUNT };

typedef struct {
    bool open, browsing, editing, error;   /* editing : saisie de l'adresse du modem ; les lettres viennent alors du texte tapé */
    int cursor, file, top, nfiles;
    char text[LINE_CAP], msg[MSG_CAP], files[MENU_FILES][PATH_CAP];
    squale_t *m;
    config_t *c;
    const char *cfg_path;                  /* NULL : pas de fichier de configuration */
    bool window;                           /* à traiter puis effacer par la fenêtre : taille ou plein écran */
} menu_t;

void menu_open(menu_t *n, squale_t *m, config_t *c, const char *cfg_path);
void menu_key(menu_t *n, int key);
void menu_draw(const menu_t *n, uint8_t *rgb);               /* MENU_W x MENU_H x 3 */
#endif
