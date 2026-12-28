/* SPDX-License-Identifier: EUPL-1.2 */
/* Exemples du manuel de développement, sur la machine entière : test_exemples DOSSIER. */
#include "check.h"
#include "squale.h"
#include <stdlib.h>
#include <string.h>

static squale_t *m;
static struct { char nom[32]; unsigned v; } s[512];
static int ns;
static const char *dossier;

static void images(int n) { while (n--) squale_frame(m); }
static int o(const char *n)
{
    for (int i = 0; i < ns; i++) if (!strcmp(s[i].nom, n)) return m->ram[s[i].v];
    printf("symbole absent : %s\n", n);
    exit(1);
}
static void met(const char *n, int v) { for (int i = 0; i < ns; i++) if (!strcmp(s[i].nom, n)) m->ram[s[i].v] = (uint8_t)v; }
static int point(int x, int y) { return m->gdp.seen[(255 - y) << 8 | x] & 15; }
static int points(int c) { int n = 0; for (int i = 0; i < 65536; i++) n += m->gdp.seen[i] == c; return n; }
static void demarre(const char *nom)
{
    char ch[300];
    snprintf(ch, sizeof ch, "%s/%s.sym", dossier, nom);
    FILE *f = fopen(ch, "r");
    if (!f) { printf("%s illisible\n", ch); exit(1); }
    for (ns = 0; ns < 512 && fscanf(f, "%31s %x", s[ns].nom, &s[ns].v) == 2; ns++) {}
    fclose(f);
    snprintf(ch, sizeof ch, "%s/%s.rom", dossier, nom);
    squale_reset(m);
    CHECK(squale_load_cart(m, ch));
    images(100);
}

int main(int argc, char **argv)
{
    if (argc != 2) return 2;
    dossier = argv[1];
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    squale_open_rom(m);

    demarre("bonjour");
    int fond = point(250, 5), encre = 0;
    for (int i = 0; i < 65536; i++) encre += m->gdp.seen[i] != fond;
    CHECK(encre > 200 && encre < 2000);
    key_set(m, 4, 4, true); images(5); key_set(m, 4, 4, false); images(60);
    CHECK(m->cpu.pc >= 0xF000);                                                  /* de retour au moniteur */

    demarre("traits");
    for (int c = 0; c < 7; c++) { CHECK_EQ(point(250, 40 * c), c); CHECK(points(c) >= 240); }

    demarre("bouge");
    CHECK_EQ(o("x"), 124); CHECK_EQ(points(1), 64);
    key_set(m, 6, 7, true); images(50); key_set(m, 6, 7, false); CHECK_EQ(o("x"), 174);
    key_set(m, 0, 7, true); images(300); key_set(m, 0, 7, false); CHECK_EQ(o("y"), 248);
    key_set(m, 5, 7, true); key_set(m, 7, 7, true); images(300); key_set(m, 5, 7, false); key_set(m, 7, 7, false); CHECK_EQ(o("x"), 0); CHECK_EQ(o("y"), 0);
    m->joy[0] = JOY_RIGHT | JOY_UP; squale_inputs(m); images(20); m->joy[0] = 0; squale_inputs(m); images(2);
    CHECK_EQ(o("x"), 20); CHECK_EQ(o("y"), 20); CHECK_EQ(points(1), 64); CHECK_EQ(point(20, 20), 1); CHECK_EQ(point(28, 20), 7);

    demarre("gamme");
    static const int gamme[8] = {418, 372, 332, 313, 279, 249, 221, 209};
    int avant = -1, rang = -1, justes = 0;
    for (int i = 0; i < 600; i++) {
        images(1);
        int p = m->ay.reg[0] | m->ay.reg[1] << 8;
        if (p == avant) continue;
        if (rang >= 0) { rang = (rang + 1) % 8; CHECK_EQ(p, gamme[rang]); justes++; }
        else for (int k = 0; k < 8; k++) if (p == gamme[k]) rang = k;
        avant = p;
    }
    CHECK(justes >= 16); CHECK_EQ(m->ay.reg[7] & 0x3F, 0x38);

    demarre("soucoupe");
    int x = o("x"); images(50); CHECK_EQ((o("x") - x + 248) % 248, 50);
    int trouves = points(4);
    CHECK_EQ(trouves, 32);
    images(500); CHECK_EQ(points(4), 32);                                        /* pas de trace, même après le bord */

    demarre("attrape");
    CHECK_EQ(o("vies"), 3); CHECK_EQ(o("score"), 0);
    int max = 0, places[256] = {0}, autres = 0;
    for (int i = 0; i < 20000 && o("score") < 30; i++) {                         /* un joueur qui suit l'étoile */
        int but = o("etoilex") - 4, p = o("panier");
        key_set(m, 5, 7, p > but + 3); key_set(m, 6, 7, p < but - 3);
        images(1);
        if (!places[o("etoilex")]++) autres++;
        if (o("vitesse") > max) max = o("vitesse");
    }
    CHECK_EQ(o("score"), 30); CHECK_EQ(max, 4); CHECK(autres > 10); CHECK_EQ(o("vies"), 3);
    key_set(m, 5, 7, false); key_set(m, 6, 7, false); met("panier", 0);
    for (int i = 0; i < 5000 && o("vies"); i++) { met("etoilex", 200); images(1); }
    images(60); CHECK_EQ(o("vies"), 0); CHECK(points(3) > 100);
    key_set(m, 4, 4, true); images(5); key_set(m, 4, 4, false); images(5); CHECK_EQ(o("vies"), 3); CHECK_EQ(o("score"), 0); CHECK_EQ(points(3), 0);

    demarre("modele");
    CHECK(points(4) > 100);
    squale_free(m);
    free(m);
    return done("exemples du manuel");
}
