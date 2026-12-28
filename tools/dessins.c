/* SPDX-License-Identifier: EUPL-1.2 */
/* dessins source.txt sortie.inc : convertit des dessins en traits pour l'EF9365. Chaque trait : x, y depuis le bas, longueur - 1, commande ($18 à $1F) ;
 * $FE, couleur : change de couleur ; $FF termine. Un « # » prend la couleur du moment, un chiffre hexadécimal une couleur fixe de REG1, peinte par-dessus. Un nom précédé de « + » donne seulement ses points, NOM_p : trois octets par ligne, de bas en haut. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { L = 24, H = 16 };
static char pt[H][64];
static bool fait[H][L];

static char couche;                                              /* « # » d'abord : ses traits peuvent passer sous les autres couleurs */

static bool plein(int x, int y, int w, int h) { return x >= 0 && x < w && y >= 0 && y < h && (couche == '#' ? pt[y][x] != '.' : pt[y][x] == couche); }

int main(int argc, char **argv)
{
    static const struct { int dx, dy, cmd; } sens[] = {{1, 0, 0x18}, {0, 1, 0x1A}, {1, 1, 0x19}, {1, -1, 0x1D}};
    char s[128], nom[40];
    int w, h;
    FILE *f = argc == 3 ? fopen(argv[1], "r") : NULL, *o = f ? fopen(argv[2], "w") : NULL;
    if (!o) { fprintf(stderr, "dessins source.txt sortie.inc\n"); return 2; }
    fputs("; Produit par tools/dessins.c, ne pas modifier\n", o);
    while (fgets(s, sizeof s, f)) {
        if (*s == ';' || *s == '\n') continue;
        if (sscanf(s, "%39s %d %d", nom, &w, &h) != 3 || w < 1 || w > L || h < 1 || h > H) { fprintf(stderr, "En-tête incorrect : %s", s); return 1; }
        for (int y = h - 1; y >= 0; y--) {
            if (!fgets(pt[y], sizeof pt[y], f)) { fprintf(stderr, "%s : incomplet\n", nom); return 1; }
            pt[y][strcspn(pt[y], "\r\n")] = 0;
            if ((int)strlen(pt[y]) != w || strspn(pt[y], ".#0123456789ABCDE") != (size_t)w) { fprintf(stderr, "%s, ligne %d : largeur ou signe incorrect\n", nom, h - y); return 1; }
        }
        bool points = *nom == '+';
        if (!points) fprintf(o, "%s\n", nom);
        memset(fait, 0, sizeof fait);
        for (const char *c = "#0123456789ABCDE"; !points && *c; c++) {
        couche = *c;
        bool present = false;
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) present |= pt[y][x] == couche;
        if (!present) continue;
        if (couche != '#') fprintf(o, "        FCB $FE,$4%c\n", couche);
        for (;;) {                                            /* à chaque tour, le trait qui couvre le plus de points neufs */
            int mieux = 0, mx = 0, my = 0, mn = 0, ms = 0;
            for (int d = 0; d < 4; d++)
                for (int y = 0; y < h; y++)
                    for (int x = 0; x < w; x++) {
                        int neufs = 0, u = x, v = y;
                        for (int n = 0; plein(u, v, w, h); n++, u += sens[d].dx, v += sens[d].dy) {
                            if (fait[v][u] || pt[v][u] != couche) continue;
                            if (++neufs > mieux) { mieux = neufs; mx = x; my = y; mn = n; ms = d; }
                        }
                    }
            if (!mieux) break;
            for (int n = 0; n <= mn; n++) if (pt[my + n * sens[ms].dy][mx + n * sens[ms].dx] == couche) fait[my + n * sens[ms].dy][mx + n * sens[ms].dx] = true;
            fprintf(o, "        FCB %d,%d,%d,$%X\n", mx, my, mn, (unsigned)sens[ms].cmd);
        }
        }
        if (!points) { fputs("        FCB $FF\n", o); continue; }
        fprintf(o, "%s_p\n", nom + 1);
        for (int y = 0; y < h; y++) {
            uint32_t v = 0;
            for (int x = 0; x < w; x++) if (pt[y][x] != '.') v |= 0x800000u >> x;
            fprintf(o, "        FCB $%02X,$%02X,$%02X\n", (unsigned)(v >> 16), (unsigned)(v >> 8 & 255), (unsigned)(v & 255));
        }
    }
    fclose(f);
    return fclose(o) ? 1 : 0;
}
