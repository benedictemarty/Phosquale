/* SPDX-License-Identifier: EUPL-1.2 */
#include "config.h"
#include "net.h"
#include "systeme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>

void config_init(config_t *c)
{
    memset(c, 0, sizeof *c);
    c->scale = 3;
    c->volume = 100;
    c->printer = PRN_TEXT;
}

bool config_load(config_t *c, const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return false;
    char l[PATH_CAP + 64];
    while (fgets(l, sizeof l, f)) {
        l[strcspn(l, "\r\n")] = 0;
        char *v = strchr(l, '=');
        if (*l == '#' || !v) continue;
        *v++ = 0;
        bool yes = !strcmp(v, "oui");
        char *dst = !strcmp(l, "moniteur") ? c->rom : !strcmp(l, "cartouche") ? c->cart : !strcmp(l, "cassette") ? c->tape
                  : !strcmp(l, "disquette_1") ? c->disk[0] : !strcmp(l, "disquette_2") ? c->disk[1] : NULL;
        if (dst) {
            if (!*v || strlen(v) >= PATH_CAP) continue;
            if (access(v, R_OK) && !(dst == c->rom && (!strcmp(v, ROM_OPEN) || !strcmp(v, ROM_BOOT)))) fprintf(stderr, "%s : %s introuvable, ignoré\n", path, v);
            else strcpy(dst, v);
        } else if (!strcmp(l, "cassette_rapide")) c->turbo = yes;
        else if (!strcmp(l, "disquettes_protegees")) c->protect = yes;
        else if (!strcmp(l, "plein_ecran")) c->full = yes;
        else if (!strcmp(l, "wifi")) c->wifi = yes;
        else if (!strcmp(l, "nano")) c->nano = yes;
        else if (!strcmp(l, "modem")) { if (strlen(v) < LINE_CAP && modem_address(v)) strcpy(c->modem, v); }
        else if (!strcmp(l, "imprimante")) { int n = printer_find(v); if (n >= 0) c->printer = n; }
        else if (!strcmp(l, "taille")) { int n = atoi(v); if (n >= 1 && n <= 6) c->scale = n; }
        else if (!strcmp(l, "volume")) { int n = atoi(v); if (n >= 0 && n <= 100) c->volume = n; }
    }
    fclose(f);
    return true;
}

bool config_save(const config_t *c, const char *path)
{
    FILE *f = fopen(path, "w");
    if (!f) return false;
    fprintf(f, "# Phosquale : lu au lancement avec fenêtre ; la ligne de commande l'emporte\n");
    fprintf(f, "moniteur=%s\ncartouche=%s\ncassette=%s\ncassette_rapide=%s\n", c->rom, c->cart, c->tape, c->turbo ? "oui" : "non");
    fprintf(f, "disquette_1=%s\ndisquette_2=%s\ndisquettes_protegees=%s\n", c->disk[0], c->disk[1], c->protect ? "oui" : "non");
    fprintf(f, "volume=%d\ntaille=%d\nplein_ecran=%s\n", c->volume, c->scale, c->full ? "oui" : "non");
    fprintf(f, "imprimante=%s\nmodem=%s\nwifi=%s\nnano=%s\n", printer_ids[c->printer], c->modem, c->wifi ? "oui" : "non", c->nano ? "oui" : "non");
    bool ok = !ferror(f);
    return !fclose(f) && ok;
}

/* ---------- supports ---------- */

static bool say(char *msg, bool ok, const char *t, const char *what)
{
    const char *s = strrchr(what, '/');
    snprintf(msg, MSG_CAP, "%s%.200s", t, s ? s + 1 : what);
    return ok;
}

static void keep(char *dst, const char *path) { snprintf(dst, PATH_CAP, "%s", path ? path : ""); }

void media_restart(squale_t *m)
{
    bool any = false;
    for (int i = 0; i < FDC_DRIVES; i++) any |= m->fdc.disk[i] != NULL;
    m->fdc_on &= any;                      /* branchée et vide, elle bloquerait le moniteur, comme sur la vraie machine */
    squale_reset(m);
}

bool media_set_rom(squale_t *m, const char *path)
{
    if (!path && squale_load_rom(m, DEFAULT_ROM)) return true;
    if (!path || !strcmp(path, ROM_OPEN)) { squale_open_rom(m); return true; }
    if (strcmp(path, ROM_BOOT)) return squale_load_rom(m, path);
    memset(m->rom, 0xFF, sizeof m->rom);
    bootrom_build(m->rom);
    m->rom_banked = false;
    return m->internal = true;
}

const char *media_rom_name(const squale_t *m, const config_t *c)
{
    if (m->internal) return "ROM d'amorçage maison";
    if (m->rom_banked && !memcmp(m->rom, open_rom, sizeof m->rom)) return "SQLMON 2026.9, moniteur libre";
    const char *p = *c->rom ? c->rom : DEFAULT_ROM, *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

bool media_is_rom(const char *path)
{
    struct stat s;
    const char *b = strrchr(path, '/');
    b = b ? b + 1 : path;
    return (!strncasecmp(b, "sqmon", 5) || !strncasecmp(b, "sqlmon", 6) || !strncasecmp(b, "moniteur", 8)) && !stat(path, &s) && S_ISREG(s.st_mode) && (s.st_size == 0x1000 || s.st_size == 0x2000);
}

bool media_rom(squale_t *m, config_t *c, const char *path, char msg[MSG_CAP])
{
    if (!media_set_rom(m, path)) return say(msg, false, "Moniteur refusé (4 ou 8 Kio attendus) : ", path);
    keep(c->rom, path);
    media_restart(m);
    return say(msg, true, "Moniteur : ", media_rom_name(m, c));
}

bool media_cart(squale_t *m, config_t *c, const char *path, char msg[MSG_CAP])
{
    if (!path) squale_remove_cart(m);
    else if (!squale_load_cart(m, path)) return say(msg, false, "Cartouche refusée (64 Kio au plus) : ", path);
    keep(c->cart, path);
    media_restart(m);
    return path ? say(msg, true, "Cartouche : ", path) : say(msg, true, "Cartouche retirée", "");
}

bool media_tape(squale_t *m, config_t *c, const char *path, char msg[MSG_CAP])
{
    if (!path) squale_remove_tape(m);
    else if (!squale_load_tape(m, path)) return say(msg, false, "Cassette refusée (WAV, 8 ou 16 bits attendu) : ", path);
    keep(c->tape, path);
    return path ? say(msg, true, "Cassette : ", path) : say(msg, true, "Cassette retirée", "");
}

bool media_modem(squale_t *m, config_t *c, const char *address, char msg[MSG_CAP])
{
    modem_t *line = *address && strlen(address) < LINE_CAP ? modem_open(address) : NULL;
    if (*address && !line) return say(msg, false, "Adresse refusée (HOTE:PORT attendu) : ", address);
    squale_plug_modem(m, line);
    if (line && m->reg1 & 0x20) modem_hangup(line);          /* ligne déjà prise : attend que le programme raccroche */
    snprintf(c->modem, sizeof c->modem, "%s", address);
    return line ? say(msg, true, "Modem relié à ", address) : say(msg, true, "Modem débranché", "");
}

bool media_wifi(squale_t *m, config_t *c, bool present, char msg[MSG_CAP])
{
    wifi_t *card = present ? wifi_open() : NULL;
    if (present && !card) return say(msg, false, "Carte Wi-Fi : mémoire insuffisante", "");
    squale_plug_wifi(m, card);
    c->wifi = present;
    return say(msg, true, present ? "Carte Wi-Fi branchée en F0A0" : "Carte Wi-Fi retirée", "");
}

int media_net_state(const squale_t *m)
{
    /* À l'invite, le bas de la pile de SQLDOS ramène juste après LDX #INVITE, JSR TEXTE, JSR INBUFF */
    enum { PILE = 0xC07F };
    const uint8_t *r = m->ram;
    const int retour = r[PILE - 2] << 8 | r[PILE - 1];
    if (m->cpu.s > PILE - 2 || m->cpu.s < PILE - 64 || retour < 0xCD00 + 9 || retour >= 0xD400) return NET_AILLEURS;
    const uint8_t *p = r + retour - 9;
    if (memcmp(p, "\x8E\xCC\x8E\xBD", 4) || memcmp(p + 6, "\xBD\xCD\x1B", 3)) return NET_AILLEURS;
    if (memcmp(r + 0xCCFD, "SQ", 2)) return NET_ANCIEN;
    return r[0xDE01] == 0xC7 ? NET_BRANCHE : NET_LIBRE;
}

bool media_net(squale_t *m, config_t *c, char msg[MSG_CAP])
{
    const int e = media_net_state(m);
    if (e == NET_AILLEURS) return say(msg, false, "Démarrer SQLDOS et attendre son invite +++, puis revenir ici", "");
    if (e == NET_ANCIEN) return say(msg, false, "Ce SQLDOS n'a pas la commande NET ; il faut une disquette de la 0.45.0 ou après", "");
    if (e == NET_LIBRE && !m->wifi && !media_wifi(m, c, true, msg)) return false;
    squale_type(m, e == NET_BRANCHE ? "NET OFF\n" : "NET\n");
    return say(msg, true, e == NET_BRANCHE ? "N: débranché" : "N: demandé au serveur", "");
}

void media_printer(squale_t *m, config_t *c, int type)
{
    char p[48] = PRINT_DIR "/page.png";
    int i = 1;
    c->printer = type;
    if (type == PRN_TEXT) do snprintf(p, sizeof p, PRINT_DIR "/texte-%03d.txt", i); while (!access(p, F_OK) && ++i <= 9999);
    squale_plug_printer(m, printer_open(type, p));
}

bool media_flush(squale_t *m, int drive, char msg[MSG_CAP])
{
    disk_t *d = m->fdc.disk[drive];
    char alt[PATH_CAP + 8];
    *msg = 0;
    if (!d || !d->dirty || !d->path || disk_save(d, d->path)) return true;
    if (snprintf(alt, sizeof alt, "%s.imd", d->path) >= (int)sizeof alt || !access(alt, F_OK) || !disk_save(d, alt))
        return say(msg, false, "Disquette modifiée, écriture impossible : ", d->path);
    return say(msg, true, "Le format .dsk ne convient plus ; disquette écrite dans ", alt);
}

bool media_eject(squale_t *m, int drive, char msg[MSG_CAP]) { return media_flush(m, drive, msg) && squale_eject(m, drive); }

void media_protect(squale_t *m, const config_t *c)
{
    for (int i = 0; i < FDC_DRIVES; i++) {
        disk_t *d = m->fdc.disk[i];
        if (d) d->protect = c->protect || (d->path && !access(d->path, F_OK) && access(d->path, W_OK));
    }
}

bool media_disk(squale_t *m, config_t *c, int drive, const char *path, char msg[MSG_CAP])
{
    const disk_t *other = m->fdc.disk[!drive];
    char note[MSG_CAP];
    if (path && other && other->path && system_same(path, other->path))
        return say(msg, false, "Cette disquette est déjà dans l'autre lecteur", "");
    disk_t *test = path ? disk_open(path) : NULL;
    if (path && !test) return say(msg, false, "Disquette refusée (.dsk ou .imd attendu) : ", path);
    disk_free(test);
    if (!media_eject(m, drive, msg)) return false;
    strcpy(note, msg);
    keep(c->disk[drive], NULL);
    if (path) {
        if (!squale_load_disk(m, drive, path)) return say(msg, false, "Disquette illisible : ", path);
        keep(c->disk[drive], path);
        media_protect(m, c);
        say(msg, true, drive ? "Disquette 2 : " : "Disquette 1 : ", path);
    } else say(msg, true, drive ? "Disquette 2 retirée" : "Disquette 1 retirée", "");
    if (*note) strcpy(msg, note);
    return true;
}

char media_prophet[LINE_CAP] = "prophet.3617.fr:8998";

/* L'image du réseau a autant de secteurs dans chaque piste. FLEX veut une piste 0 en simple densité, dix secteurs par face : lui rendre sa forme,
 * si le reste est bien vide, et espacer les secteurs, comme sur une disquette formatée par SQLDOS. */
static bool shape_disk(disk_t *d)
{
    static const uint8_t vide[256];
    for (int h = 0; h < 2; h++) {
        const track_t *t = d->t[0][h];
        if (!t || t->count != 16) return true;                /* une autre géométrie : la laisser */
        for (int i = 0; i < 16; i++) if (t->s[i].r > 20 && memcmp(t->s[i].data, vide, 256)) return true;
    }
    static sector_t s[32];
    for (int i = 0; i < 32; i++) s[i] = d->t[0][i / 16]->s[i % 16];
    for (int h = 0; h < 2; h++) {
        track_t *t = disk_track(d, 0, h, false);
        if (!t) return false;
        t->count = 10;
        for (int i = 0, k = 0; i < 10; i++, k = (k + 3) % 10) { t->s[k] = s[h * 10 + i]; t->s[k].h = (uint8_t)h; }
    }
    for (int c = 1; c < DISK_TRACKS; c++)
        for (int h = 0; h < 2; h++) {
            track_t *t = d->t[c][h];
            if (!t || t->count != 16) continue;
            memcpy(s, t->s, 16 * sizeof *s);
            for (int i = 0, k = 0; i < 16; i++, k = (k + 5) % 16) t->s[k] = s[i];
        }
    return true;
}

static bool fetch_disk(void)
{
    enum { MAX = 1 << 20 };
    static const char tmp[] = NET_DISK ".tmp";
    char host[LINE_CAP];
    snprintf(host, sizeof host, "%s", media_prophet);
    char *port = strrchr(host, ':');
    uint8_t *d = malloc(MAX);
    if (!port || !d) { free(d); return false; }
    *port++ = 0;
    const long n = net_fetch(host, port, "/files/n-squale/2", d, MAX);
    bool ok = false;
    if (n > 0) {
        system_folder("disquettes");
        FILE *f = fopen(tmp, "wb");
        ok = f && fwrite(d, 1, (size_t)n, f) == (size_t)n;
        if (f && fclose(f)) ok = false;
        disk_t *t = ok ? disk_open(tmp) : NULL;                 /* une vraie disquette ? sinon, l'ancienne copie reste */
        ok = t && shape_disk(t) && disk_save(t, tmp);
        disk_free(t);
        if (ok) {
            chmod(NET_DISK, 0644);                             /* Windows ne remplace pas un fichier protégé */
            ok = system_replace(tmp, NET_DISK) && !chmod(NET_DISK, 0444);
        }
        if (!ok) remove(tmp);
    }
    free(d);
    return ok;
}

bool media_net_disk(squale_t *m, config_t *c, int drive, char msg[MSG_CAP])
{
    const disk_t *other = m->fdc.disk[!drive];
    if (other && other->path && system_same(other->path, NET_DISK)) return say(msg, false, "Cette disquette est déjà dans l'autre lecteur", "");
    const bool neuve = fetch_disk();
    if (!neuve && access(NET_DISK, R_OK)) return say(msg, false, "Prophet ne répond pas ; vérifier la connexion à Internet", "");
    if (!media_disk(m, c, drive, NET_DISK, msg)) return false;
    return say(msg, true, neuve ? "Disquette de Prophet en place, à lire seulement" : "Prophet ne répond pas : copie du dernier téléchargement en place", "");
}

bool media_drop(squale_t *m, config_t *c, const char *path, char msg[MSG_CAP])
{
    const char *e = strrchr(path, '.');
    if (e && !strcasecmp(e, ".wav")) return media_tape(m, c, path, msg);
    if (e && (!strcasecmp(e, ".dsk") || !strcasecmp(e, ".imd"))) return media_disk(m, c, 0, path, msg);
    return media_is_rom(path) ? media_rom(m, c, path, msg) : media_cart(m, c, path, msg);
}
