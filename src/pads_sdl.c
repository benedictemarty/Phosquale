/* SPDX-License-Identifier: EUPL-1.2 */
#include "pads.h"
#include <stdio.h>

#define SEUIL 12000

/* c : disposition connue de SDL ; sinon j seul, avec les deux premiers axes, le chapeau et tous les boutons */
static struct { SDL_Joystick *j; SDL_GameController *c; uint8_t avant; } pad[2];

static void ferme(int i)
{
    if (pad[i].c) SDL_GameControllerClose(pad[i].c);
    else if (pad[i].j) SDL_JoystickClose(pad[i].j);
    pad[i].c = NULL;
    pad[i].j = NULL;
}

void pads_event(const SDL_Event *e)
{
    if (e->type == SDL_JOYDEVICEADDED) {
        SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(e->jdevice.which);
        for (int i = 0; i < 2; i++) if (pad[i].j && SDL_JoystickInstanceID(pad[i].j) == id) return;
        for (int i = 0; i < 2; i++) {
            if (pad[i].j) continue;
            if (SDL_IsGameController(e->jdevice.which) && (pad[i].c = SDL_GameControllerOpen(e->jdevice.which))) pad[i].j = SDL_GameControllerGetJoystick(pad[i].c);
            else pad[i].j = SDL_JoystickOpen(e->jdevice.which);
            if (pad[i].j) printf("Manette %d : %s\n", i + 1, SDL_JoystickName(pad[i].j) ? SDL_JoystickName(pad[i].j) : "sans nom");
            return;
        }
    }
    if (e->type == SDL_JOYDEVICEREMOVED)
        for (int i = 0; i < 2; i++) if (pad[i].j && SDL_JoystickInstanceID(pad[i].j) == e->jdevice.which) ferme(i);
}

static uint8_t etat(int i)
{
    int x = 0, y = 0, b = 0;
    SDL_GameController *c = pad[i].c;
    SDL_Joystick *j = pad[i].j;
    if (c) {
        x = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTX);
        y = SDL_GameControllerGetAxis(c, SDL_CONTROLLER_AXIS_LEFTY);
        for (int k = SDL_CONTROLLER_BUTTON_A; k <= SDL_CONTROLLER_BUTTON_Y; k++) if (SDL_GameControllerGetButton(c, (SDL_GameControllerButton)k)) b |= JOY_FIRE;
        if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_UP)) b |= JOY_UP;
        if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_DOWN)) b |= JOY_DOWN;
        if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_LEFT)) b |= JOY_LEFT;
        if (SDL_GameControllerGetButton(c, SDL_CONTROLLER_BUTTON_DPAD_RIGHT)) b |= JOY_RIGHT;
    } else if (j) {
        x = SDL_JoystickNumAxes(j) > 0 ? SDL_JoystickGetAxis(j, 0) : 0;
        y = SDL_JoystickNumAxes(j) > 1 ? SDL_JoystickGetAxis(j, 1) : 0;
        for (int k = 0; k < SDL_JoystickNumButtons(j); k++) if (SDL_JoystickGetButton(j, k)) b |= JOY_FIRE;
        uint8_t h = SDL_JoystickNumHats(j) > 0 ? SDL_JoystickGetHat(j, 0) : 0;
        b |= (h & SDL_HAT_UP ? JOY_UP : 0) | (h & SDL_HAT_DOWN ? JOY_DOWN : 0) | (h & SDL_HAT_LEFT ? JOY_LEFT : 0) | (h & SDL_HAT_RIGHT ? JOY_RIGHT : 0);
    }
    b |= (x < -SEUIL ? JOY_LEFT : x > SEUIL ? JOY_RIGHT : 0) | (y < -SEUIL ? JOY_UP : y > SEUIL ? JOY_DOWN : 0);
    return (uint8_t)b;
}

bool pads_apply(squale_t *m)
{
    bool change = false;
    for (int i = 0; i < 2; i++) {
        uint8_t v = etat(i);
        if (v == pad[i].avant) continue;                      /* le pavé numérique garde la main tant que la manette ne bouge pas */
        m->joy[i] = (uint8_t)((m->joy[i] & ~pad[i].avant) | v);
        pad[i].avant = v;
        change = true;
    }
    if (change) squale_inputs(m);
    return change;
}

void pads_close(void) { for (int i = 0; i < 2; i++) { ferme(i); pad[i].avant = 0; } }
