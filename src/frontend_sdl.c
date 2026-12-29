/* SPDX-License-Identifier: EUPL-1.2 */
/* Fenêtre, clavier, manettes et son par SDL2. */
#include "debug.h"
#include "menu.h"
#include "pads.h"
#include "state.h"
#include "systeme.h"
#define SDL_MAIN_HANDLED                   /* main() reste celui de main.c, sous Windows aussi */
#include <SDL.h>
#include <stdio.h>
#include <string.h>

/* Touches suivies par leur caractère (disposition de l'hôte) ; les chiffres par leur position. */
static bool host_key(SDL_Keysym k, int *row, int *bit)
{
    static const struct { SDL_Keycode sym; uint8_t row, bit; } t[] = {
        {SDLK_UP, 0, 7}, {SDLK_LEFT, 5, 7}, {SDLK_RIGHT, 6, 7}, {SDLK_DOWN, 7, 7}, {SDLK_ESCAPE, 2, 1}, {SDLK_RETURN, 2, 7},
        {SDLK_KP_ENTER, 2, 7}, {SDLK_BACKSPACE, 1, 6}, {SDLK_DELETE, 1, 6}, {SDLK_RIGHTPAREN, 3, 7}, {SDLK_EXCLAIM, 7, 6}};
    bool s;
    if (k.scancode >= SDL_SCANCODE_1 && k.scancode <= SDL_SCANCODE_0)
        return key_lookup("1234567890"[k.scancode - SDL_SCANCODE_1], row, bit, &s);
    for (size_t i = 0; i < sizeof t / sizeof *t; i++)
        if (t[i].sym == k.sym) { *row = t[i].row; *bit = t[i].bit; return true; }
    return k.sym > 0 && k.sym < 127 && key_lookup((char)k.sym, row, bit, &s);
}

static uint8_t joy_bit(SDL_Keycode k)
{
    switch (k) {
    case SDLK_KP_8: return JOY_UP;
    case SDLK_KP_2: return JOY_DOWN;
    case SDLK_KP_4: return JOY_LEFT;
    case SDLK_KP_6: return JOY_RIGHT;
    case SDLK_KP_0: return JOY_FIRE;
    default: return 0;
    }
}

static uint8_t mod_bit(SDL_Keycode k)
{
    switch (k) {
    case SDLK_LSHIFT: case SDLK_RSHIFT: return K_SHIFT;
    case SDLK_LCTRL: case SDLK_RCTRL: return K_CTRL;
    case SDLK_CAPSLOCK: return K_LOCK;
    default: return 0;
    }
}

static int menu_code(SDL_Keycode k)
{
    static const struct { SDL_Keycode sym; int key; } t[] = {
        {SDLK_UP, K_UP}, {SDLK_DOWN, K_DOWN}, {SDLK_LEFT, K_LEFT}, {SDLK_RIGHT, K_RIGHT}, {SDLK_RETURN, K_ENTER}, {SDLK_KP_ENTER, K_ENTER},
        {SDLK_DELETE, K_DEL}, {SDLK_BACKSPACE, K_DEL}, {SDLK_ESCAPE, K_ESC}, {SDLK_F1, K_ESC}, {SDLK_HOME, K_HOME}, {SDLK_END, K_END},
        {SDLK_PAGEUP, K_PGUP}, {SDLK_PAGEDOWN, K_PGDN}};
    for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (t[i].sym == k) return t[i].key;
    return k > 32 && k < 127 ? k : 0;
}

static void release_all(squale_t *m)
{
    memset(m->key, 0, sizeof m->key);
    m->mods = m->joy[0] = 0;
    squale_pen(m, -1, -1);
}

static void window(SDL_Window *win, SDL_Renderer *ren, config_t *c)      /* taille et plein écran selon c ; image 4:3 */
{
    int w = 341 * c->scale, h = 256 * c->scale;
    if (SDL_SetWindowFullscreen(win, c->full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0)) {
        fprintf(stderr, "Plein écran : %s\n", SDL_GetError());
        c->full = false;
    }
    if (!c->full) SDL_SetWindowSize(win, w, h);
    SDL_RenderSetLogicalSize(ren, w, h);
}

static void title(SDL_Window *win, const squale_t *m)
{
    char s[128] = "Phosquale " PHOSQUALE_VERSION;
    if (m->tape.len)
        snprintf(s, sizeof s, "Phosquale " PHOSQUALE_VERSION " - K7 %s %u / %u s", m->playing ? "lecture" : "arrêt",
                 m->tape_pos / m->tape.rate, m->tape.len / m->tape.rate);
    SDL_SetWindowTitle(win, s);
}

int sdl_run(squale_t *m, config_t *c, const char *cfg_path)
{
    static menu_t menu;
    static uint8_t mrgb[MENU_W * MENU_H * 3];
    char msg[MSG_CAP];
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) { fprintf(stderr, "SDL : %s\n", SDL_GetError()); return 1; }
    if (SDL_InitSubSystem(SDL_INIT_GAMECONTROLLER)) fprintf(stderr, "Manettes indisponibles : %s\n", SDL_GetError());
    int rc = 1;
    SDL_Renderer *ren = NULL;
    SDL_Texture *tex = NULL, *mtex = NULL;
    SDL_AudioDeviceID dev = 0;
    SDL_Window *win = SDL_CreateWindow("Phosquale " PHOSQUALE_VERSION, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 341 * c->scale, 256 * c->scale, SDL_WINDOW_RESIZABLE);
    if (win) ren = SDL_CreateRenderer(win, -1, 0);
    if (ren) tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, 256, 256);
    if (tex) mtex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, MENU_W, MENU_H);
    if (!mtex) { fprintf(stderr, "SDL : %s\n", SDL_GetError()); goto out; }
    window(win, ren, c);
    SDL_AudioSpec want = {.freq = AUDIO_RATE, .format = AUDIO_S16SYS, .channels = 1, .samples = 1024};
    dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (dev) SDL_PauseAudioDevice(dev, 0);
    else fprintf(stderr, "Son indisponible : %s\n", SDL_GetError());

    SDL_StartTextInput();
    double next = (double)SDL_GetTicks64();
    bool run = true;
    uint32_t shown = 0;
    while (run) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) run = false;
            pads_event(&e);
            if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                release_all(m);
            }
            if (e.type == SDL_DROPFILE) {
                system_path(e.drop.file);
                bool ok = media_drop(m, c, e.drop.file, msg);
                fprintf(ok ? stdout : stderr, "%s\n", msg);
                if (menu.open) { menu.error = !ok; strcpy(menu.msg, msg); }
                SDL_free(e.drop.file);
            }
            /* souris, bouton gauche enfoncé : crayon posé sur l'écran */
            if (!menu.open && ((e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) || (e.type == SDL_MOUSEMOTION && (e.motion.state & SDL_BUTTON_LMASK)))) {
                int w, h, px = e.type == SDL_MOUSEMOTION ? e.motion.x : e.button.x, py = e.type == SDL_MOUSEMOTION ? e.motion.y : e.button.y;
                SDL_RenderGetLogicalSize(ren, &w, &h);
                squale_pen(m, px < 0 ? -1 : px * 256 / w, py < 0 ? -1 : py * 256 / h);
            }
            if (e.type == SDL_MOUSEBUTTONUP && e.button.button == SDL_BUTTON_LEFT) squale_pen(m, -1, -1);
            if (e.type == SDL_TEXTINPUT && menu.open && menu.editing)
                for (const char *p = e.text.text; *p; p++) menu_key(&menu, *p);
            if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) continue;
            bool down = e.type == SDL_KEYDOWN;
            SDL_Keycode k = e.key.keysym.sym;
            int row, bit;
            if (menu.open && k != SDLK_F10 && k != SDLK_F11) {
                int code = menu_code(k);
                if (down && code && !(menu.editing && code < 256) && !(k == SDLK_F1 && e.key.repeat)) menu_key(&menu, code);
                if (menu.window) { menu.window = false; window(win, ren, c); }
                if (!menu.open) release_all(m);
                continue;
            }
            if (k == SDLK_F1 || k == SDLK_F2 || k == SDLK_F4 || k == SDLK_F5 || k == SDLK_F6 || k == SDLK_F7 || k == SDLK_F9 || k == SDLK_F10 || k == SDLK_F11 || k == SDLK_F12) {
                if (!down || e.key.repeat) continue;
                if (k == SDLK_F1) { release_all(m); menu_open(&menu, m, c, cfg_path); }
                if (k == SDLK_F2) { release_all(m); state_save(m, c, STATE_QUICK, msg); puts(msg); }
                if (k == SDLK_F4) {
                    state_result_t r = state_load(m, c, STATE_QUICK, msg);
                    puts(msg);
                    if (r != STATE_FAILED) release_all(m);
                    if (r != STATE_OK) { menu_open(&menu, m, c, cfg_path); strcpy(menu.msg, msg); menu.error = r == STATE_FAILED; }
                }
                if (k == SDLK_F5) media_restart(m);
                if (k == SDLK_F6) m->playing = !m->playing && m->tape_pos < m->tape.len;
                if (k == SDLK_F7) squale_rewind(m);
                if (k == SDLK_F9 && debug_active()) debug_break();
                if (k == SDLK_F10) run = false;
                if (k == SDLK_F11) { c->full = !c->full; window(win, ren, c); }
                if (k == SDLK_F12) puts(squale_screenshot(m, "phosquale.ppm") ? "Copie : phosquale.ppm" : "Échec de la copie d'écran");
            } else if (joy_bit(k) || mod_bit(k)) {
                uint8_t *v = joy_bit(k) ? &m->joy[0] : &m->mods, b = joy_bit(k) ? joy_bit(k) : mod_bit(k);
                *v = down ? *v | b : *v & (uint8_t)~b;
                squale_inputs(m);
            } else if (host_key(e.key.keysym, &row, &bit)) key_set(m, row, bit, down);
        }
        if (menu.open) {                   /* machine arrêtée */
            menu_draw(&menu, mrgb);
            SDL_UpdateTexture(mtex, NULL, mrgb, MENU_W * 3);
            SDL_RenderClear(ren);
            SDL_RenderCopy(ren, mtex, NULL, NULL);
            SDL_RenderPresent(ren);
            SDL_Delay(20);
            next = (double)SDL_GetTicks64();
            continue;
        }
        pads_apply(m);
        bool fast = c->turbo && squale_tape_busy(m);
        for (int i = 0; i < (fast ? 40 : 1); i++) {
            m->audio_len = 0;
            if (debug_active()) debug_frame(m); else squale_frame(m);
            if (debug_quit()) run = false;
            if (!squale_tape_busy(m)) break;
        }
        if (m->frames / 25 != shown) { shown = m->frames / 25; title(win, m); }
        for (uint32_t i = 0; i < m->audio_len; i++) m->audio[i] = (int16_t)(m->audio[i] * c->volume / 100);
        if (dev && !fast && SDL_GetQueuedAudioSize(dev) < AUDIO_RATE / 4) SDL_QueueAudio(dev, m->audio, m->audio_len * (Uint32)sizeof *m->audio);
        uint8_t *px;
        int pitch;
        if (!SDL_LockTexture(tex, NULL, (void **)&px, &pitch)) {
            for (int y = 0; y < 256; y++)
                for (int x = 0; x < 256; x++) memcpy(px + y * pitch + x * 3, palette[m->gdp.seen[y << 8 | x] & 15], 3);
            SDL_UnlockTexture(tex);
        }
        SDL_RenderClear(ren);
        SDL_RenderCopy(ren, tex, NULL, NULL);
        SDL_RenderPresent(ren);
        next += 1000.0 * FRAME_CYCLES / CPU_HZ;
        double now = (double)SDL_GetTicks64();
        if (fast || now > next + 200 || now + 200 < next) next = now;
        else if (now < next) SDL_Delay((uint32_t)(next - now));
    }
    rc = 0;
out:
    if (dev) SDL_CloseAudioDevice(dev);
    if (mtex) SDL_DestroyTexture(mtex);
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}
