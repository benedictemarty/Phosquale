/* SPDX-License-Identifier: EUPL-1.2 */
/* Fenêtre, clavier, manettes et son par SDL2. */
#include "debug.h"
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

/* fichier déposé : cassette .wav, disquette .dsk ou .imd (premier lecteur), sinon cartouche */
static void dropped(squale_t *m, const char *path)
{
    size_t n = strlen(path);
    if (n > 4 && !SDL_strcasecmp(path + n - 4, ".wav")) {
        if (squale_load_tape(m, path)) printf("Cassette : %s\n", path);
        else fprintf(stderr, "Cassette illisible : %s\n", path);
    } else if (n > 4 && (!SDL_strcasecmp(path + n - 4, ".dsk") || !SDL_strcasecmp(path + n - 4, ".imd"))) {
        if (squale_load_disk(m, 0, path)) printf("Disquette : %s\n", path);
        else fprintf(stderr, "Disquette refusée, ou l'ancienne n'a pas pu être écrite : %s\n", path);
    } else if (squale_load_cart(m, path)) { squale_reset(m); printf("Cartouche : %s\n", path); }
    else fprintf(stderr, "Cartouche illisible : %s\n", path);
}

static void title(SDL_Window *win, const squale_t *m)
{
    char s[128] = "Phosquale " PHOSQUALE_VERSION;
    if (m->tape.len)
        snprintf(s, sizeof s, "Phosquale " PHOSQUALE_VERSION " - K7 %s %u / %u s", m->playing ? "lecture" : "arrêt",
                 m->tape_pos / m->tape.rate, m->tape.len / m->tape.rate);
    SDL_SetWindowTitle(win, s);
}

int sdl_run(squale_t *m, int scale, bool turbo)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO)) { fprintf(stderr, "SDL : %s\n", SDL_GetError()); return 1; }
    int rc = 1, w = 341 * scale, h = 256 * scale;                /* image 4:3 */
    SDL_Renderer *ren = NULL;
    SDL_Texture *tex = NULL;
    SDL_AudioDeviceID dev = 0;
    SDL_Window *win = SDL_CreateWindow("Phosquale " PHOSQUALE_VERSION, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, SDL_WINDOW_RESIZABLE);
    if (win) ren = SDL_CreateRenderer(win, -1, 0);
    if (ren) tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_RGB24, SDL_TEXTUREACCESS_STREAMING, 256, 256);
    if (!tex) { fprintf(stderr, "SDL : %s\n", SDL_GetError()); goto out; }
    SDL_RenderSetLogicalSize(ren, w, h);
    SDL_AudioSpec want = {.freq = AUDIO_RATE, .format = AUDIO_S16SYS, .channels = 1, .samples = 1024};
    dev = SDL_OpenAudioDevice(NULL, 0, &want, NULL, 0);
    if (dev) SDL_PauseAudioDevice(dev, 0);
    else fprintf(stderr, "Son indisponible : %s\n", SDL_GetError());

    double next = (double)SDL_GetTicks64();
    bool run = true, full = false;
    uint32_t shown = 0;
    while (run) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) run = false;
            if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                memset(m->key, 0, sizeof m->key);
                m->mods = m->joy[0] = 0;
                squale_inputs(m);
            }
            if (e.type == SDL_DROPFILE) { dropped(m, e.drop.file); SDL_free(e.drop.file); }
            if (e.type != SDL_KEYDOWN && e.type != SDL_KEYUP) continue;
            bool down = e.type == SDL_KEYDOWN;
            SDL_Keycode k = e.key.keysym.sym;
            int row, bit;
            if (k == SDLK_F5 || k == SDLK_F6 || k == SDLK_F7 || k == SDLK_F9 || k == SDLK_F10 || k == SDLK_F11 || k == SDLK_F12) {
                if (!down || e.key.repeat) continue;
                if (k == SDLK_F5) squale_reset(m);
                if (k == SDLK_F6) m->playing = !m->playing && m->tape_pos < m->tape.len;
                if (k == SDLK_F7) squale_rewind(m);
                if (k == SDLK_F9 && debug_active()) debug_break();
                if (k == SDLK_F10) run = false;
                if (k == SDLK_F11) { full = !full; SDL_SetWindowFullscreen(win, full ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0); }
                if (k == SDLK_F12) puts(squale_screenshot(m, "phosquale.ppm") ? "Copie : phosquale.ppm" : "Échec de la copie d'écran");
            } else if (joy_bit(k) || mod_bit(k)) {
                uint8_t *v = joy_bit(k) ? &m->joy[0] : &m->mods, b = joy_bit(k) ? joy_bit(k) : mod_bit(k);
                *v = down ? *v | b : *v & (uint8_t)~b;
                squale_inputs(m);
            } else if (host_key(e.key.keysym, &row, &bit)) key_set(m, row, bit, down);
        }
        bool fast = turbo && squale_tape_busy(m);
        for (int i = 0; i < (fast ? 40 : 1); i++) {
            m->audio_len = 0;
            if (debug_active()) debug_frame(m); else squale_frame(m);
            if (debug_quit()) run = false;
            if (!squale_tape_busy(m)) break;
        }
        if (m->frames / 25 != shown) { shown = m->frames / 25; title(win, m); }
        if (dev && !fast && SDL_GetQueuedAudioSize(dev) < AUDIO_RATE / 4) SDL_QueueAudio(dev, m->audio, m->audio_len * (Uint32)sizeof *m->audio);
        uint8_t *px;
        int pitch;
        if (!SDL_LockTexture(tex, NULL, (void **)&px, &pitch)) {
            for (int y = 0; y < 256; y++)
                for (int x = 0; x < 256; x++) memcpy(px + y * pitch + x * 3, palette[m->gdp.vram[y << 8 | x] & 15], 3);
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
    if (tex) SDL_DestroyTexture(tex);
    if (ren) SDL_DestroyRenderer(ren);
    if (win) SDL_DestroyWindow(win);
    SDL_Quit();
    return rc;
}
