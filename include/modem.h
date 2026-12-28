/* SPDX-License-Identifier: EUPL-1.2 */
/* Ligne téléphonique du modem EFB7510 : prendre la ligne appelle HOTE:PORT en TCP. L'émulateur n'accepte jamais d'appel. */
#ifndef PHOSQUALE_MODEM_H
#define PHOSQUALE_MODEM_H
#include <stdbool.h>
#include <stdint.h>

typedef struct modem modem_t;
typedef enum { LINE_IDLE, LINE_CALLING, LINE_OPEN, LINE_FAILED, LINE_LOST } line_t;

bool modem_address(const char *s);         /* HOTE:PORT ou [IPv6]:PORT valable ? */
modem_t *modem_open(const char *address);  /* NULL : adresse refusée ; n'appelle pas encore */
void modem_close(modem_t *m);
void modem_hangup(modem_t *m);             /* coupe ; l'appel suivant attend que la ligne soit raccrochée puis reprise */
line_t modem_state(const modem_t *m);
/* cycles du 6809. taken : ligne prise ; txd : bit émis, sending : porteuse à 75 bauds demandée. rxd et carrier : ce que reçoit l'ACIA */
void modem_run(modem_t *m, uint32_t cycles, bool taken, bool txd, bool sending, bool *rxd, bool *carrier);
#endif
