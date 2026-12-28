/* SPDX-License-Identifier: EUPL-1.2 */
/* titre SORTIE.bin SORTIE.inc IMAGE.txt... : range les images du jeu Invasion pour l'EF9365, l'une après l'autre.
 * Entrée : 256 lignes de 256 chiffres hexadécimaux, les couleurs de REG1, ou 128 lignes de 128, à montrer en double. Sortie : y sous la dernière ligne, nombre de fois
 * que chaque ligne se trace, puis ligne par ligne depuis le haut : couleur dans
 * les quatre bits forts, longueur - 1 dans les faibles ; 15 : la longueur - 1 est l'octet suivant. Le noir (7) se saute. Les dernières lignes, toutes noires, sont omises.
 * Le .inc donne l'adresse de chaque image, nommée d'après son fichier, et TITREF, la fin. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>

enum { L = 256, NOIR = 7, ADR = 0x4000, FIN = 0xBE00 };

static unsigned char p[L][L], z[4 * L * L * 2 + 4];

static int cote;                        /* 256, ou 128 : points doublés */

static int lit(const char *nom)
{
    int lignes = 0;
    FILE *f = fopen(nom, "r");
    if (!f) { perror(nom); return 0; }
    cote = L;
    for (int y = 0; y < cote; y++) {
        char s[300];
        size_t l = fgets(s, sizeof s, f) ? strspn(s, "0123456789ABCDEF") : 0;
        if (!y && l == L / 2) cote = L / 2;
        if (l != (size_t)cote) { fprintf(stderr, "%s : ligne %d incorrecte\n", nom, y + 1); fclose(f); return 0; }
        for (int x = 0; x < cote; x++) {
            p[y][x] = (unsigned char)(s[x] <= '9' ? s[x] - '0' : s[x] - 'A' + 10);
            if (p[y][x] == 15) p[y][x] = NOIR;
            if (p[y][x] != NOIR) lignes = y + 1;
        }
    }
    fclose(f);
    if (!lignes) fprintf(stderr, "%s : image vide\n", nom);
    return lignes;
}

int main(int argc, char **argv)
{
    size_t n = 0;
    FILE *f;
    if (argc < 4 || argc > 15) { fputs("titre SORTIE.bin SORTIE.inc IMAGE.txt... (douze au plus)\n", stderr); return 2; }
    if (!(f = fopen(argv[2], "w"))) { perror(argv[2]); return 1; }
    for (int a = 3; a < argc; a++) {
        const char *nom = strrchr(argv[a], '/') ? strrchr(argv[a], '/') + 1 : argv[a];
        size_t avant = n;
        int lignes = lit(argv[a]);
        if (!lignes) { fclose(f); return 1; }
        for (const char *c = nom; *c && *c != '.'; c++) fputc(toupper((unsigned char)*c), f);
        fprintf(f, " EQU $%X\n", (unsigned)(ADR + n));
        int fois = L / cote;
        if (n + 2u + 2u * L * L > sizeof z) { fputs("images trop grandes\n", stderr); fclose(f); return 1; }
        z[n++] = (unsigned char)(255 - lignes * fois);
        z[n++] = (unsigned char)fois;
        for (int y = 0; y < lignes; y++)
            for (int x = 0, k; x < cote; x += k) {
                for (k = 1; x + k < cote && p[y][x + k] == p[y][x]; k++) {}
                z[n++] = (unsigned char)(p[y][x] << 4 | (k * fois < 16 ? k * fois - 1 : 15));
                if (k * fois >= 16) z[n++] = (unsigned char)(k * fois - 1);
            }
        printf("%s : %d lignes, %zu octets\n", nom, lignes, n - avant);
    }
    fprintf(f, "TITREF EQU $%X\n", (unsigned)(ADR + n));
    if (fclose(f)) return 1;
    if (ADR + n > FIN) { fputs("images trop grandes\n", stderr); return 1; }
    if (!(f = fopen(argv[1], "wb")) || fwrite(z, 1, n, f) != n || fclose(f)) { perror(argv[1]); return 1; }
    return 0;
}
