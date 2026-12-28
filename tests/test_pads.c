/* SPDX-License-Identifier: EUPL-1.2 */
/* Manettes : une manette virtuelle de SDL, branchée, manœuvrée, débranchée. */
#include "check.h"
#include "pads.h"
#include <stdlib.h>

static squale_t *m;
static void tourne(void) { SDL_Event e; SDL_JoystickUpdate(); while (SDL_PollEvent(&e)) pads_event(&e); pads_apply(m); }

int main(void)
{
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    squale_reset(m);
    if (SDL_Init(SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS)) { printf("manettes : SDL sans manettes, essai sauté\n"); return 0; }
    for (int type = 0; type < 2; type++) {                    /* quelconque, puis disposition connue */
        int n = SDL_JoystickAttachVirtual(type ? SDL_JOYSTICK_TYPE_GAMECONTROLLER : SDL_JOYSTICK_TYPE_UNKNOWN, 6, 15, 1);
        if (n < 0) { printf("manettes : pas de manette virtuelle, essai sauté\n"); return 0; }
        SDL_Joystick *j = SDL_JoystickOpen(n);
        CHECK(j != NULL);
        tourne(); CHECK_EQ(m->joy[0], 0);
        SDL_JoystickSetVirtualAxis(j, 0, -30000); tourne(); CHECK_EQ(m->joy[0], JOY_LEFT); CHECK_EQ(m->ay.in[0], 0xFF & ~JOY_LEFT);
        SDL_JoystickSetVirtualAxis(j, 0, 30000); tourne(); CHECK_EQ(m->joy[0], JOY_RIGHT);
        SDL_JoystickSetVirtualAxis(j, 0, 3000); tourne(); CHECK_EQ(m->joy[0], 0);
        SDL_JoystickSetVirtualAxis(j, 1, -30000); tourne(); CHECK_EQ(m->joy[0], JOY_UP);
        SDL_JoystickSetVirtualAxis(j, 1, 30000); tourne(); CHECK_EQ(m->joy[0], JOY_DOWN);
        SDL_JoystickSetVirtualAxis(j, 1, 0);
        SDL_JoystickSetVirtualButton(j, 0, 1); tourne(); CHECK_EQ(m->joy[0], JOY_FIRE);
        SDL_JoystickClose(j);
        SDL_JoystickDetachVirtual(n); tourne(); CHECK_EQ(m->joy[0], 0);    /* débranchée bouton enfoncé */
    }
    m->joy[0] = JOY_UP; tourne(); CHECK_EQ(m->joy[0], JOY_UP);             /* pavé numérique intact */
    pads_close();
    SDL_Quit();
    squale_free(m);
    free(m);
    return done("manettes");
}
