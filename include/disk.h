/* SPDX-License-Identifier: EUPL-1.2 */
/* Disquette en mémoire, secteur par secteur ; images .imd (ImageDisk) et .dsk (secteurs de 256 octets, ordre de FLEX). */
#ifndef PHOSQUALE_DISK_H
#define PHOSQUALE_DISK_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define DISK_TRACKS 84
#define TRACK_SECTORS 32
typedef struct { uint8_t c, h, r, n; bool deleted, bad; uint8_t data[1024]; } sector_t;     /* n : 128 << n octets */
typedef struct { bool dd; uint8_t count; sector_t s[TRACK_SECTORS]; } track_t;
typedef struct {
    track_t *t[DISK_TRACKS][2];            /* NULL : piste non formatée */
    bool protect, dirty;
    char *path;
} disk_t;

disk_t *disk_open(const char *path);       /* .imd reconnu à son en-tête, sinon .dsk ; NULL si refusé */
disk_t *disk_blank(void);                  /* non formatée */
bool disk_save(disk_t *d, const char *path);             /* .dsk si le nom finit ainsi et si la géométrie le permet, sinon .imd */
bool disk_dsk_ok(const disk_t *d);
bool disk_same(const disk_t *a, const disk_t *b);         /* même contenu */
void disk_free(disk_t *d);
track_t *disk_track(disk_t *d, int c, int h, bool dd);   /* piste remise à neuf */
#endif
