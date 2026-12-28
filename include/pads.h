/* SPDX-License-Identifier: EUPL-1.2 */
/* Manettes de l'hôte, par SDL2 : la première est la manette 1 du Squale, la suivante la manette 2. */
#ifndef PHOSQUALE_PADS_H
#define PHOSQUALE_PADS_H
#include "squale.h"
#include <SDL.h>

void pads_event(const SDL_Event *e);       /* branchement et débranchement */
bool pads_apply(squale_t *m);              /* une fois par image ; vrai si quelque chose a changé */
void pads_close(void);
#endif
