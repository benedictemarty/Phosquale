/* SPDX-License-Identifier: EUPL-1.2 */
/* Carte Wi-Fi picowifi2ext, en F0A0-F0AF : un modem AT dont le Wi-Fi est le réseau de l'ordinateur. Rien ne part avant qu'un programme ne compose.
 * Elle sait aussi répondre (AT+CIPSERVER) : l'écoute est liée à la boucle locale, rien n'est exposé au réseau. */
#ifndef PHOSQUALE_WIFI_H
#define PHOSQUALE_WIFI_H
#include <stdint.h>

typedef struct wifi wifi_t;

wifi_t *wifi_open(void);
void wifi_close(wifi_t *w);
void wifi_reset(wifi_t *w);                /* remise à zéro du Squale : raccroche et vide */
void wifi_run(wifi_t *w, uint32_t cycles);
uint8_t wifi_peek(const wifi_t *w, int a); /* a : 0 à 3 ; sans effet de bord */
uint8_t wifi_read(wifi_t *w, int a);
void wifi_write(wifi_t *w, int a, uint8_t v);
#endif
