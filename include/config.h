/* SPDX-License-Identifier: EUPL-1.2 */
/* Réglages communs à la ligne de commande, au menu F1 et au fichier phosquale.cfg ; mise en place des supports. */
#ifndef PHOSQUALE_CONFIG_H
#define PHOSQUALE_CONFIG_H
#include "squale.h"

#define DEFAULT_ROM "roms/sqmon_2r1.bin"
#define ROM_OPEN "libre"                   /* à la place d'un fichier : moniteur libre intégré */
#define ROM_BOOT "amorcage"                /* de même : ROM d'amorçage maison */
#define PRINT_DIR "impressions"
enum { LINE_CAP = 64, PATH_CAP = 512, MSG_CAP = 320 };

typedef struct {
    char rom[PATH_CAP], cart[PATH_CAP], tape[PATH_CAP], disk[2][PATH_CAP];     /* "" : moniteur par défaut, ou rien */
    char modem[LINE_CAP];                  /* HOTE:PORT, ou "" */
    bool turbo, protect, full, wifi, nano; /* wifi : carte Wi-Fi présente ; nano : coupleur Nano-Réseau présent */
    int scale, volume, printer;            /* 1 à 6 ; 0 à 100 ; PRN_... */
} config_t;

void config_init(config_t *c);
bool config_load(config_t *c, const char *path);             /* écarte ce qui est invalide ou absent du disque */
bool config_save(const config_t *c, const char *path);

/* Mise en place, ou retrait si path vaut NULL. msg reçoit le résultat, à montrer. En cas d'échec, rien ne change. */
bool media_rom(squale_t *m, config_t *c, const char *path, char msg[MSG_CAP]);     /* NULL : DEFAULT_ROM, sinon ROM_OPEN */
bool media_set_rom(squale_t *m, const char *path);           /* de même, sans relancer la machine */
bool media_is_rom(const char *path);       /* fichier nommé sqmon..., sqlmon... ou moniteur..., de 4 ou 8 Kio */
const char *media_rom_name(const squale_t *m, const config_t *c);          /* celui qui est en place */
bool media_cart(squale_t *m, config_t *c, const char *path, char msg[MSG_CAP]);    /* réinitialise la machine */
bool media_tape(squale_t *m, config_t *c, const char *path, char msg[MSG_CAP]);
bool media_disk(squale_t *m, config_t *c, int drive, const char *path, char msg[MSG_CAP]);
/* Disquette du catalogue Prophet : téléchargée dans NET_DISK, protégée, puis mise dans le lecteur comme une autre ; sans réseau, la copie précédente sert.
 * Aucun programme du Squale n'y prend part. La fenêtre attend pendant ce temps. */
#define NET_DISK "disquettes/prophet.imd"
extern char media_prophet[LINE_CAP];       /* HOTE:PORT ; changé par les essais */
bool media_net_disk(squale_t *m, config_t *c, int drive, char msg[MSG_CAP]);
bool media_drop(squale_t *m, config_t *c, const char *path, char msg[MSG_CAP]);    /* d'après l'extension */
void media_printer(squale_t *m, config_t *c, int type);      /* feuille neuve, dans PRINT_DIR */
bool media_modem(squale_t *m, config_t *c, const char *address, char msg[MSG_CAP]);        /* "" : débranche */
bool media_wifi(squale_t *m, config_t *c, bool present, char msg[MSG_CAP]);       /* branche ou retire la carte ; la retirer coupe l'appel */
enum { NET_AILLEURS, NET_ANCIEN, NET_LIBRE, NET_BRANCHE };     /* SQLDOS n'attend pas de commande ; il ne connaît pas NET ; prêt ; N: est branché */
int media_net_state(const squale_t *m);
bool media_net(squale_t *m, config_t *c, char msg[MSG_CAP]);   /* branche N: par la commande NET, tapée à la place de l'utilisateur, avec la carte s'il le faut ; ou le débranche */
void media_protect(squale_t *m, const config_t *c);
/* Écrit une disquette modifiée sans la sortir ; mêmes règles que media_eject */
bool media_flush(squale_t *m, int drive, char msg[MSG_CAP]);
/* Sort une disquette, écrite si elle a changé ; dans FICHIER.imd si son format ne convient plus. msg peut rester vide. */
bool media_eject(squale_t *m, int drive, char msg[MSG_CAP]);
void media_restart(squale_t *m);           /* réinitialise ; la carte contrôleur est débranchée si elle n'a aucune disquette */

int sdl_run(squale_t *m, config_t *c, const char *cfg_path);
#endif
