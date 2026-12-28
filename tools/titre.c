/* SPDX-License-Identifier: EUPL-1.2 */
/* titre IMAGE.txt SORTIE.bin SORTIE.inc : range l'image du titre d'Invader pour l'EF9365.
 * Entrée : 256 lignes de 256 chiffres hexadécimaux, les couleurs de REG1. Sortie, ligne par ligne depuis le haut : couleur dans les quatre bits
 * forts, longueur - 1 dans les faibles ; 15 : la longueur - 1 est l'octet suivant. Le noir (7) se saute. Les dernières lignes, toutes noires, sont omises. */
#include <stdio.h>
#include <string.h>

enum { L = 256, NOIR = 7, ADR = 0x4000, FIN = 0xBE00 };

int main(int argc, char **argv)
{
    static unsigned char p[L][L], z[L * L * 2];
    size_t n = 0;
    int lignes = 0;
    FILE *f = argc == 4 ? fopen(argv[1], "r") : NULL;
    if (!f) { fputs("titre IMAGE.txt SORTIE.bin SORTIE.inc\n", stderr); return 2; }
    for (int y = 0; y < L; y++) {
        char s[300];
        if (!fgets(s, sizeof s, f) || strspn(s, "0123456789ABCDEF") != L) { fprintf(stderr, "%s : ligne %d incorrecte\n", argv[1], y + 1); return 1; }
        for (int x = 0; x < L; x++) {
            p[y][x] = (unsigned char)(s[x] <= '9' ? s[x] - '0' : s[x] - 'A' + 10);
            if (p[y][x] == 15) p[y][x] = NOIR;
            if (p[y][x] != NOIR) lignes = y + 1;
        }
    }
    fclose(f);
    for (int y = 0; y < lignes; y++)
        for (int x = 0, k; x < L; x += k) {
            for (k = 1; x + k < L && p[y][x + k] == p[y][x]; k++) {}
            z[n++] = (unsigned char)(p[y][x] << 4 | (k < 16 ? k - 1 : 15));
            if (k >= 16) z[n++] = (unsigned char)(k - 1);
        }
    if (!lignes || ADR + n > FIN) { fputs("image vide ou trop grande\n", stderr); return 1; }
    if (!(f = fopen(argv[2], "wb")) || fwrite(z, 1, n, f) != n || fclose(f)) { perror(argv[2]); return 1; }
    if (!(f = fopen(argv[3], "w"))) { perror(argv[3]); return 1; }
    fprintf(f, "TITRE   EQU $%X\nTITREF  EQU $%X\nTITREB  EQU %d ; y sous la dernière ligne\n", ADR, (unsigned)(ADR + n), 255 - lignes);
    printf("%s : %d lignes, %zu octets\n", argv[2], lignes, n);
    return fclose(f) != 0;
}
