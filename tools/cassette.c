/* SPDX-License-Identifier: EUPL-1.2 */
/* cassette PROGRAMME DÉBUT LANCEMENT SORTIE.wav (adresses en hexadécimal) : bande pour les commandes C et E du moniteur.
 * Format, rom/SPEC.md section 8 : début, fin, lancement, données, 0. À 1 200 bauds, 8 bits, 2 stops ; 1 300 Hz = 1, 2 100 Hz = 0. */
#include "tape.h"
#include <stdio.h>
#include <stdlib.h>

static tape_rec_t r;
static unsigned acc;

static void bit(int v) { for (acc += REC_RATE; acc >= 1200; acc -= 1200) rec_add(&r, v ? 1300 : 2100); }
static void octet(unsigned v) { bit(0); for (int i = 0; i < 8; i++) bit(v >> i & 1); bit(1); bit(1); }
static void mot(unsigned v) { octet(v >> 8 & 255); octet(v & 255); }
static void porteuse(int bits) { while (bits--) bit(1); }

int main(int argc, char **argv)
{
    static unsigned char d[0x10000];
    if (argc != 5) { fputs("cassette PROGRAMME DÉBUT LANCEMENT SORTIE.wav\n", stderr); return 2; }
    unsigned long debut = strtoul(argv[2], NULL, 16), lance = strtoul(argv[3], NULL, 16);
    FILE *f = fopen(argv[1], "rb");
    size_t n = f ? fread(d, 1, sizeof d, f) : 0;
    if (f) fclose(f);
    if (!n || debut + n > 0xF000 || lance > 0xFFFF) { fprintf(stderr, "%s : illisible, vide ou trop grand\n", argv[1]); return 1; }
    porteuse(3 * 1200);
    mot((unsigned)debut); mot((unsigned)(debut + n)); mot((unsigned)lance);
    for (size_t i = 0; i < n; i++) octet(d[i]);
    octet(0);
    porteuse(600);
    double s = (double)r.len / REC_RATE;
    if (!rec_save(&r, argv[4])) { perror(argv[4]); return 1; }
    printf("%s : %zu octets, %.0f s de bande\n", argv[4], n, s);
    free(r.data);
    return 0;
}
