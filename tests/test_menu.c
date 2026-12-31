/* SPDX-License-Identifier: EUPL-1.2 */
/* Menu F1, fichier de réglages et mise en place des supports, dans un dossier d'essai. */
#include "check.h"
#include "menu.h"
#include "systeme.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static squale_t *m;
static config_t c;
static menu_t n;
static uint8_t rgb[MENU_W * MENU_H * 3], before[sizeof rgb];

static void file(const char *name, size_t size, uint8_t v)
{
    FILE *f = fopen(name, "wb");
    while (f && size--) fputc(v, f);
    if (f) fclose(f);
}

static void tape(const char *name)         /* WAV de 1 s, 8 bits, 8 kHz */
{
    static const uint8_t h[44] = "RIFF\x64\x1f\0\0WAVEfmt \x10\0\0\0\1\0\1\0\x40\x1f\0\0\x40\x1f\0\0\1\0\x8\0data\x40\x1f\0";
    FILE *f = fopen(name, "wb");
    if (!f) return;
    fwrite(h, 1, 44, f);
    for (int i = 0; i < 8000; i++) fputc(128, f);
    fclose(f);
}

static void disk(const char *name)
{
    disk_t *d = disk_blank();
    track_t *t = disk_track(d, 0, 0, false);
    t->count = 1;
    t->s[0] = (sector_t){.r = 1, .n = 1};
    CHECK(disk_save(d, name));
    disk_free(d);
}

static void at(int item) { menu_open(&n, m, &c, "essai.cfg"); n.cursor = item; }
static void take(int item, int file) { at(item); menu_key(&n, K_ENTER); n.file = file + (file > 0); menu_key(&n, K_ENTER); }       /* file : 0 retirer, 1 premier fichier ; entre les deux, le parcours */

static void test_config(void)
{
    config_t r;
    config_init(&c); config_init(&r);
    CHECK(c.scale == 3 && c.volume == 100);
    strcpy(c.cart, "roms/a.rom"); strcpy(c.disk[1], "disquettes/a.imd"); strcpy(c.tape, "absente.wav");
    c.turbo = c.protect = c.wifi = true; c.scale = 2; c.volume = 40; c.printer = PRN_EPSON; strcpy(c.modem, "[::1]:516");
    CHECK(config_save(&c, "essai.cfg"));
    CHECK(config_load(&r, "essai.cfg"));
    CHECK(!strcmp(r.cart, c.cart) && !strcmp(r.disk[1], c.disk[1]) && !*r.disk[0] && !*r.tape);          /* cassette absente écartée */
    CHECK(r.turbo && r.protect && r.wifi && !r.full && r.scale == 2 && r.volume == 40 && r.printer == PRN_EPSON && !strcmp(r.modem, c.modem));
    FILE *f = fopen("faux.cfg", "w");
    fprintf(f, "# rien\nsans egal\n=\ntaille=9\nvolume=-3\nimprimante=laser\nmodem=x\ninconnu=1\ncartouche=\n");
    for (int i = 0; i < 2000; i++) fputc('x', f);
    fclose(f);
    config_init(&r);
    CHECK(config_load(&r, "faux.cfg") && r.scale == 3 && r.volume == 100 && r.printer == PRN_TEXT && !*r.modem && !*r.cart);
    CHECK(!config_load(&r, "absent.cfg"));
    config_init(&c);
}

static void test_keys(void)
{
    at(I_CART);
    CHECK(n.open);
    menu_key(&n, K_UP); CHECK_EQ(n.cursor, I_ROM); menu_key(&n, K_UP); CHECK_EQ(n.cursor, I_RESUME);
    menu_key(&n, K_RIGHT); CHECK_EQ(n.cursor, I_RESET); menu_key(&n, K_UP); CHECK_EQ(n.cursor, I_STATE); for (int i = 0; i < 5; i++) menu_key(&n, K_UP);
    menu_key(&n, K_ENTER); CHECK(c.full && n.window); menu_key(&n, K_LEFT); CHECK(!c.full);
    at(I_VOLUME); menu_key(&n, K_RIGHT); CHECK_EQ(c.volume, 0); menu_key(&n, K_LEFT); CHECK_EQ(c.volume, 100);
    c.volume = 45; menu_key(&n, K_RIGHT); CHECK_EQ(c.volume, 50); c.volume = 100;
    at(I_PRINTER); menu_key(&n, K_RIGHT); CHECK(c.printer == PRN_EPSON && m->printer); menu_key(&n, K_RIGHT); CHECK(c.printer == PRN_NONE && !m->printer);
    menu_draw(&n, rgb); menu_key(&n, K_LEFT); CHECK_EQ(c.printer, PRN_EPSON); menu_key(&n, K_LEFT); CHECK_EQ(c.printer, PRN_TEXT);
    at(I_MODEM); menu_key(&n, K_ENTER); CHECK(n.editing); for (const char *s = "hote:2x3"; *s; s++) menu_key(&n, *s);
    menu_draw(&n, rgb); menu_key(&n, K_ENTER); CHECK(n.editing && n.error && !m->modem);
    menu_key(&n, K_DEL); menu_key(&n, K_DEL); menu_key(&n, '3'); menu_key(&n, K_ENTER); CHECK(!n.editing && !n.error && m->modem && !strcmp(c.modem, "hote:23"));
    menu_key(&n, K_ENTER); for (int i = 0; i < 100; i++) menu_key(&n, 'a'); CHECK_EQ(strlen(n.text), LINE_CAP - 1); menu_draw(&n, rgb);
    menu_key(&n, K_ESC); CHECK(n.open && !n.editing && !strcmp(c.modem, "hote:23")); menu_draw(&n, rgb);
    menu_key(&n, K_DEL); CHECK(!m->modem && !*c.modem);
    at(I_WIFI); CHECK_EQ(squale_peek(m, 0xF0A2), 0xFF); menu_draw(&n, rgb); menu_key(&n, K_DEL); CHECK(!m->wifi && !c.wifi);       /* Suppr ne branche pas */
    menu_key(&n, K_ENTER); CHECK(n.open && !n.error && c.wifi && m->wifi && *n.msg); CHECK_EQ(squale_peek(m, 0xF0A2), 0x50); CHECK_EQ(squale_peek(m, 0xF0A3), 1); menu_draw(&n, rgb);
    menu_key(&n, K_RIGHT); CHECK(!m->wifi && !c.wifi); CHECK_EQ(squale_peek(m, 0xF0A2), 0xFF); menu_key(&n, K_LEFT); CHECK(m->wifi && c.wifi); menu_key(&n, K_DEL); CHECK(!m->wifi && !c.wifi);
    /* disque N: : sans SQLDOS à l'invite, rien n'est tapé ni branché ; les flèches ne tapent jamais */
    at(I_NET); menu_draw(&n, rgb); menu_key(&n, K_ENTER); CHECK(n.open && n.error && *n.msg && !m->wifi && !m->type[0]);
    uint8_t garde[16]; const uint16_t pile = m->cpu.s; memcpy(garde, m->ram + 0xCD80, 9);
    memcpy(m->ram + 0xCD80, "\x8E\xCC\x8E\xBD\xCF\x00\xBD\xCD\x1B", 9); m->ram[0xC07D] = 0xCD; m->ram[0xC07E] = 0x89; m->cpu.s = 0xC079;
    CHECK_EQ(media_net_state(m), NET_ANCIEN); menu_key(&n, K_ENTER); CHECK(n.open && n.error && !m->type[0]); menu_draw(&n, rgb);
    m->ram[0xCCFD] = 'S'; m->ram[0xCCFE] = 'Q'; menu_draw(&n, rgb); menu_key(&n, K_RIGHT); menu_key(&n, K_LEFT); CHECK(n.open && !m->type[0]);
    menu_key(&n, K_ENTER); CHECK(!n.open && !n.error && m->wifi && c.wifi && !strcmp(m->type, "NET\n"));
    m->ram[0xDE01] = 0xC7; at(I_NET); menu_draw(&n, rgb); menu_key(&n, K_ENTER); CHECK(!n.open && !strcmp(m->type, "NET OFF\n"));
    m->cpu.s = 0x8000; CHECK_EQ(media_net_state(m), NET_AILLEURS);                 /* un programme a sa propre pile */
    m->cpu.s = pile; memcpy(m->ram + 0xCD80, garde, 9); m->ram[0xCCFD] = m->ram[0xCCFE] = m->ram[0xDE01] = m->ram[0xC07D] = m->ram[0xC07E] = 0; m->type[0] = 0; media_wifi(m, &c, false, n.msg);
    at(I_SCALE); for (int i = 0; i < 4; i++) menu_key(&n, K_RIGHT);
    CHECK_EQ(c.scale, 1); c.scale = 3;
    at(I_SAVE); menu_key(&n, K_ENTER); CHECK(!n.error && n.open && *n.msg);
    n.cfg_path = NULL; menu_key(&n, K_ENTER); CHECK(n.error);
    menu_key(&n, K_ESC); CHECK(!n.open);
}

static void test_media(void)
{
    /* cartouche : le moniteur, les caractères et les fichiers trop gros sont écartés de la liste */
    at(I_CART); menu_key(&n, K_ENTER); CHECK(n.browsing); CHECK_EQ(n.nfiles, 2);
    menu_key(&n, 'B'); CHECK_EQ(n.file, 3); menu_key(&n, K_ENTER);
    CHECK(!n.open && m->cart && m->cart[0] == 0xBB && !strcmp(c.cart, "roms/b.bin"));
    at(I_CART); menu_key(&n, K_ENTER); CHECK_EQ(n.file, 3);                      /* liste ouverte sur la cartouche en place */
    menu_key(&n, K_ESC); CHECK(n.open && !n.browsing);
    menu_key(&n, K_DEL); CHECK(n.open && !m->cart && !*c.cart);
    for (int i = 0; i < 20; i++) squale_frame(m);                               /* sans cartouche, la machine tourne */
    /* moniteur */
    take(I_ROM, 4); CHECK(!n.open && !strcmp(c.rom, "roms/sqmon_x.bin") && !m->internal && m->rom[0] == 0x12 && !strcmp(media_rom_name(m, &c), "sqmon_x.bin"));
    at(I_ROM); menu_key(&n, K_ENTER); CHECK_EQ(n.file, 5); CHECK_EQ(n.nfiles, 4); menu_draw(&n, rgb);               /* deux intégrées, deux fichiers */
    menu_key(&n, K_HOME); menu_key(&n, K_DOWN); menu_key(&n, K_DOWN); menu_key(&n, K_ENTER);
    CHECK(!n.open && !strcmp(c.rom, ROM_OPEN) && !m->internal && m->rom_banked && !memcmp(m->rom, open_rom, sizeof m->rom));
    CHECK(config_save(&c, "rom.cfg")); config_t d; config_init(&d); CHECK(config_load(&d, "rom.cfg") && !strcmp(d.rom, ROM_OPEN));
    take(I_ROM, 2); CHECK(m->internal && !m->rom_banked && !strcmp(c.rom, ROM_BOOT)); at(I_ROM); menu_draw(&n, rgb);
    menu_key(&n, K_DEL); CHECK(!n.error && !*c.rom && !memcmp(m->rom, open_rom, sizeof m->rom));                    /* pas d'original ici : le libre */
    char msg0[MSG_CAP]; CHECK(!media_rom(m, &c, "roms/a.rom", msg0) && !*c.rom && !memcmp(m->rom, open_rom, sizeof m->rom));
    CHECK(media_drop(m, &c, "rom/moniteur_y.bin", msg0) && !strcmp(c.rom, "rom/moniteur_y.bin") && m->rom[0] == 0x34);
    /* cassette */
    at(I_PLAY); menu_key(&n, K_ENTER); CHECK(n.error && !m->playing);
    take(I_TAPE, 1); CHECK(n.open && !n.browsing && m->tape.len && !strcmp(c.tape, "cassettes/k.wav"));
    n.cursor = I_PLAY; menu_key(&n, K_ENTER); CHECK(m->playing); menu_key(&n, K_ENTER); CHECK(!m->playing);
    m->tape_pos = 50; menu_key(&n, K_LEFT); CHECK_EQ(m->tape_pos, 0);
    n.cursor = I_TAPE; menu_key(&n, K_DEL); CHECK(!m->tape.len && !*c.tape);
    for (int i = 0; i < 5; i++) squale_frame(m);
    char msg[MSG_CAP];
    CHECK(!media_drop(m, &c, "roms/z.imd", msg) && *msg);
    CHECK(media_drop(m, &c, "roms/a.rom", msg) && m->cart);
}

static void test_disks(void)
{
    take(I_DISK1, 1); CHECK(m->fdc_on && m->fdc.disk[0] && !m->fdc.disk[0]->protect);
    take(I_DISK2, 1); CHECK(n.error && n.browsing && !m->fdc.disk[1]);           /* déjà dans l'autre lecteur */
    n.file = 3; menu_key(&n, K_ENTER); CHECK(!n.error && m->fdc.disk[1] && !strcmp(c.disk[1], "disquettes/b.imd"));
    at(I_PROTECT); menu_key(&n, K_ENTER); CHECK(c.protect && m->fdc.disk[0]->protect);
    menu_key(&n, K_ENTER); CHECK(!c.protect && !m->fdc.disk[0]->protect && !m->fdc.disk[1]->protect);
    /* reprise du même fichier : les changements sont écrits, puis relus */
    m->fdc.disk[0]->t[0][0]->s[0].data[5] = 0x99; m->fdc.disk[0]->dirty = true;
    take(I_DISK1, 1); CHECK(m->fdc.disk[0] && m->fdc.disk[0]->t[0][0]->s[0].data[5] == 0x99 && !m->fdc.disk[0]->dirty);
    /* format impossible en .dsk : écrite à côté, jamais perdue */
    CHECK(!rename("disquettes/b.imd", "disquettes/b.dsk"));
    free(m->fdc.disk[1]->path); m->fdc.disk[1]->path = strdup("disquettes/b.dsk");
    m->fdc.disk[1]->t[0][0]->s[0].data[5] = 0x77; m->fdc.disk[1]->dirty = true;
    at(I_DISK2); menu_key(&n, K_DEL); CHECK(!n.error && !m->fdc.disk[1] && !access("disquettes/b.dsk.imd", R_OK) && strstr(n.msg, "b.dsk.imd"));
    /* écriture impossible : la disquette reste dans le lecteur */
    take(I_DISK2, 2); CHECK(m->fdc.disk[1] != NULL);
    free(m->fdc.disk[1]->path); m->fdc.disk[1]->path = strdup("nulle/part.dsk"); m->fdc.disk[1]->dirty = true;
    at(I_DISK2); menu_key(&n, K_DEL); CHECK(n.error && m->fdc.disk[1]);
    m->fdc.disk[1]->dirty = false; menu_key(&n, K_DEL); CHECK(!m->fdc.disk[1]);
    at(I_DISK1); menu_key(&n, K_DEL); CHECK(!m->fdc.disk[0] && m->fdc_on);
    n.cursor = I_RESET; menu_key(&n, K_ENTER); CHECK(!n.open && !m->fdc_on);     /* carte vide débranchée */
}

/* ---------- parcours des dossiers ---------- */

static int find(const char *name)          /* ligne d'un nom, un dossier avec son « / » ; -1 : absent */
{
    for (int i = 0; i < n.nfiles; i++) { size_t k = strlen(n.files[i]), l = strlen(name); if (k >= l && !strcmp(n.files[i] + k - l, name) && (k == l || n.files[i][k - l - 1] == '/')) return i + (n.folder ? 1 : 2); }
    return -1;
}
static bool ends(const char *s, const char *t) { size_t k = strlen(s), l = strlen(t); return k >= l && !strcmp(s + k - l, t); }
static bool pick(const char *name) { int k = find(name); if (k < 0) { printf("absent : %s dans %s\n", name, n.dir); return false; } n.file = k; menu_key(&n, K_ENTER); return true; }

/* Ouvre le parcours pour ce support et va, au clavier, dans ce dossier sous le dossier d'essai */
static bool go(int item, const char *below)
{
    char to[PATH_CAP], name[PATH_CAP];
    at(item); menu_key(&n, K_ENTER); n.file = 1; menu_key(&n, K_ENTER);
    if (!system_here(to, sizeof to) || strlen(to) + strlen(below) + 2 > sizeof to) return false;
    strcat(strcat(to, "/"), below);
    for (int i = 0; i < 100 && strcmp(n.dir, to); i++) {
        size_t k = strlen(n.dir);
        if (strncmp(n.dir, to, k) || (k && n.dir[k - 1] != '/' && to[k] != '/')) { menu_key(&n, K_LEFT); continue; }
        const char *s = to + k + (k && to[k] == '/');
        size_t l = strcspn(s, "/");
        memcpy(name, s, l); strcpy(name + l, "/");
        if (!pick(name)) return false;
    }
    return !strcmp(n.dir, to);
}

static void test_folders(void)
{
    char here[PATH_CAP], want[PATH_CAP + 40];
    CHECK(system_here(here, sizeof here) && !strchr(here, '\\'));
    system_folder("ailleurs"); system_folder("ailleurs/Été 85"); system_folder("ailleurs/Été 85/vide"); system_folder("ailleurs/zone"); system_folder("ailleurs/.cache");
    file("ailleurs/Été 85/Démo.ROM", 500, 0xDE); file("ailleurs/Été 85/ma puce.bin", 0x2000, 0x56); file("ailleurs/Été 85/notes.txt", 10, 1); file("ailleurs/gros.bin", 0x10001, 1); file("ailleurs/zone/sqlmon.bin", 0x2000, 0x78);
    tape("ailleurs/Été 85/k7.wav"); disk("ailleurs/Été 85/d.imd");
    /* cartouche : du dossier courant à un sous-dossier accentué, puis retour par le dossier parent */
    at(I_CART); menu_key(&n, K_DEL); menu_key(&n, K_ENTER); CHECK_EQ(find("gros.bin"), -1);
    menu_key(&n, K_HOME); menu_key(&n, K_DOWN); menu_key(&n, K_ENTER);
    CHECK(n.browsing && n.folder && !strcmp(n.dir, here)); CHECK_EQ(n.file, 1); menu_draw(&n, before);
    CHECK(find("ailleurs/") == 1 && find("cassettes/") == 2 && find("essai.cfg") < 0);               /* par ordre alphabétique */
    CHECK(pick("ailleurs/") && ends(n.dir, "/ailleurs")); CHECK_EQ(n.nfiles, 2); CHECK_EQ(n.wrong, 1); CHECK(find("gros.bin") < 0 && find(".cache/") < 0);
    CHECK(pick("Été 85/")); CHECK_EQ(n.nfiles, 3); CHECK(find("vide/") == 1 && find("Démo.ROM") == 2 && find("ma puce.bin") == 3); menu_draw(&n, rgb); CHECK(memcmp(before, rgb, sizeof rgb));
    menu_key(&n, 'm'); CHECK_EQ(n.file, 3); menu_key(&n, 'v'); CHECK_EQ(n.file, 1);
    menu_key(&n, K_RIGHT); CHECK(ends(n.dir, "/vide")); CHECK_EQ(n.nfiles, 0); CHECK_EQ(n.file, 0); menu_draw(&n, rgb); menu_key(&n, 'a'); menu_key(&n, K_DOWN); CHECK_EQ(n.file, 0);
    menu_key(&n, K_ENTER); CHECK(ends(n.dir, "/Été 85") && n.file == 1);                             /* ligne « dossier parent » ; revenu sur le dossier quitté */
    menu_key(&n, K_LEFT); CHECK(ends(n.dir, "/ailleurs") && n.file == find("Été 85/")); menu_key(&n, K_DEL); CHECK(!strcmp(n.dir, here) && n.file == find("ailleurs/"));
    CHECK(pick("ailleurs/") && pick("Été 85/") && pick("Démo.ROM"));
    snprintf(want, sizeof want, "%s/ailleurs/Été 85/Démo.ROM", here);
    CHECK(!n.open && m->cart && m->cart[0] == 0xDE && !strcmp(c.cart, want));
    CHECK(config_save(&c, "loin.cfg")); config_t d; config_init(&d); CHECK(config_load(&d, "loin.cfg") && !strcmp(d.cart, want));
    /* liste courte : aussi le dossier du fichier en place ; le parcours s'y ouvre, sur lui */
    at(I_CART); menu_key(&n, K_ENTER); CHECK(!n.folder && n.file == find("Démo.ROM")); menu_draw(&n, rgb);
    n.file = 1; menu_key(&n, K_ENTER); CHECK(n.folder && ends(n.dir, "/Été 85") && n.file == find("Démo.ROM"));
    menu_key(&n, K_ESC); CHECK(n.browsing && !n.folder); menu_key(&n, K_ESC); CHECK(n.open && !n.browsing);
    /* ailleurs dans le menu, on repart du dernier dossier vu ; chaque support a ses fichiers */
    at(I_TAPE); menu_key(&n, K_ENTER); n.file = 1; menu_key(&n, K_ENTER); CHECK(ends(n.dir, "/Été 85")); CHECK_EQ(n.nfiles, 2);
    CHECK(pick("k7.wav") && n.open && !n.browsing && !n.error && m->tape.len); menu_key(&n, K_DEL);
    at(I_DISK2); menu_key(&n, K_ENTER); n.file = 1; menu_key(&n, K_ENTER); CHECK(pick("d.imd") && !n.error && m->fdc.disk[1]); menu_key(&n, K_DEL); CHECK(!m->fdc.disk[1]);
    /* ROM : n'importe quel nom, si la taille convient ; sqlmon... reconnu sans parcourir */
    CHECK(go(I_ROM, "ailleurs/Été 85")); CHECK_EQ(n.nfiles, 2); CHECK(pick("ma puce.bin") && !n.open && m->rom[0] == 0x56 && !strcmp(media_rom_name(m, &c), "ma puce.bin"));
    CHECK(media_is_rom("ailleurs/zone/sqlmon.bin"));
    at(I_ROM); menu_key(&n, K_DEL); at(I_CART); menu_key(&n, K_DEL);
    /* bonne extension, mauvais contenu : écarté de la liste, compté, et refusé s'il est déposé sur la fenêtre */
    file("ailleurs/zone/faux.wav", 5000, 'R'); file("ailleurs/zone/faux.imd", 1000, 'I'); file("ailleurs/zone/faux.DSK", 77, 0); file("ailleurs/zone/vide.wav", 0, 0); file("ailleurs/zone/court.rom", 0x1800, 1); file("ailleurs/zone/charset_ef9365.rom", 480, 0);
    tape("ailleurs/zone/vraie.WAV"); disk("ailleurs/zone/vraie.imd");
    CHECK(go(I_TAPE, "ailleurs/zone")); CHECK_EQ(n.nfiles, 1); CHECK_EQ(n.wrong, 2); menu_draw(&n, before); CHECK(find("vraie.WAV") == 1);
    CHECK(go(I_DISK1, "ailleurs/zone")); CHECK_EQ(n.nfiles, 1); CHECK_EQ(n.wrong, 2); CHECK(find("vraie.imd") == 1);
    CHECK(go(I_ROM, "ailleurs/zone")); CHECK_EQ(n.nfiles, 1); CHECK_EQ(n.wrong, 2); CHECK(find("sqlmon.bin") == 1);
    CHECK(go(I_CART, "ailleurs/zone")); CHECK_EQ(n.nfiles, 1); CHECK_EQ(n.wrong, 0); CHECK(find("court.rom") == 1);          /* ni moniteur ni caractères */
    static const char *const bad[] = {"ailleurs/zone/faux.wav", "ailleurs/zone/faux.imd", "ailleurs/zone/faux.DSK", "ailleurs/zone/vide.wav", "ailleurs/gros.bin"};
    char why[MSG_CAP];
    for (int i = 0; i < 5; i++) { *why = 0; CHECK(!media_drop(m, &c, bad[i], why) && *why); }
    CHECK(!*c.tape && !*c.disk[0] && !*c.cart);
    /* dossier disparu pendant qu'on le regarde : un message, et la liste reste */
    CHECK(go(I_CART, "ailleurs/Été 85")); int k = find("vide/"); CHECK(k > 0); rmdir("ailleurs/Été 85/vide");
    n.file = k; menu_key(&n, K_ENTER); CHECK(n.error && n.folder && ends(n.dir, "/Été 85")); menu_draw(&n, rgb);
    /* jusqu'en haut */
    for (int i = 0; i < 60; i++) { if (!strcmp(n.dir, "/") || !*n.dir) break; menu_key(&n, K_LEFT); }
    if (system_drives()) {
        CHECK(!*n.dir && n.file > 0 && !strncmp(n.files[n.file - 1], here, 3)); menu_draw(&n, rgb);          /* les lecteurs, sur celui d'où l'on vient */
        printf("lecteurs :"); for (int i = 0; i < n.nfiles; i++) printf(" %s", n.files[i]);
        puts("");
        char root[4]; memcpy(root, here, 3); root[3] = 0;
        menu_key(&n, K_ENTER); CHECK(!strcmp(n.dir, root) && n.nfiles > 0); CHECK(n.files[0][3] != '/'); menu_key(&n, K_LEFT); CHECK(!*n.dir);
    } else { CHECK(!strcmp(n.dir, "/")); CHECK(n.nfiles > 0 && n.files[0][0] == '/' && n.files[0][1] != '/'); }
    char top[PATH_CAP]; strcpy(top, n.dir); menu_key(&n, K_LEFT); CHECK(n.folder && !strcmp(n.dir, top));    /* rien au-dessus */
    n.file = 0; menu_draw(&n, rgb); menu_key(&n, K_ENTER); CHECK(n.browsing && !n.folder); menu_key(&n, K_ESC);
}

static void tape_head(const char *name) { FILE *f = fopen(name, "wb"); if (f) { fwrite("RIFF\4\0\0\0WAVE", 1, 12, f); fclose(f); } }
static void test_crowd(void)               /* plus de fichiers que la liste n'en tient */
{
    char p[60];
    system_folder("foule");
    for (int i = 0; i < MENU_FILES + 20; i++) { snprintf(p, sizeof p, "foule/%05d.wav", i); tape_head(p); }
    CHECK(go(I_TAPE, "foule")); CHECK_EQ(n.nfiles, MENU_FILES); CHECK(n.cut); menu_key(&n, K_END); CHECK_EQ(n.file, MENU_FILES); menu_draw(&n, rgb);
    menu_key(&n, K_LEFT); CHECK(!n.cut && find("foule/") == n.file);
}

static void test_states(void)
{
    m->ram[0x5000] = 0x42;
    take(I_STATE, 0); CHECK(n.open && !n.browsing && !n.error && !access("etats/etat0001.sqs", R_OK));
    m->ram[0x5000] = 0;
    take(I_STATE, 1); CHECK(!n.open && m->ram[0x5000] == 0x42);
    file("etats/etat0000.sqs", 40, 1);
    take(I_STATE, 1); CHECK(n.open && n.browsing && n.error && m->ram[0x5000] == 0x42);
    menu_draw(&n, rgb);
}

static void test_draw(void)
{
    at(I_ROM); menu_draw(&n, before);
    menu_key(&n, K_DOWN); menu_draw(&n, rgb);
    CHECK(memcmp(before, rgb, sizeof rgb)); CHECK(rgb[0] == 0 && rgb[2] == 255);
    memset(c.tape, 'x', PATH_CAP - 1); menu_draw(&n, rgb); c.tape[0] = 0;        /* nom démesuré : rien ne déborde */
    menu_key(&n, K_ENTER); menu_draw(&n, rgb);
    menu_key(&n, K_PGDN); CHECK_EQ(n.file, n.nfiles + 1); menu_key(&n, K_HOME); CHECK_EQ(n.file, 0);
    strcpy(n.msg, "\xC3"); menu_draw(&n, rgb);                                   /* UTF-8 coupé */
}

int main(int argc, char **argv)            /* paramètre : dossier d'essai déjà préparé, pour Windows */
{
    system_start(argc, argv);
    if (argc > 1 ? chdir(argv[1]) : system("rm -rf build/menu-test && mkdir -p build/menu-test && cd build/menu-test && mkdir roms rom cassettes disquettes") || chdir("build/menu-test")) return 1;
    file("roms/a.rom", 300, 0xAA); file("roms/b.bin", 0x10000, 0xBB); file("roms/gros.rom", 0x10001, 1); file("roms/charset_x.rom", 480, 0);
    file("roms/sqmon_x.bin", 0x1000, 0x12); file("rom/moniteur_y.bin", 0x2000, 0x34); file("roms/z.imd", 10, 1);
    tape("cassettes/k.wav"); disk("disquettes/a.imd"); disk("disquettes/b.imd");
    if (!(m = calloc(1, sizeof *m))) return 1;
    squale_init(m);
    test_config(); test_keys(); test_media(); test_disks(); test_folders(); test_states(); test_draw(); test_crowd();
    squale_free(m);
    free(m);
    return done("menu");
}
