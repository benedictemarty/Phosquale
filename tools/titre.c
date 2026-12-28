/* SPDX-License-Identifier: EUPL-1.2 */
/* titre SORTIE.inc : illustration de l'écran titre d'Invader, décrite par des formes, rangée en traits horizontaux.
 * Étiquettes logo et decor. Couche : couleur REG1, y du haut, puis par ligne en descendant : nombre de traits, (x, longueur - 1)... ; $FF finit
 * la couche, un second $FF l'image. t compte les lignes depuis le haut de l'écran. */
#include <math.h>
#include <stdbool.h>
#include <stdio.h>

enum { BLANC = 0x40, JAUNE, ROSE, ROUGE, CYAN, VERT, BLEU, NOIR, GRIS, OCRE };
typedef bool forme(double x, double t);
static FILE *f;
static int octets;

static void couche(int couleur, int t0, int t1, forme *dans)
{
    fprintf(f, "        FCB %d,%d\n", couleur, 255 - t0);
    octets += 3;
    for (int t = t0; t < t1; t++) {
        int d[32], l[32], n = 0;
        for (int x = 0, avant = 0; x <= 256; x++) {
            int v = x < 256 && dans(x + 0.5, t + 0.5);
            if (v && !avant && n < 32) d[n] = x;
            if (!v && avant && n < 32) { l[n] = x - 1 - d[n]; n++; }
            avant = v;
        }
        fprintf(f, "        FCB %d", n);
        for (int i = 0; i < n; i++) fprintf(f, ",%d,%d", d[i], l[i]);
        fputc('\n', f);
        octets += 1 + 2 * n;
    }
    fputs("        FCB $FF\n", f);
}

static bool poly(const double (*p)[2], int n, double x, double t)
{
    bool in = false;
    for (int i = 0, j = n - 1; i < n; j = i++)
        if ((p[i][1] > t) != (p[j][1] > t) && x < (p[j][0] - p[i][0]) * (t - p[i][1]) / (p[j][1] - p[i][1]) + p[i][0]) in = !in;
    return in;
}
#define P(x, t, ...) poly((const double[][2]){__VA_ARGS__}, (int)(sizeof((const double[][2]){__VA_ARGS__}) / sizeof(double[2])), x, t)
static bool ovale(double x, double t, double cx, double ct, double rx, double rt) { x = (x - cx) / rx; t = (t - ct) / rt; return x * x + t * t < 1; }

/* ---------- logo : lettres de 30 x 48 ---------- */
static bool lettre(char c, double x, double t)
{
    switch (c) {
    case 'I': return x > 0 && x < 10;
    case 'N': return P(x, t, {0, 48}, {0, 0}, {9, 0}, {21, 27}, {21, 0}, {30, 0}, {30, 48}, {21, 48}, {9, 21}, {9, 48});
    case 'V': return P(x, t, {0, 0}, {10, 0}, {15.5, 31}, {21, 0}, {31, 0}, {21, 48}, {10, 48});
    case 'A': return P(x, t, {0, 48}, {10, 0}, {21, 0}, {31, 48}, {21, 48}, {19.5, 39}, {11.5, 39}, {10, 48}) && !P(x, t, {15.5, 11}, {18.5, 31}, {12.5, 31});
    case 'D': return P(x, t, {0, 0}, {20, 0}, {30, 10}, {30, 38}, {20, 48}, {0, 48}) && !P(x, t, {9, 9}, {17, 9}, {21, 13}, {21, 35}, {17, 39}, {9, 39});
    case 'E': return P(x, t, {0, 0}, {27, 0}, {25, 9}, {9, 9}, {9, 19}, {22, 19}, {20, 28}, {9, 28}, {9, 39}, {27, 39}, {25, 48}, {0, 48});
    case 'R': return P(x, t, {0, 0}, {21, 0}, {29, 8}, {29, 22}, {23, 28}, {30, 48}, {20, 48}, {14, 29}, {9, 29}, {9, 48}, {0, 48}) && !P(x, t, {9, 9}, {17, 9}, {20, 12}, {20, 18}, {17, 21}, {9, 21});
    }
    return false;
}
static bool logo(double x, double t)
{
    static const char mot[] = "INVADER";
    double x0 = 19;
    for (int i = 0; mot[i]; i++) {
        if (lettre(mot[i], x - x0, t - 14)) return true;
        x0 += mot[i] == 'I' ? 14 : mot[i] == 'V' ? 31 : mot[i] == 'A' ? 35 : 34;
    }
    return false;
}

/* ---------- décor ---------- */
static bool terre(double x, double t) { return ovale(x, t, 128, 498, 302, 302); }
static bool mer(double x, double t) { return ovale(x, t, 128, 498, 299, 299); }
static bool continent(double x, double t)
{
    double b = 4 * sin(t * 0.45) + 1.5 * sin(t * 1.1 + 1);
    return ovale(x, t, 128, 498, 440, 296) && mer(x, t) &&
        (ovale(x + b, t, 44, 224, 34, 9) || ovale(x - b, t, 62, 215, 22, 6) || ovale(x - b, t, 212, 223, 34, 10) || ovale(x + b, t, 196, 212, 16, 5) || ovale(x + b, t, 236, 238, 14, 8) || ovale(x - b, t, 14, 241, 13, 7));
}
static bool rayon(double x, double t) { return ((int)t & 1) && fabs(x - 128) < 13 + (t - 122) * 0.33; }
static bool coeur(double x, double t) { return ((int)t & 3) == 1 && fabs(x - 128) < 5 + (t - 122) * 0.12; }
static bool dome(double x, double t) { return t < 101 && ovale(x, t, 128, 101, 22, 19); }
static bool reflet(double x, double t) { return ovale(x, t, 119, 91, 5, 4); }
static bool pilote(double x, double t) { return t < 101 && (ovale(x, t, 130, 94, 6, 5) || ovale(x, t, 130, 103, 9, 6)); }
static bool ventre(double x, double t) { return ovale(x, t, 128, 115, 26, 9); }
static bool corps(double x, double t) { return ovale(x, t, 128, 107, 54, 10); }
static bool bord(double x, double t) { return t < 104 && ovale(x, t, 128, 107, 51, 8) && !ovale(x, t, 128, 109, 51, 8); }
static bool feux(double x, double t, int r) { for (int i = r; i < 7; i += 2) if (ovale(x, t, 128 + (i - 3) * 14, 108 + (i == 3 ? 1 : 0), 3.2, 3)) return true; return false; }
static bool feux0(double x, double t) { return feux(x, t, 0); }
static bool feux1(double x, double t) { return feux(x, t, 1); }
static bool ailes(double x, double t) { return P(x, t, {24, 184}, {24, 164}, {27, 164}, {27, 174}, {42, 162}, {54, 162}, {69, 174}, {69, 164}, {72, 164}, {72, 184}, {56, 180}, {40, 180}); }
static bool fuseau(double x, double t) { return P(x, t, {48, 140}, {52, 152}, {54, 180}, {42, 180}, {44, 152}); }
static bool verriere(double x, double t) { return ovale(x, t, 48, 160, 2.6, 6); }
static bool flamme(double x, double t) { return P(x, t, {43, 181}, {53, 181}, {48, 195}); }
static bool flamme2(double x, double t) { return P(x, t, {45, 181}, {51, 181}, {48, 189}); }
static bool lasers(double x, double t) { return (fabs(x - 25.5) < 1 || fabs(x - 70.5) < 1) && ((t > 122 && t < 136) || (t > 146 && t < 160)); }
static bool etoile(double x, double t, double r)
{
    double dx = x - 210, dt = t - 162, a = atan2(dt, dx), d = sqrt(dx * dx + dt * dt), k = fabs(fmod(a + 7, 0.6981) / 0.34907 - 1);
    return d < r * (0.45 + 0.55 * k * (1 + 0.25 * sin(3 * a)));
}
static bool boum3(double x, double t) { return etoile(x, t, 25); }
static bool boum2(double x, double t) { return etoile(x, t, 17); }
static bool boum1(double x, double t) { return etoile(x, t, 9); }

int main(int argc, char **argv)
{
    if (argc != 2 || !(f = fopen(argv[1], "w"))) { fputs("titre SORTIE.inc\n", stderr); return 2; }
    fputs("logo\n", f);
    couche(BLANC, 14, 24, logo); couche(CYAN, 24, 40, logo); couche(BLANC, 40, 42, logo); couche(BLEU, 42, 62, logo);
    fputs("        FCB $FF\ndecor\n", f);
    couche(CYAN, 196, 230, terre); couche(BLEU, 199, 256, mer); couche(VERT, 200, 250, continent);
    couche(OCRE, 122, 214, rayon); couche(JAUNE, 122, 212, coeur);
    couche(OCRE, 106, 124, ventre); couche(CYAN, 82, 101, dome); couche(VERT, 89, 101, pilote); couche(BLANC, 87, 95, reflet);
    couche(GRIS, 97, 117, corps); couche(BLANC, 99, 104, bord); couche(ROUGE, 105, 112, feux0); couche(JAUNE, 105, 112, feux1);
    couche(ROUGE, 181, 195, flamme); couche(JAUNE, 181, 189, flamme2); couche(VERT, 162, 184, ailes); couche(BLANC, 140, 180, fuseau); couche(BLEU, 154, 166, verriere); couche(CYAN, 122, 160, lasers);
    couche(ROUGE, 137, 187, boum3); couche(JAUNE, 145, 179, boum2); couche(BLANC, 153, 171, boum1);
    fputs("        FCB $FF\n", f);
    printf("%s : %d octets\n", argv[1], octets + 2);
    return fclose(f) != 0;
}
