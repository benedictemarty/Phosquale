/* SPDX-License-Identifier: EUPL-1.2 */
/* Ce qui change entre Linux et Windows, hors réseau (modem.c). */
#ifndef PHOSQUALE_SYSTEME_H
#define PHOSQUALE_SYSTEME_H
#include <stdbool.h>

void system_start(int argc, char **argv);              /* Windows : console en UTF-8, « \ » des chemins changés en « / » */
void system_path(char *path);                          /* Windows : « \ » changés en « / » ; ailleurs, rien */
bool system_replace(const char *from, const char *to); /* renomme, en écrasant l'ancien fichier */
void system_folder(const char *path);                  /* crée un dossier ; sans effet s'il existe */
bool system_same(const char *a, const char *b);        /* deux chemins du même fichier existant ? */
#endif
