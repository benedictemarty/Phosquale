/* SPDX-License-Identifier: EUPL-1.2 */
/* Contrôleur WD1770 (8 MHz) et lecteurs 5"1/4 à 300 tours par minute. Temps en cycles du 6809. */
#ifndef PHOSQUALE_WD1770_H
#define PHOSQUALE_WD1770_H
#include "disk.h"

#define FDC_DRIVES 4
#define FDC_REV 175000                     /* un tour, 200 ms à 875 kHz */
enum { FDC_BUSY = 1, FDC_DRQ = 2, FDC_LOST = 4, FDC_CRC = 8, FDC_RNF = 16, FDC_SPUN = 32, FDC_WP = 64, FDC_MOTOR = 128 };

typedef struct {
    disk_t *disk[FDC_DRIVES];
    uint8_t head[FDC_DRIVES];
    int drive;                             /* lecteur choisi, ou -1 */
    bool side, dd;
    uint8_t cmd, track, sector, data, status;
    bool type1, motor;
    int8_t dir;                            /* sens du dernier pas */
    int state, left;                       /* left : cycles avant l'étape suivante */
    int rot, idle;                         /* position du disque ; tours sans commande */
    int pos;                               /* octet en cours */
    int at;                                /* rang du secteur en cours sur la piste */
    uint8_t raw[8192];                     /* formatage */
} wd1770_t;

void fdc_reset(wd1770_t *f);
bool fdc_valid(const wd1770_t *f);         /* état cohérent, pour un instantané relu */
void fdc_run(wd1770_t *f, int cycles);
uint8_t fdc_peek(const wd1770_t *f, int r);
uint8_t fdc_read(wd1770_t *f, int r);
void fdc_write(wd1770_t *f, int r, uint8_t v);
#endif
