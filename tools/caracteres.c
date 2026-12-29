/* SPDX-License-Identifier: EUPL-1.2 */
/* caracteres dessins.txt sortie.rom : 96 caractères de 5 x 8 points en 480 octets, comme le générateur de l'EF9365 :
 * 40 bits par caractère, ligne du haut d'abord, point de gauche au bit de poids fort. */
#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
    unsigned char rom[480] = {0};
    char l[200];
    int next = 32, row = 8, line = 0, code;
    FILE *f = argc == 3 ? fopen(argv[1], "r") : NULL;
    if (!f) { fputs("caracteres dessins.txt sortie.rom\n", stderr); return 1; }
    while (fgets(l, sizeof l, f)) {
        line++;
        l[strcspn(l, "\r\n")] = 0;
        if (!*l || *l == ';') continue;
        if (row == 8) {
            if (sscanf(l, "lettre %d", &code) != 1 || code != next || code > 127) goto bad;
            next++;
            row = 0;
            continue;
        }
        if (strlen(l) != 5 || strspn(l, "#.") != 5) goto bad;
        for (int x = 0; x < 5; x++) {
            int bit = row * 5 + x;
            if (l[x] == '#') rom[(code - 32) * 5 + (bit >> 3)] |= (unsigned char)(0x80 >> (bit & 7));
        }
        row++;
    }
    fclose(f);
    if (next != 128 || row != 8) { fprintf(stderr, "%s : il faut 96 caractères de huit lignes\n", argv[1]); return 1; }
    f = fopen(argv[2], "wb");
    if (!f || fwrite(rom, 1, sizeof rom, f) != sizeof rom || fclose(f)) { perror(argv[2]); return 1; }
    return 0;
bad:
    fprintf(stderr, "%s, ligne %d : « %s » refusé\n", argv[1], line, l);
    return 1;
}
