/* SPDX-License-Identifier: EUPL-1.2 */
/* Présentation reprise de Phosphector, du même auteur. */
#include "menu.h"
#include "font.h"
#include "state.h"
#include "systeme.h"
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

enum { COLS = 80, ROWS = 30, LIST = 18, BUTTONS = 26 };
enum { BLACK, RED, GREEN, YELLOW, BLUE, MAGENTA, CYAN, WHITE, NAVY };
#define A(fg, bg) ((uint8_t)((fg) << 4 | (bg)))

static const char *base(const char *p)                       /* dernier nom du chemin, avec son « / » final si c'est un dossier */
{
    size_t k = strlen(p);
    if (k > 1 && p[k - 1] == '/') k--;
    while (k && p[k - 1] != '/') k--;
    return p + k;
}
#define NET_ITEM "prophet:"                                /* première ligne de la liste des disquettes ; aucun fichier ne peut y porter ce nom */
static bool file_item(int i) { return i == I_ROM || i == I_CART || i == I_TAPE || i == I_DISK1 || i == I_DISK2; }

static char *path_of(config_t *c, int item)
{
    return item == I_ROM ? c->rom : item == I_CART ? c->cart : item == I_TAPE ? c->tape : c->disk[item == I_DISK2];
}

static void say(menu_t *n, bool error, const char *t, const char *what)
{
    snprintf(n->msg, sizeof n->msg, "%s%.200s", t, what);
    n->error = error;
}

/* p NULL : retirer. Un nouveau moniteur ou une nouvelle cartouche relance la machine et referme le menu. */
static bool insert(menu_t *n, const char *p)
{
    int i = n->cursor;
    bool ok = i == I_ROM ? media_rom(n->m, n->c, p, n->msg) : i == I_CART ? media_cart(n->m, n->c, p, n->msg)
            : i == I_TAPE ? media_tape(n->m, n->c, p, n->msg) : p && !strcmp(p, NET_ITEM) ? media_net_disk(n->m, n->c, i == I_DISK2, n->msg) : media_disk(n->m, n->c, i == I_DISK2, p, n->msg);
    n->error = !ok;
    if (ok && p && (i == I_ROM || i == I_CART)) n->open = false;
    return ok;
}

static bool snapshot(menu_t *n, const char *p)               /* p NULL : en enregistrer un nouveau */
{
    state_result_t r = p ? state_load(n->m, n->c, p, n->msg) : state_save_new(n->m, n->c, n->msg) ? STATE_NOTICE : STATE_FAILED;
    n->error = r == STATE_FAILED;
    if (r == STATE_OK) n->open = false;                      /* sinon, le message reste à lire */
    return r != STATE_FAILED;
}

/* ---------- choix d'un fichier ---------- */

static char last[PATH_CAP];                                  /* dernier dossier où un parcours s'est arrêté */

static bool is_folder(const char *p) { size_t k = strlen(p); return k && p[k - 1] == '/'; }
static int first(const menu_t *n) { return n->folder ? 1 : 2; }                    /* ligne du premier fichier */
static int rows(const menu_t *n) { return n->nfiles + first(n); }

/* Le contenu est-il du format annoncé par l'extension ? Le début du fichier et sa taille suffisent ici ; le chargement vérifie le reste. */
static bool format_ok(int item, const char *path, long long size)
{
    char h[12] = "";
    if (item == I_ROM) return size == 0x1000 || size == 0x2000;
    if (item == I_CART) return size > 0 && size <= 0x10000;
    if (item == I_STATE) return size > 0;
    FILE *f = fopen(path, "rb");
    size_t k = f ? fread(h, 1, sizeof h, f) : 0;
    if (f) fclose(f);
    if (item == I_TAPE) return k == sizeof h && !memcmp(h, "RIFF", 4) && !memcmp(h + 8, "WAVE", 4);
    return k == sizeof h && size < 4 << 20 && (!memcmp(h, "IMD ", 4) || size % 256 == 0);
}

/* 1 : à montrer, 0 : autre chose, -1 : bonne extension mais mauvais format. Dans la liste courte, une ROM est reconnue à son
 * nom ; en parcourant, l'utilisateur sait ce qu'il cherche. */
static int wanted(const menu_t *n, const char *path, const struct stat *s)
{
    int item = n->cursor;
    const char *b = base(path), *dot = strrchr(b, '.');
    if (!dot || !S_ISREG(s->st_mode)) return 0;
    if (item == I_TAPE ? strcasecmp(dot, ".wav") : item == I_STATE ? strcasecmp(dot, ".sqs")
        : item == I_ROM || item == I_CART ? strcasecmp(dot, ".rom") && strcasecmp(dot, ".bin") : strcasecmp(dot, ".dsk") && strcasecmp(dot, ".imd")) return 0;
    if (item == I_ROM && !n->folder && !media_is_rom(path)) return 0;
    if (item == I_CART && (media_is_rom(path) || !strncasecmp(b, "sqmon", 5) || !strncasecmp(b, "charset", 7))) return 0;
    return format_ok(item, path, s->st_size) ? 1 : -1;
}

static int by_name(const void *a, const void *b)             /* les dossiers d'abord */
{
    if (is_folder(a) != is_folder(b)) return is_folder(a) ? -1 : 1;
    int r = strcasecmp(base(a), base(b));
    return r ? r : strcmp(a, b);
}

static void clamp(menu_t *n)
{
    if (n->file < 0) n->file = 0;
    if (n->file >= rows(n)) n->file = rows(n) - 1;
    if (n->file < n->top) n->top = n->file;
    if (n->file >= n->top + LIST) n->top = n->file - LIST + 1;
}

static void scan(menu_t *n, const char *name)
{
    DIR *dir = opendir(name);
    for (struct dirent *e; dir && (e = readdir(dir));) {
        char p[PATH_CAP];
        struct stat s;
        int l = !strcmp(name, ".") ? snprintf(p, PATH_CAP, "%s", e->d_name) : snprintf(p, PATH_CAP, is_folder(name) ? "%s%s" : "%s/%s", name, e->d_name);
        if (e->d_name[0] == '.' || l + 1 >= PATH_CAP || stat(p, &s)) continue;
        if (n->folder && S_ISDIR(s.st_mode)) strcpy(p + l, "/");
        else { int w = wanted(n, p, &s); n->wrong += w < 0; if (w <= 0) continue; }
        if (n->nfiles == MENU_FILES) { n->cut = true; break; }
        strcpy(n->files[n->nfiles++], p);
    }
    if (dir) closedir(dir);
}

static void browse(menu_t *n)                                /* liste courte : les dossiers de Phosquale */
{
    static const char *const dirs[] = {"cartouches", "cassettes", "disquettes", "roms", "rom", STATE_DIR, "."};
    char own[PATH_CAP];
    const char *now = n->cursor == I_STATE ? "" : path_of(n->c, n->cursor);
    bool seen = false;
    n->folder = n->cut = false;
    n->wrong = n->nfiles = n->file = n->top = 0;
    int fixed = n->cursor == I_ROM ? 2 : n->cursor == I_DISK1 || n->cursor == I_DISK2;                   /* en tête : les deux ROM intégrées, ou la disquette du réseau */
    if (fixed == 1) strcpy(n->files[n->nfiles++], NET_ITEM);
    else if (fixed) { strcpy(n->files[0], ROM_OPEN); strcpy(n->files[1], ROM_BOOT); n->nfiles = fixed; }
    snprintf(own, sizeof own, "%s", now);
    char *slash = strrchr(own, '/');       /* et le dossier du fichier déjà en place */
    if (slash) slash[slash == own || slash[-1] == ':'] = 0; else strcpy(own, ".");
    for (size_t i = 0; i < sizeof dirs / sizeof *dirs; i++) { scan(n, dirs[i]); seen |= !strcmp(own, dirs[i]); }
    if (!seen) scan(n, own);
    qsort(n->files + fixed, (size_t)(n->nfiles - fixed), sizeof *n->files, by_name);
    for (int i = 0; i < n->nfiles; i++) if (!strcmp(n->files[i], now)) n->file = i + first(n);
    if (!n->nfiles) n->file = 1;                             /* rien ici : proposer de chercher ailleurs */
    clamp(n);
    n->browsing = true;
}

/* ---------- parcours des dossiers ---------- */

static bool absolute(char out[PATH_CAP], const char *path)
{
    char here[PATH_CAP];
    if (*path == '/' || (*path && path[1] == ':')) { snprintf(out, PATH_CAP, "%s", path); return true; }
    return system_here(here, sizeof here) && snprintf(out, PATH_CAP, is_folder(here) ? "%s%s" : "%s/%s", here, path) < PATH_CAP;
}

/* Dossier parent, "" pour la liste des lecteurs ; faux tout en haut */
static bool parent(const char *dir, char out[PATH_CAP])
{
    if (!*dir || !strcmp(dir, "/")) return false;
    snprintf(out, PATH_CAP, "%s", dir);
    char *slash = strrchr(out, '/');
    bool share = !strncmp(dir, "//", 2) && slash && (slash < out + 2 || strchr(out + 2, '/') == slash);     /* //serveur/partage */
    if (!slash || share || !strcmp(dir + 1, ":/")) { *out = 0; return system_drives() != 0; }
    slash[slash == out || slash[-1] == ':'] = 0;
    return true;
}

/* Montre un dossier, la ligne posée sur mark s'il y est. Illisible : rien ne change, sauf le message. */
static bool visit(menu_t *n, const char *to, const char *mark)
{
    char dir[PATH_CAP], at[PATH_CAP];
    snprintf(dir, sizeof dir, "%s", to);                     /* to et mark sont peut-être dans ce qu'on va remplacer */
    snprintf(at, sizeof at, "%s", mark);
    size_t k = strlen(dir), l = strlen(at);
    if (k > 1 && dir[k - 1] == '/' && dir[k - 2] != ':') dir[k - 1] = 0;
    DIR *test = *dir ? opendir(dir) : NULL;
    if (*dir ? !test : !system_drives()) { say(n, true, "Dossier illisible : ", dir); return false; }
    if (test) closedir(test);
    n->folder = n->browsing = true;
    n->cut = false;
    n->wrong = n->nfiles = n->top = 0;
    strcpy(n->dir, dir);
    strcpy(last, dir);
    if (*dir) scan(n, dir);
    else for (int i = 0; i < 26; i++) if (system_drives() >> i & 1) snprintf(n->files[n->nfiles++], PATH_CAP, "%c:/", 'A' + i);
    qsort(n->files, (size_t)n->nfiles, sizeof *n->files, by_name);
    n->file = n->nfiles ? 1 : 0;
    for (int i = 0; l && i < n->nfiles; i++)
        if (!strncmp(n->files[i], at, l) && (!n->files[i][l] || !strcmp(n->files[i] + l, "/"))) n->file = i + first(n);
    clamp(n);
    n->msg[0] = 0;
    n->error = false;
    return true;
}

static void explore(menu_t *n)                               /* du fichier en place, sinon du dernier dossier vu, sinon d'ici */
{
    char now[PATH_CAP] = "", dir[PATH_CAP];
    const char *p = n->cursor == I_STATE ? "" : path_of(n->c, n->cursor);
    if (strchr(p, '/') && absolute(now, p) && parent(now, dir) && visit(n, dir, now)) return;
    if (*last && visit(n, last, "")) return;
    if (system_here(dir, sizeof dir) && visit(n, dir, "")) return;
    visit(n, system_drives() ? "" : "/", "");
}

static void upward(menu_t *n)
{
    char up[PATH_CAP], from[PATH_CAP];
    strcpy(from, n->dir);
    if (parent(from, up)) visit(n, up, from);
}

/* ---------- touches ---------- */

static void change(menu_t *n, int step)                      /* gauche, droite ou Entrée */
{
    config_t *c = n->c;
    squale_t *m = n->m;
    switch (n->cursor) {
    case I_PLAY:
        if (!m->tape.len) say(n, true, "Aucune cassette", "");
        else if (step < 0) { squale_rewind(m); say(n, false, "Cassette rembobinée", ""); }
        else m->playing = !m->playing && m->tape_pos < m->tape.len;
        break;
    case I_TURBO: c->turbo = !c->turbo; break;
    case I_PROTECT: c->protect = !c->protect; media_protect(m, c); break;
    case I_VOLUME: c->volume = c->volume / 10 * 10; c->volume = (c->volume + 110 + step * 10) % 110; break;
    case I_SCALE: c->scale = (c->scale + 5 + step) % 6 + 1; n->window = true; break;
    case I_FULL: c->full = !c->full; n->window = true; break;
    case I_PRINTER: media_printer(m, c, (c->printer + PRN_COUNT + step) % PRN_COUNT); break;
    case I_WIFI: n->error = !media_wifi(m, c, !c->wifi, n->msg); break;
    case I_NET: n->error = !media_net(m, c, n->msg); n->open = n->error; break;      /* la suite se lit sur l'écran du Squale */
    default: break;
    }
}

static void browse_key(menu_t *n, int key)
{
    int all = rows(n), f = first(n);
    const char *p = n->file >= f ? n->files[n->file - f] : NULL;
    char up[PATH_CAP];
    switch (key) {
    case K_UP: n->file = (n->file + all - 1) % all; break;
    case K_DOWN: n->file = (n->file + 1) % all; break;
    case K_PGUP: n->file -= LIST; break;
    case K_PGDN: n->file += LIST; break;
    case K_HOME: n->file = 0; break;
    case K_END: n->file = all - 1; break;
    case K_ESC: if (n->folder) browse(n); else n->browsing = false; return;
    case K_LEFT: if (n->folder) upward(n); else n->browsing = false; return;
    case K_DEL: if (n->folder) upward(n); return;
    case K_RIGHT: if (p && is_folder(p)) visit(n, p, ""); return;
    case K_ENTER:
        if (p && is_folder(p)) visit(n, p, "");
        else if (!p && n->folder) { if (parent(n->dir, up)) upward(n); else browse(n); }
        else if (!p && n->file == 1) explore(n);
        else if (n->cursor == I_STATE ? snapshot(n, p) : insert(n, p)) n->browsing = false;
        return;
    default:
        for (int i = 0, from = p ? n->file - f + 1 : 0; key < 256 && i < n->nfiles; i++) {
            int k = (from + i) % n->nfiles;
            if (tolower((unsigned char)*base(n->files[k])) == tolower(key)) { n->file = k + f; break; }
        }
    }
    clamp(n);
}

static void edit_key(menu_t *n, int key)
{
    size_t k = strlen(n->text);
    if (key == K_ESC) n->editing = false;
    else if (key == K_DEL) { if (k) n->text[k - 1] = 0; }
    else if (key == K_ENTER) { n->error = !media_modem(n->m, n->c, n->text, n->msg); n->editing = n->error; }
    else if (key > 32 && key < 127 && k + 1 < sizeof n->text) { n->text[k] = (char)key; n->text[k + 1] = 0; }
}

void menu_open(menu_t *n, squale_t *m, config_t *c, const char *cfg_path)
{
    memset(n, 0, sizeof *n);
    n->open = true;
    n->cursor = I_CART;
    n->m = m;
    n->c = c;
    n->cfg_path = cfg_path;
}

void menu_key(menu_t *n, int key)
{
    n->msg[0] = 0;
    n->error = false;
    if (n->browsing) { browse_key(n, key); return; }
    if (n->editing) { edit_key(n, key); return; }
    switch (key) {
    case K_UP: n->cursor = n->cursor > I_RESET ? I_STATE : (n->cursor + I_COUNT - 1) % I_COUNT; break;
    case K_DOWN: n->cursor = n->cursor >= I_RESET ? 0 : n->cursor + 1; break;
    case K_HOME: n->cursor = 0; break;
    case K_END: n->cursor = I_RESUME; break;
    case K_ESC: n->open = false; break;
    case K_DEL: if (file_item(n->cursor)) insert(n, NULL); else if (n->cursor == I_MODEM) n->error = !media_modem(n->m, n->c, "", n->msg); else if (n->cursor == I_WIFI && n->c->wifi) change(n, 1); break;
    case K_LEFT: case K_RIGHT:
        if (n->cursor >= I_RESET) n->cursor = I_RESET + (n->cursor - I_RESET + (key == K_LEFT ? 2 : 1)) % 3;
        else if (n->cursor != I_NET) change(n, key == K_LEFT ? -1 : 1);
        break;
    case K_ENTER:
        if (file_item(n->cursor) || n->cursor == I_STATE) browse(n);
        else if (n->cursor == I_MODEM) { n->editing = true; strcpy(n->text, n->c->modem); }
        else if (n->cursor == I_RESET) { media_restart(n->m); n->open = false; }
        else if (n->cursor == I_RESUME) n->open = false;
        else if (n->cursor != I_SAVE) change(n, 1);
        else if (!n->cfg_path) say(n, true, "Configuration désactivée (--no-config)", "");
        else if (config_save(n->c, n->cfg_path)) say(n, false, "Configuration enregistrée : ", n->cfg_path);
        else say(n, true, "Écriture impossible : ", n->cfg_path);
        break;
    default: break;
    }
}

/* ---------- dessin ---------- */

typedef struct { uint8_t ch[ROWS][COLS], at[ROWS][COLS]; } grid_t;

static int put(grid_t *g, int y, int x, int max, uint8_t at, const char *s)       /* UTF-8, caractères de Latin-1 */
{
    int w = 0;
    for (const uint8_t *p = (const uint8_t *)s; *p && w < max && x < COLS; w++, x++) {
        uint8_t c = *p++;
        if (c >= 0xC0) { uint8_t lead = c; c = (uint8_t)((c & 3) << 6 | (*p & 0x3F)); if (*p) p++; if (lead > 0xC3) c = '?'; while ((*p & 0xC0) == 0x80) p++; }
        g->ch[y][x] = c;
        g->at[y][x] = at;
    }
    return w;
}

static void fill(grid_t *g, int y, int x, int w, uint8_t at) { for (int i = 0; i < w; i++) { g->ch[y][x + i] = ' '; g->at[y][x + i] = at; } }

static void box(grid_t *g, int y, int h, const char *title)
{
    uint8_t at = A(CYAN, NAVY);
    for (int r = y; r < y + h; r++) {
        fill(g, r, 2, COLS - 4, at);
        g->ch[r][2] = g->ch[r][COLS - 3] = FONT_VLINE;
    }
    for (int x = 3; x < COLS - 3; x++) g->ch[y][x] = g->ch[y + h - 1][x] = FONT_HLINE;
    g->ch[y][2] = FONT_TL; g->ch[y][COLS - 3] = FONT_TR; g->ch[y + h - 1][2] = FONT_BL; g->ch[y + h - 1][COLS - 3] = FONT_BR;
    g->ch[y][4] = ' ';
    int w = put(g, y, 5, 60, A(WHITE, NAVY), title);
    g->ch[y][5 + w] = ' ';
}

static void line(const menu_t *n, grid_t *g, int y, int item, const char *label, int color, const char *value, const char *note)
{
    bool sel = n->cursor == item;
    int bg = sel ? CYAN : NAVY;
    fill(g, y, 3, COLS - 6, A(BLACK, bg));
    if (sel) g->ch[y][4] = FONT_TRI_R;
    put(g, y, 6, 23, A(sel ? BLACK : YELLOW, bg), label);
    int w = put(g, y, 30, 32, A(sel ? BLACK : color, bg), value);
    put(g, y, 32 + w, 45 - w, A(sel ? BLACK : CYAN, bg), note);
}

static void button(const menu_t *n, grid_t *g, int x, int w, int item, const char *t)
{
    uint8_t at = n->cursor == item ? A(BLACK, CYAN) : A(WHITE, NAVY);
    fill(g, BUTTONS, x, w, at);
    put(g, BUTTONS, x + 2, w - 2, at, t);
}

static void yes_no(const menu_t *n, grid_t *g, int y, int item, const char *label, bool on, const char *note)
{
    line(n, g, y, item, label, on ? GREEN : RED, on ? "oui" : "non", note);
}

static void file_line(const menu_t *n, grid_t *g, int y, int item, const char *label, const char *path, const char *note)
{
    line(n, g, y, item, label, *path ? GREEN : CYAN, *path ? base(path) : "- vide -", note);
}

static const char *end_of(const char *s, int max)             /* les max derniers caractères */
{
    int k = 0;
    for (const char *p = s; *p; p++) k += (*p & 0xC0) != 0x80;
    for (; k > max; k--) do s++; while ((*s & 0xC0) == 0x80);
    return s;
}

static void draw_browser(const menu_t *n, grid_t *g)
{
    const char *title = n->cursor == I_ROM ? "Choisir la ROM" : n->cursor == I_CART ? "Choisir une cartouche" : n->cursor == I_TAPE ? "Choisir une cassette"
                      : n->cursor == I_STATE ? "Instantanés" : n->cursor == I_DISK1 ? "Choisir la disquette 1" : "Choisir la disquette 2";
    char t[PATH_CAP + 80], up[PATH_CAP];
    if (!n->folder) snprintf(t, sizeof t, "%s (%d)", title, n->nfiles);
    else {
        const char *dir = *n->dir ? n->dir : "lecteurs", *cut = end_of(dir, 32);
        snprintf(t, sizeof t, "%s : %s%s", title, cut > dir ? "..." : "", cut);
    }
    box(g, 4, LIST + 2, t);
    for (int i = n->top; i < rows(n) && i < n->top + LIST; i++) {
        int y = 5 + i - n->top, f = first(n);
        bool sel = i == n->file;
        const char *p = i >= f ? n->files[i - f] : NULL, *b;
        uint8_t at = A(sel ? BLACK : !p ? YELLOW : is_folder(p) ? GREEN : WHITE, sel ? CYAN : NAVY);
        if (p && !n->folder && !strcmp(p, NET_ITEM)) b = "Disquette de Prophet, par Internet";
        else if (p) b = strcmp(p, ROM_OPEN) || n->folder ? strcmp(p, ROM_BOOT) || n->folder ? base(p) : "ROM d'amorçage maison, cartouches seulement" : "SQLMON 2026.8, moniteur libre intégré";
        else if (n->folder) b = parent(n->dir, up) ? *up ? "Dossier parent" : "Autres lecteurs" : "Retour à la liste";
        else if (i) b = "Parcourir les dossiers de l'ordinateur...";
        else b = n->cursor == I_ROM ? "Par défaut : l'original, à défaut le libre" : n->cursor == I_STATE ? "Enregistrer un nouvel instantané" : "Retirer";
        fill(g, y, 3, COLS - 6, at);
        if (sel) g->ch[y][4] = FONT_TRI_R;
        put(g, y, 6, n->folder ? 68 : 50, at, b);
        if (p && !n->folder && b == base(p) && b > p) { snprintf(t, sizeof t, "%.*s", (int)(b - p - 1), p); put(g, y, 58, 16, at, end_of(t, 16)); }
    }
    static const char *const kinds[] = {".rom et .bin de 4 ou 8 Kio", ".rom et .bin de 64 Kio au plus", ".wav", ".sqs", ".dsk et .imd"};
    const char *kind = kinds[n->cursor == I_ROM ? 0 : n->cursor == I_CART ? 1 : n->cursor == I_TAPE ? 2 : n->cursor == I_STATE ? 3 : 4];
    snprintf(t, sizeof t, "%s : %s", n->cut ? "Trop de fichiers, liste incomplète. Montrés" : "Fichiers montrés", kind);
    put(g, 25, 3, 74, A(CYAN, BLACK), t);
    if (n->wrong) { snprintf(t, sizeof t, n->wrong > 1 ? "%d autres fichiers écartés : pas au bon format" : "%d autre fichier écarté : pas au bon format", n->wrong); put(g, 26, 3, 74, A(YELLOW, BLACK), t); }
    if (n->nfiles || n->folder) return;
    put(g, 8, 6, 70, A(CYAN, NAVY), n->cursor == I_STATE ? "Aucun instantané dans " STATE_DIR "/ ni dans le dossier courant." : "Aucun fichier dans cartouches/, cassettes/, disquettes/, roms/");
    if (n->cursor != I_STATE) put(g, 9, 6, 70, A(CYAN, NAVY), "ni dans le dossier courant. On peut aussi en déposer un sur la fenêtre");
}

static void draw_main(const menu_t *n, grid_t *g)
{
    const config_t *c = n->c;
    const squale_t *m = n->m;
    char t[80];
    box(g, 3, 4, "Machine");
    line(n, g, 4, I_ROM, "ROM", m->internal ? YELLOW : GREEN, media_rom_name(m, c), "relance la machine");
    file_line(n, g, 5, I_CART, "Cartouche", c->cart, "relance la machine");
    box(g, 8, 8, "Cassette et disquettes");
    file_line(n, g, 9, I_TAPE, "Cassette", c->tape, "");
    snprintf(t, sizeof t, "%u / %u s", m->tape.len ? m->tape_pos / m->tape.rate : 0, m->tape.len ? m->tape.len / m->tape.rate : 0);
    line(n, g, 10, I_PLAY, "Magnétophone", m->playing ? GREEN : CYAN, m->playing ? "lecture" : "arrêt", t);
    yes_no(n, g, 11, I_TURBO, "Lecture accélérée", c->turbo, "pendant un chargement");
    for (int d = 0; d < 2; d++) {
        const disk_t *k = m->fdc.disk[d];
        file_line(n, g, 12 + d, I_DISK1 + d, d ? "Disquette 2" : "Disquette 1", c->disk[d], !k ? "" : k->dirty ? "modifiée, sera réécrite" : k->protect ? "protégée" : "");
    }
    yes_no(n, g, 14, I_PROTECT, "Protéger les disquettes", c->protect, c->protect ? "aucune écriture possible" : "les fichiers sont réécrits");
    box(g, 16, 10, "Son, affichage, imprimante, modem, Wi-Fi, instantanés");
    snprintf(t, sizeof t, "%d %%", c->volume);
    line(n, g, 17, I_VOLUME, "Volume", c->volume ? GREEN : RED, t, "");
    snprintf(t, sizeof t, "x %d", c->scale);
    line(n, g, 18, I_SCALE, "Taille de la fenêtre", GREEN, t, "");
    yes_no(n, g, 19, I_FULL, "Plein écran", c->full, "aussi par F11");
    const char *note = m->printer && *printer_file(m->printer) ? printer_file(m->printer) : c->printer ? "vers " PRINT_DIR "/" : "un programme qui imprime attendra";
    line(n, g, 20, I_PRINTER, "Imprimante", c->printer ? GREEN : CYAN, printer_names[c->printer], note);
    static const char *const line_names[] = {"raccroché", "appel en cours", "en ligne", "l'appel a échoué", "communication coupée"};
    if (n->editing) { snprintf(t, sizeof t, "%s_", n->text); line(n, g, 21, I_MODEM, "Modem", GREEN, strlen(t) > 32 ? t + strlen(t) - 32 : t, "HOTE:PORT"); }
    else line(n, g, 21, I_MODEM, "Modem", *c->modem ? GREEN : CYAN, *c->modem ? c->modem : "- débranché -", m->modem ? line_names[modem_state(m->modem)] : "");
    yes_no(n, g, 22, I_WIFI, "Carte Wi-Fi", m->wifi, !m->wifi ? "le programme y compose lui-même" : wifi_peek(m->wifi, 0) & 4 ? "ligne libre" : "en ligne");
    const int net = media_net_state(m);
    line(n, g, 23, I_NET, "Disque N: du réseau", net == NET_BRANCHE ? GREEN : CYAN, net == NET_BRANCHE ? "branché" : net == NET_LIBRE ? "brancher" : "-", net == NET_BRANCHE ? "Entrée le débranche" : net == NET_LIBRE ? "catalogue Prophet" : net == NET_ANCIEN ? "SQLDOS trop ancien" : "à l'invite +++ de SQLDOS");
    line(n, g, 24, I_STATE, "Instantanés", CYAN, "enregistrer ou reprendre", "aussi par F2 et F4");
    button(n, g, 2, 22, I_RESET, "Réinitialiser (F5)");
    button(n, g, 26, 32, I_SAVE, "Enregistrer la configuration");
    button(n, g, 60, 18, I_RESUME, "Reprendre");
}

void menu_draw(const menu_t *n, uint8_t *rgb)
{
    static const uint8_t pal[9][3] = {{0, 0, 0}, {255, 64, 64}, {0, 255, 0}, {255, 255, 0}, {0, 0, 255}, {255, 0, 255}, {0, 255, 255}, {255, 255, 255}, {0, 0, 96}};
    grid_t g;
    char t[96];
    for (int y = 0; y < ROWS; y++) fill(&g, y, 0, COLS, A(WHITE, y < 2 ? BLUE : BLACK));
    for (const char *p = "PHOSQUALE", *q = p; *q; q++) { snprintf(t, sizeof t, "%c", *q); put(&g, 0, 3 + 2 * (int)(q - p), 1, A(WHITE, BLUE), t); }
    put(&g, 1, 3, 40, A(YELLOW, BLUE), "Squale, Apollo 7");
    snprintf(t, sizeof t, "Configuration   v%s", PHOSQUALE_VERSION);
    put(&g, 1, COLS - 3 - (int)strlen(t), 40, A(CYAN, BLUE), t);
    for (int x = 0; x < COLS; x++) { g.ch[2][x] = FONT_HLINE; g.at[2][x] = A(CYAN, BLACK); }
    if (n->browsing) draw_browser(n, &g);
    else draw_main(n, &g);
    if (*n->msg) {
        uint8_t at = A(n->error ? RED : YELLOW, BLACK);
        g.ch[27][3] = n->error ? FONT_CROSS : FONT_CHECK;
        g.at[27][3] = at;
        put(&g, 27, 5, 73, at, n->msg);
    }
    fill(&g, 29, 0, COLS, A(CYAN, NAVY));
    put(&g, 29, 2, 77, A(CYAN, NAVY), n->browsing ? n->folder ? "Entrée ouvrir ou prendre   Gauche dossier parent   une lettre : nom   Échap" : "Haut/Bas choisir   Entrée prendre   une lettre : fichier   Échap retour"
        : n->editing ? "Taper l'adresse   Effacement corrige   Entrée accepter   Échap annuler"
        : n->cursor == I_MODEM ? "Entrée saisir l'adresse à appeler   Suppr débrancher   Échap ou F1 reprendre"
        : n->cursor == I_WIFI ? "Entrée brancher ou retirer la carte   Échap ou F1 reprendre"
        : n->cursor == I_NET ? "Entrée brancher ou débrancher N:   Échap ou F1 reprendre"
        : n->cursor == I_PLAY ? "Entrée lecture ou arrêt   Gauche rembobiner   Échap ou F1 reprendre"
        : file_item(n->cursor) ? n->cursor == I_ROM ? "Entrée choisir   Suppr par défaut   Échap ou F1 reprendre" : "Entrée choisir   Suppr retirer   Échap ou F1 reprendre"
        : "Haut/Bas ligne   Gauche/Droite changer   Entrée activer   Échap reprendre");
    for (int y = 0; y < MENU_H; y++)
        for (int x = 0; x < MENU_W; x++) {
            uint8_t at = g.at[y / 16][x / 8];
            bool on = font8[g.ch[y / 16][x / 8]][(y & 15) >> 1] >> (x & 7) & 1;
            memcpy(rgb + (y * MENU_W + x) * 3, pal[on ? at >> 4 : at & 15], 3);
        }
}
