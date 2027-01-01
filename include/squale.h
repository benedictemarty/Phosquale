/* SPDX-License-Identifier: EUPL-1.2 */
/* Machine Squale : bus, clavier, manettes, cartouche, cassette, son. */
#ifndef PHOSQUALE_SQUALE_H
#define PHOSQUALE_SQUALE_H
#include "acia6850.h"
#include "ay8910.h"
#include "ef9365.h"
#include "m6809.h"
#include "modem.h"
#include "nano.h"
#include "nanofid.h"
#include "hote.h"
#include "pia6821.h"
#include "printer.h"
#include "tape.h"
#include "wd1770.h"
#include "wifi.h"
#include <stddef.h>

#define PHOSQUALE_VERSION "0.57.0"
#define CPU_HZ 875000u                     /* quartz de 14 MHz / 4 sur EXTAL, divisé par 4 dans le 6809 */
#define FRAME_CYCLES (EF_LINE * EF_LINES / 2)
#define AUDIO_RATE 44100
#define AUDIO_CAP 2048
#define TYPE_CAP 1024

enum { JOY_RIGHT = 1, JOY_LEFT = 2, JOY_DOWN = 4, JOY_UP = 8, JOY_FIRE = 0x80 };
enum { K_LOCK = 0x10, K_SHIFT = 0x20, K_CTRL = 0x40 };     /* bits du port B de l'AY */

typedef struct {
    m6809_t cpu;
    ef9365_t gdp;
    pia6821_t kbd, cart_pia;               /* U75, U72 */
    ay8910_t ay;
    wd1770_t fdc;                          /* carte SS30 en option : WD1770 et son PIA */
    pia6821_t fdc_pia;
    bool fdc_on;
    acia6850_t acia;
    tape_t tape;
    tape_rec_t rec;
    bool playing, recording, rec_on;       /* recording : garder ce que la machine émet ; rec_on : émission ouverte */
    uint32_t tape_pos, tape_acc, rec_acc, rec_gap, polled;   /* rec_gap : silence encore à écrire ; polled : image du dernier accès à l'ACIA */
    uint8_t ram[0xF000], rom[0x2000], reg1;
    bool rom_banked, internal;             /* ROM de 8 Kio ; ROM d'amorçage maison */
    uint8_t *cart;
    uint32_t cart_size;
    uint16_t cart_addr;                    /* compteurs U73 et U74 */
    modem_t *modem;                        /* NULL : prise téléphonique vide */
    wifi_t *wifi;                          /* carte Wi-Fi en F0A0 ; NULL : absente */
    nano_t *nano;                          /* coupleur Nano-Réseau inventé en F0B0 ; NULL : absent */
    poste_t *nano_poste;                    /* transport du coupleur vers un maître (--nano-hote) ; NULL : non relié */
    nanofid_t *nanofid;                     /* coupleur Nano-Réseau fidèle en F0B0 (MC6854) ; NULL : absent */
    printer_t *printer;                    /* NULL : rien sur la prise ; un programme qui imprime attend alors sans fin */
    uint32_t ack;                          /* cycles avant l'acquittement de l'octet en cours */
    uint8_t key[8];                        /* colonnes PB, bits PA ; 1 = touche enfoncée */
    uint8_t mods, joy[2];
    uint32_t frames, frame_pos;
    uint64_t cycles;
    char type[TYPE_CAP];
    uint32_t type_pos, type_wait;
    uint8_t type_down, type_unlock;        /* type_unlock : appui sur Shift avant le texte, voir type_tick */
    uint32_t ay_acc, audio_acc, audio_n, audio_len;
    double audio_sum, audio_last, audio_dc;
    int16_t audio[AUDIO_CAP];
} squale_t;

extern const uint8_t palette[16][3];

void squale_init(squale_t *m);             /* m doit être à zéro ; ROM maison et caractères de remplacement */
void squale_free(squale_t *m);
void squale_reset(squale_t *m);
bool squale_load_rom(squale_t *m, const char *path);       /* 4 ou 8 Kio */
bool squale_load_charset(squale_t *m, const char *path);   /* 480 octets */
bool squale_load_cart(squale_t *m, const char *path);      /* 1 octet à 64 Kio */
bool squale_load_tape(squale_t *m, const char *path);      /* WAV ; la lecture part quand un programme écoute */
bool squale_load_disk(squale_t *m, int drive, const char *path);    /* branche aussi la carte contrôleur */
bool squale_eject(squale_t *m, int drive);                 /* écrit la disquette si elle a changé ; faux si l'écriture échoue */
void squale_plug_printer(squale_t *m, printer_t *p);       /* remplace la précédente ; NULL : débranche */
void squale_plug_modem(squale_t *m, modem_t *line);        /* de même */
void squale_plug_wifi(squale_t *m, wifi_t *card);
void squale_plug_nano(squale_t *m, nano_t *card);
void squale_plug_nano_poste(squale_t *m, poste_t *p);      /* relie (ou débranche) le coupleur à un maître */
void squale_plug_nanofid(squale_t *m, nanofid_t *card);    /* coupleur fidèle (MC6854) ; exclusif du coupleur inventé */
void squale_remove_cart(squale_t *m);
void squale_remove_tape(squale_t *m);
void squale_rewind(squale_t *m);
bool squale_tape_busy(const squale_t *m);                  /* un programme est en train de lire la bande */
int squale_step(squale_t *m);
void squale_frame(squale_t *m);
uint8_t squale_peek(const squale_t *m, uint16_t a);        /* sans effet de bord */
uint32_t crc32_of(const void *d, size_t n);
bool squale_screenshot(const squale_t *m, const char *path);

bool key_lookup(char c, int *row, int *bit, bool *shift);
void key_set(squale_t *m, int row, int bit, bool down);
void squale_pen(squale_t *m, int x, int y);                /* crayon posé sur l'écran, (0, 0) en haut à gauche ; dehors : écarté */
void squale_inputs(squale_t *m);           /* recalcule les broches après un changement de touche ou de manette */
bool squale_type(squale_t *m, const char *text);
void type_tick(squale_t *m);

void bootrom_build(uint8_t rom[0x1000]);
extern const uint8_t open_rom[0x2000];       /* moniteur libre, assemblé depuis rom/moniteur.asm */
void squale_open_rom(squale_t *m);           /* le met en place */
#endif
