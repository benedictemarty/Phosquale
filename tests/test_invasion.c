/* SPDX-License-Identifier: EUPL-1.2 */
/* Invasion, sur la machine entière : test_invasion CARTOUCHE SYMBOLES TITRE CREDITS. Un joueur automatique lit la mémoire du jeu et tient les flèches et l'espace.
 * Règles, vitesses, points, écran comparé à la mémoire, images manquées. */
#include "check.h"
#include "squale.h"
#include <stdlib.h>
#include <string.h>

enum { GAUCHE = 1, DROITE = 2, TIR = 4, ECHAP = 8, FOND = 7 };
static squale_t *m;
static struct { char nom[32]; unsigned v; } s[1024];
static int ns, manquees;

static unsigned S(const char *n)
{
    for (int i = 0; i < ns; i++) if (!strcmp(s[i].nom, n)) return s[i].v;
    printf("symbole absent : %s\n", n);
    exit(1);
}
static int o(const char *n) { return m->ram[S(n)]; }
static int o2(const char *n) { unsigned a = S(n); return m->ram[a] << 8 | m->ram[a + 1]; }
static void met(const char *n, int v) { m->ram[S(n)] = (uint8_t)v; }
static void met2(const char *n, int v) { unsigned a = S(n); m->ram[a] = (uint8_t)(v >> 8); m->ram[a + 1] = (uint8_t)v; }
static uint8_t *env(int i) { return m->ram + S("env") + 4 * i; }
static int point(int x, int y) { return m->gdp.vram[(255 - y) << 8 | x]; }

/* points verts du vaisseau, à l'écran ou en mémoire */
static int verts(const uint8_t *im) { int n = 0; for (int y = 28; y < 46; y++) for (int x = 16; x < 240; x++) n += im[(255 - y) << 8 | x] == 5; return n; }
/* points verts des petits vaisseaux, en bas à gauche */
static int petits(void) { int n = 0; for (int y = 2; y < 14; y++) for (int x = 28; x < 110; x++) n += point(x, y) == 5; return n; }
/* couleurs des quatre tableaux : sol, abris, envahisseurs */
static const int sols[4] = {8, 11, 12, 14}, murs[4] = {9, 12, 9, 13}, corps[4][4] = {{-1, 4, 1, 2}, {-1, 1, 5, 4}, {-1, 5, 4, 2}, {-1, 1, 2, 5}};
/* points manquants du trait du sol */
static int sol(void) { int n = 0; for (int x = 16; x < 240; x++) n += point(x, 15) != sols[o("manche") & 3]; return n; }

static void images(int n, int touches)
{
    key_set(m, 5, 7, touches & GAUCHE); key_set(m, 6, 7, touches & DROITE); key_set(m, 4, 4, touches & TIR); key_set(m, 2, 1, touches & ECHAP);
    while (n--) squale_frame(m);
}
static bool attend(void);
/* du titre à une manche prête ; appui long, le titre peut être en cours de dessin */
static void commence(void)
{
    images(30, 0); images(4, TIR); images(12, 0);
    for (int i = 0; i < 400 && (o("enjeu") != 1 || o("etat") || o("nenv") != 55 || o("jx") != 32 || o2("tictac") == 0); i++) images(1, 0);
    attend();                                               /* la mise en place peut être en cours */
}
static void demarre(const char *cart)
{
    squale_reset(m);
    CHECK(squale_load_cart(m, cart));
    images(150, 0);
}
static void demarre_partie(void) { m->ram[S("ennemi")] = 0x39; commence(); }
/* un appui sur une touche, par son caractère */
static void tape(const char *t)
{
    int r, b;
    bool maj;
    for (; *t; t++) { CHECK(key_lookup(*t, &r, &b, &maj)); key_set(m, r, b, true); for (int i = 0; i < 4; i++) squale_frame(m); key_set(m, r, b, false); images(12, 0); }
}
static void manette(int v, int n) { m->joy[0] = (uint8_t)v; squale_inputs(m); images(n, 0); m->joy[0] = 0; squale_inputs(m); images(6, 0); }
/* fin de partie avec ce score, jusqu'à la saisie du nom ou au titre */
static void finit(int score)
{
    demarre_partie();
    met2("score", score); met("etat", 2); images(260, 0);
}
static bool rang(int i, int score, const char *nom)
{
    const uint8_t *p = m->ram + S("tabsc") + 10 * i;
    return (p[0] << 8 | p[1]) == score && !memcmp(p + 2, nom, 8);
}
static int differe(char im[256][300], int haut, int bas, int gauche)
{
    int faux = 0;
    for (int y = haut; y < bas; y++) for (int x = gauche; x < 256; x++) { int c = im[y][x] <= '9' ? im[y][x] - '0' : im[y][x] - 'A' + 10; faux += point(x, 255 - y) != c; }
    return faux;
}
/* le dessin NOM de dessins.txt est à l'écran en x, y ; « # » vaut c ; rend le nombre de points faux */
static int faux_dessin(const char *nom, int x, int y, int c)
{
    char l[200], n[40];
    int w = 0, h = 0, faux = 0;
    FILE *f = fopen("jeux/invasion/dessins.txt", "r");
    if (!f) return 999;
    while (fgets(l, sizeof l, f)) if (sscanf(l, "%39s %d %d", n, &w, &h) == 3 && !strcmp(n, nom)) break;
    if (strcmp(n, nom)) { fclose(f); return 999; }
    for (int j = h - 1; j >= 0 && fgets(l, sizeof l, f); j--)
        for (int i = 0; i < w; i++) faux += point(x + i, y + j) != (l[i] == '.' ? FOND : l[i] == '#' ? c : l[i] - '0');
    fclose(f);
    return faux;
}
static bool lit_image(const char *nom, char im[256][300])
{
    FILE *f = fopen(nom, "r");
    bool bon = f != NULL;
    for (int y = 0; bon && y < 256; y++) bon = fgets(im[y], 300, f) != NULL;
    if (f) fclose(f);
    if (!bon) printf("image illisible : %s\n", nom);
    return bon;
}
/* différences entre l'écran et une image de 256 ou 128 points de côté, dans un rectangle, y vers le bas */
static int differe_image(const char *nom, int x0, int y0, int x1, int y1)
{
    static char im[256][300];
    char ch[64];
    int faux = 0;
    snprintf(ch, sizeof ch, "jeux/invasion/%s.txt", nom);
    FILE *f = fopen(ch, "r");
    if (!f) return 99999;
    int n = 0;
    while (n < 256 && fgets(im[n], 300, f)) n++;
    fclose(f);
    int d = 256 / (n ? n : 1);
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { int c = im[y / d][x / d] <= '9' ? im[y / d][x / d] - '0' : im[y / d][x / d] - 'A' + 10; faux += point(x, 255 - y) != c; }
    return faux;
}
/* plus de tirs ennemis : RTS au début de leur routine, le jeu est en RAM ; à demander avant de commencer */
static void sans_tirs(void) { m->ram[S("ennemi")] = 0x39; }

/* les points des abris en mémoire sont à l'écran, et rien d'autre de leur couleur */
static int abris(void)
{
    int faux = 0;
    for (int i = 0; i < 4; i++)
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 22; x++) {
                bool plein = m->ram[S("abris") + 48u * (unsigned)i + 3u * (unsigned)y + (unsigned)x / 8] & (0x80 >> (x & 7));
                faux += plein != (point(48 + 45 * i + x, 48 + y) == murs[o("manche") & 3]);
            }
    return faux;
}
/* aucun point de couleur d'envahisseur hors des cases des vivants */
static int traces(void)
{
    const int *couleur = corps[o("manche") & 3];
    int faux = 0;
    static uint8_t vu[256][256];
    memset(vu, 0, sizeof vu);
    for (int i = 0; i < 55; i++) {
        uint8_t *e = env(i);
        if (!*e) continue;
        int n = 0;
        for (int y = 0; y < 8; y++) for (int x = 0; x < 12; x++) { vu[e[2] + y][e[1] + x] = 1; n += point(e[1] + x, e[2] + y) == couleur[*e]; }
        faux += n < 20;
    }
    for (int y = 40; y < 200; y++) for (int x = 16; x < 240; x++) { int p = point(x, y); faux += !vu[y][x] && (p == 4 || p == 2 || p == 5 || (p == 1 && !o("eclat_t"))); }
    return faux;
}

/* avance jusqu'à ce que le jeu attende l'image suivante, tracés finis */
static bool attend(void)
{
    for (int i = 0; i < 200000; i++) {
        if (m->cpu.pc >= S("trame") && m->cpu.pc < S("trame") + 6 && ef_ready(&m->gdp)) return !o("etat");
        squale_step(m);
    }
    return false;
}

static int joueur(void)
{
    static bool lache;
    int jx = o("jx"), but = -1, t = 0, haut = 999;
    const uint8_t *tirs = m->ram + S("tirs");
    for (int i = 0; i < 3; i++) {                             /* éviter le tir le plus bas */
        const uint8_t *e = tirs + 5 * i;
        if (*e && e[2] < 90 && e[2] > 28 && e[2] < haut && e[1] + 1 >= jx - 3 && e[1] + 1 <= jx + 18) { haut = e[2]; t = e[1] + 1 < jx + 8 ? DROITE : GAUCHE; }
    }
    if (t == DROITE && jx > 195) t = GAUCHE;
    if (t == GAUCHE && jx < 38) t = DROITE;
    if (!t) {
        int prox = 999;
        for (int i = 0; i < 55; i++) {
            uint8_t *e = env(i);
            if (!*e) continue;
            int pas = (e[2] - 40) / 4, d = (int8_t)m->ram[S("dx")];
            int vise = e[1] + 6 + d * pas / (o("nenv") ? o("nenv") : 1) - 7, ecart = abs(vise - jx) + e[2] / 4;
            if (ecart < prox) { prox = ecart; but = vise; }
        }
        if (but >= 0) t = but > jx + 1 ? DROITE : but < jx - 1 ? GAUCHE : 0;
        if (but >= 0 && abs(but - jx) <= 4 && !o("tir") && lache) t |= TIR;
    }
    lache = !(t & TIR);
    return t;
}

/* attend une partie prête à jouer */
static void prete(void) { for (int i = 0; i < 700 && (o("enjeu") != 1 || o("etat") || o("mort")); i++) images(1, 0); images(3, 0); CHECK(attend()); CHECK_EQ(o("enjeu"), 1); }
/* à deux : une vie perdue, puis le tour suivant */
static void meurt(void) { met("mort", 3); for (int i = 0; i < 30 && o("enjeu") != 2; i++) images(1, 0); prete(); }
static void a_deux(const char *cart)
{
    static uint8_t e1[220], a1[192];
    demarre(cart); sans_tirs(); tape("2"); prete();
    CHECK_EQ(o("joueurs"), 1); CHECK_EQ(o("qui"), 0); CHECK_EQ(o("nenv"), 55); CHECK_EQ(o("vies"), 3);
    /* le premier : 120 points, des morts, un abri troué, la deuxième manche */
    met("etat", 1); images(100, 0); prete(); CHECK_EQ(o("manche"), 1); CHECK_EQ(o("qui"), 0);
    met2("score", 0x120); met2("record", 0x1000);
    for (int i = 0; i < 9; i++) env(i * 5)[0] = 0;
    met("nenv", 46);
    for (int i = 0; i < 40; i++) m->ram[S("abris") + (unsigned)i * 3] &= 0x5A;
    met("mort", 3); images(1, 0);
    memcpy(e1, env(0), 220); memcpy(a1, m->ram + S("abris"), 192);
    int cur = o2("cur"), dx = o("dx"), jeton = o("ntirs");
    for (int i = 0; i < 30 && o("enjeu") != 2; i++) images(1, 0);
    prete();
    /* le second commence la sienne, avec sa manette ou celle du premier */
    CHECK_EQ(o("qui"), 1); CHECK_EQ(o("vies"), 3); CHECK_EQ(o2("score"), 0); CHECK_EQ(o("nenv"), 55); CHECK_EQ(o("manche"), 0);
    CHECK_EQ(abris(), 0); CHECK_EQ(traces(), 0); CHECK_EQ(sol(), 0);
    m->joy[1] = JOY_RIGHT; squale_inputs(m); images(50, 0); m->joy[1] = 0; squale_inputs(m); CHECK(o("jx") > 80);
    met2("score", 0x340);
    /* le premier retrouve tout, à l'écran aussi */
    met("mort", 3); for (int i = 0; i < 30 && o("enjeu") != 2; i++) images(1, 0);
    CHECK_EQ(o("qui"), 0); CHECK(!memcmp(e1, env(0), 220)); CHECK(!memcmp(a1, m->ram + S("abris"), 192));
    CHECK_EQ(o2("cur"), cur); CHECK_EQ(o("dx"), dx); CHECK_EQ(o("ntirs"), jeton);
    prete();
    CHECK_EQ(o("vies"), 2); CHECK_EQ(o2("score"), 0x120); CHECK_EQ(o("nenv"), 46); CHECK_EQ(o("manche"), 1);
    CHECK_EQ(abris(), 0); CHECK_EQ(traces(), 0); CHECK_EQ(sol(), 0);
    m->joy[1] = JOY_RIGHT; squale_inputs(m); images(50, 0); m->joy[1] = 0; squale_inputs(m); CHECK_EQ(o("jx"), 32);
    /* mort en abattant le dernier : manche suivante à son retour */
    CHECK(attend());
    for (int i = 0; i < 55; i++) env(i)[0] = 0;
    met("nenv", 0); meurt(); CHECK_EQ(o("qui"), 1); CHECK_EQ(o2("score"), 0x340); CHECK_EQ(o("vies"), 2);
    meurt(); CHECK_EQ(o("qui"), 0); CHECK_EQ(o("vies"), 1); CHECK_EQ(o("manche"), 2); CHECK_EQ(o("nenv"), 55);
    /* le premier finit ; le second continue seul, puis ses envahisseurs arrivent en bas */
    met2("score", 0x5000); met("mort", 3); for (int i = 0; i < 300 && o("enjeu") != 2; i++) images(1, 0);
    prete(); CHECK_EQ(o("qui"), 1); CHECK_EQ(o("vies"), 1);
    met("vies", 2); meurt(); CHECK_EQ(o("qui"), 1); CHECK_EQ(o("vies"), 1); CHECK_EQ(o2("score"), 0x340);
    met2("score", 0x6000); met("vies", 3); met("etat", 2); images(300, 0);
    /* les deux pseudos, l'un après l'autre */
    CHECK_EQ(o("enjeu"), 0); tape("un\r"); images(60, 0); tape("deux\r"); images(60, 0);
    int n = 0, p = 0;
    for (int i = 0; i < 5; i++) { n += rang(i, 0x5000, i ? "UN      " : "DEUX    ") || rang(i, 0x5000, i ? "DEUX    " : "UN      "); p += rang(i, 0x6000, "UN      ") || rang(i, 0x6000, "DEUX    "); }
    CHECK_EQ(n, 1); CHECK_EQ(p, 1);
    /* ensuite, une partie seule reste seule */
    images(200, 0); commence(); CHECK_EQ(o("joueurs"), 0); CHECK_EQ(o("vies"), 3); met("mort", 3); images(20, 0); CHECK_EQ(o("enjeu"), 1); CHECK_EQ(o("vies"), 2);
    /* la touche 1 : seul ; 1 et 2 ne se choisissent pas pour jouer */
    demarre(cart); tape("1"); prete(); CHECK_EQ(o("joueurs"), 0); CHECK_EQ(o("vies"), 3);
    demarre(cart); tape("r"); tape("3"); tape("1"); tape("2"); tape("x"); CHECK_EQ(m->ram[S("kcode") + 2], 4 * 8 + 2);
    /* une partie entière à deux, par le joueur automatique */
    int tours = 0, avant = 0, faux = 0, vues = 0;
    demarre(cart); tape("2"); prete();
    for (int i = 0; i < 60000 && o("enjeu"); i++) {
        images(1, o("enjeu") == 1 ? joueur() : 0);
        if (o("qui") != avant) { tours++; avant = o("qui"); }
        if (i % 25 == 0 && o("enjeu") == 1 && !o("etat") && !o("mort") && o("nenv") && attend() && o("enjeu") == 1) { vues++; faux += abris() + traces() + sol(); }
    }
    printf("  à deux : %d changements de joueur, %d contrôles de l'écran\n", tours, vues);
    CHECK(tours >= 5); CHECK_EQ(o("enjeu"), 0); CHECK(vues > 100); CHECK_EQ(faux, 0);
}

int main(int argc, char **argv)
{
    if (argc != 5) return 2;
    FILE *f = fopen(argv[2], "r");
    if (!f) { printf("symboles illisibles\n"); return 1; }
    while (ns < 1024 && fscanf(f, "%31s %x", s[ns].nom, &s[ns].v) == 2) ns++;
    fclose(f);
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    squale_open_rom(m);
    demarre(argv[1]);

    /* titre : l'écran est l'image, point par point ; l'invite clignote ; l'illustration et les points alternent */
    static char image[256][300], credits[256][300];
    if (!lit_image(argv[3], image) || !lit_image(argv[4], credits)) return 1;
    int vues_titre = 0, allume = 0, eteint = 0, compares = 0;
    for (int i = 0; i < 1200; i++) {
        images(1, 0);
        vues_titre |= o("vue") ? 2 : 1;
        if (o("vue") || o2("duree") % 32 != 20) continue;
        int faux = differe(image, 0, 226, 0), blancs = 0;
        for (int y = 17; y < 25; y++) for (int x = 60; x < 200; x++) blancs += point(x, y) == 0;
        CHECK_EQ(faux, 0);
        compares++;
        if (blancs > 100) allume++; else if (!blancs) eteint++;
    }
    CHECK_EQ(vues_titre, 3); CHECK(compares > 10); CHECK(allume > 4 && eteint > 4);
    /* puis les scores, puis les crédits : le sol lunaire et la Terre sont ceux de l'image */
    for (int i = 0; i < 1500 && o("vue") != 2; i++) images(1, 0);
    CHECK_EQ(o("vue"), 2);
    for (int i = 0; i < 1500 && o("vue") != 3; i++) images(1, 0);
    for (int i = 0; i < 300 && (o("vue") != 3 || o2("duree") != 20); i++) images(1, 0);
    CHECK_EQ(o("vue"), 3); CHECK_EQ(differe(credits, 165, 256, 0), 0); CHECK_EQ(differe(credits, 0, 60, 201), 0);

    /* puis une démonstration : elle joue seule, marque des points, ne touche ni aux records ni aux scores, et revient au titre */
    CHECK_EQ(o("demo"), 0);
    int rec0 = o2("record"), pts = 0, tirs0 = 0, gau = 0, dro = 0;
    for (int i = 0; i < 800 && !o("demo"); i++) images(1, 0);
    CHECK_EQ(o("demo"), 1);
    int dem = 0, pret = 0, avx = o("jx"), entier = 0, moins = 9999, coupes = 0, troue = 0;
    for (; dem < 4000 && o("enjeu"); dem++) {
        images(1, 0);
        if (o2("score") > pts) pts = o2("score");
        pret = o("enjeu") == 1 ? pret + 1 : 0;
        if (!o("mort") && pret > 30 && pret < 400) {                              /* le vaisseau reste entier à l'écran */
            int v = verts(m->gdp.seen);
            if (v > entier) entier = v;
            if (v < moins) moins = v;
            coupes += verts(m->gdp.vram) < v;
        }
        if (pret > 30 && !o("etat")) troue += sol();
        if (o("ntirs") > tirs0) tirs0 = o("ntirs");
        gau += o("jx") < avx; dro += o("jx") > avx; avx = o("jx");
    }
    printf("  démonstration : %d images, %04X points, %d tirs\n", dem, (unsigned)pts, tirs0);
    printf("  vaisseau : %d à %d points à l'écran, %d images le trouvent en cours de dessin en mémoire\n", moins, entier, coupes);
    CHECK_EQ(entier, 44); CHECK_EQ(moins, entier); CHECK_EQ(troue, 0);
    CHECK(dem > 1000 && dem < 2700); CHECK(pts >= 0x150); CHECK(tirs0 > 15); CHECK(gau > 100 && dro > 100);
    CHECK_EQ(o2("record"), rec0); CHECK_EQ(o("vue"), 0);
    for (int k = 0; k < 2; k++) {                                                /* une touche l'arrête ; le tir lance une vraie partie */
        demarre(argv[1]);
        for (int i = 0; i < 4000 && !o("demo"); i++) images(1, 0);
        images(200, 0); CHECK_EQ(o("enjeu"), 1); CHECK_EQ(o("demo"), 1);
        if (k) { images(4, TIR); images(150, 0); CHECK_EQ(o("enjeu"), 1); CHECK_EQ(o("demo"), 0); CHECK_EQ(o2("score"), 0); }
        else { tape("m"); images(60, 0); CHECK_EQ(o("enjeu"), 0); }
    }

    /* C montre les crédits */
    demarre(argv[1]); tape("c");
    for (int i = 0; i < 300 && o2("duree") != 20; i++) images(1, 0);
    CHECK_EQ(o("vue"), 3); CHECK_EQ(differe(credits, 165, 256, 0), 0);

    /* volume : flèches bas et haut, au titre et en jeu, jusqu'au silence ; le niveau s'affiche puis s'efface */
    demarre(argv[1]); images(100, 0); CHECK_EQ(o("atten"), 0);
    key_set(m, 7, 7, true); images(6, 0); CHECK_EQ(o("atten"), 2);
    images(120, 0); key_set(m, 7, 7, false); CHECK_EQ(o("atten"), 16);
    CHECK_EQ(m->ay.reg[8] | m->ay.reg[9] | m->ay.reg[10], 0);
    int gris = 0;
    for (int y = 4; y < 12; y++) for (int x = 188; x < 236; x++) gris += point(x, y) == 8;
    CHECK(gris > 30); images(80, 0); gris = 0;
    for (int y = 4; y < 12; y++) for (int x = 188; x < 236; x++) gris += point(x, y) == 8;
    CHECK_EQ(gris, 0);
    sans_tirs(); commence();
    int fort = 0;
    for (int i = 0; i < 120; i++) { images(1, 0); fort |= m->ay.reg[8] | m->ay.reg[9] | m->ay.reg[10]; }
    CHECK_EQ(fort, 0);
    key_set(m, 0, 7, true); images(150, 0); key_set(m, 0, 7, false); CHECK_EQ(o("atten"), 0);
    for (int i = 0; i < 120; i++) { images(1, 0); fort |= m->ay.reg[8] | m->ay.reg[9] | m->ay.reg[10]; }
    CHECK(fort > 0); CHECK(attend()); CHECK_EQ(traces(), 0);
    /* choisie pour tirer, la flèche haut ne règle plus le son */
    demarre(argv[1]); tape("r3"); key_set(m, 0, 7, true); images(4, 0); key_set(m, 0, 7, false); images(12, 0);
    CHECK_EQ(m->ram[S("kcode") + 2], 7); CHECK_EQ(o("vmas"), 0x80); CHECK_EQ(o("atten"), 0);

    /* réglages : tir sur X, gauche et droite échangées, manette coupée */
    demarre(argv[1]);
    CHECK_EQ(o("manette"), 1);
    tape("r"); tape("3x"); CHECK_EQ(m->ram[S("kcode") + 2], 4 * 8 + 2);
    tape("1"); images(4, DROITE); images(12, 0);
    CHECK_EQ(m->ram[S("kcode")], 6 * 8 + 7); CHECK_EQ(m->ram[S("kcode") + 1], 5 * 8 + 7);
    tape("2r"); tape("\033"); CHECK_EQ(m->ram[S("kcode") + 1], 5 * 8 + 7);      /* R est réservée ; Échap annule */
    tape("4"); CHECK_EQ(o("manette"), 0);
    tape("\r"); images(200, 0);
    images(6, TIR); images(60, 0); CHECK_EQ(o("nenv"), 0);                       /* l'espace ne tire plus */
    manette(JOY_FIRE, 6); images(60, 0); CHECK_EQ(o("nenv"), 0);
    sans_tirs(); tape("x"); images(150, 0); CHECK_EQ(o("nenv"), 55);
    images(60, GAUCHE); CHECK(o("jx") > 80); images(200, DROITE); CHECK_EQ(o("jx"), 32);
    manette(JOY_RIGHT, 60); CHECK_EQ(o("jx"), 32);
    int nt = o("ntirs"); tape("x"); CHECK_EQ(o("ntirs"), nt + 1);
    images(4, ECHAP); images(200, 0); tape("r4"); CHECK_EQ(o("manette"), 1); tape("\r"); images(200, 0);
    manette(JOY_FIRE, 6); images(150, 0); manette(JOY_RIGHT, 60); CHECK(o("jx") > 80);

    /* meilleurs scores : pseudo au clavier, avec correction ; place dans le tableau */
    demarre(argv[1]); CHECK_EQ(o2("record"), 0x1000);
    finit(0x700); CHECK_EQ(o("rang_n"), 2);
    tape("bob\bn");
    int mini = 9999, maxi = 0;                               /* la ligne ne clignote pas */
    for (int i = 0; i < 50; i++) { images(1, 0); int n = 0; for (int x = 80; x < 130; x++) for (int y = 116; y < 124; y++) n += point(x, y) == 1; if (n < mini) mini = n; if (n > maxi) maxi = n; }
    CHECK(mini > 30); CHECK_EQ(mini, maxi);
    tape("\r"); images(60, 0);
    CHECK(rang(0, 0x1000, "CYCLOPE ")); CHECK(rang(1, 0x800, "ROBOT   ")); CHECK(rang(2, 0x700, "BON     ")); CHECK(rang(3, 0x600, "DRONE   ")); CHECK(rang(4, 0x400, "PILOTE  "));
    images(200, 0); finit(0x400); images(60, 0); CHECK(rang(4, 0x400, "PILOTE  "));                /* à égalité avec le dernier : n'entre pas */
    images(200, 0); finit(0x2000); CHECK_EQ(o("rang_n"), 0);
    tape("abcdefghij\r"); images(60, 0); CHECK(rang(0, 0x2000, "ABCDEFGH")); CHECK(rang(1, 0x1000, "CYCLOPE "));
    /* à la manette : haut, haut, tir ; bas, tir ; tir seul termine */
    images(200, 0); finit(0x900);
    manette(JOY_UP, 4); manette(JOY_UP, 4); manette(JOY_FIRE, 4); manette(JOY_DOWN, 4); manette(JOY_FIRE, 4); manette(JOY_FIRE, 4);
    images(60, 0); CHECK(rang(2, 0x900, "BZ      "));
    images(200, 0); finit(0x5000); tape("\r"); images(60, 0); CHECK(rang(0, 0x5000, "ANONYME ")); CHECK(rang(4, 0x800, "ROBOT   "));

    /* musique du titre : hauteurs de la basse à 1 % près, rythme tenu même pendant le dessin, silence en commençant */
    static const double basse[16] = {73.42, 73.42, 146.83, 73.42, 73.42, 146.83, 73.42, 110, 73.42, 73.42, 146.83, 73.42, 73.42, 146.83, 73.42, 110};
    demarre(argv[1]);
    int notes = 0, avant = 0, debut = 0, dernier = 0, decalage = -1, justes = 0;
    double jouees[200];
    for (int i = 0; i < 1800; i++) {
        images(1, 0);
        int v = m->ay.reg[8];
        if (v > avant && notes < 200) { if (!notes) debut = i; dernier = i; jouees[notes++] = 109375.0 / (m->ay.reg[0] | m->ay.reg[1] << 8); }
        avant = v;
        CHECK(m->ay.reg[8] < 16 && m->ay.reg[9] < 16 && m->ay.reg[10] < 16);
    }
    CHECK(notes > 120);
    for (int d = 0; d + 16 <= notes && decalage < 0; d++) {
        justes = 0;
        for (int k = 0; k < 16; k++) justes += jouees[d + k] > basse[k] * 0.99 && jouees[d + k] < basse[k] * 1.01;
        if (justes == 16) decalage = d;
    }
    CHECK(decalage >= 0);
    double intervalle = (double)(dernier - debut) / (notes - 1);
    CHECK(intervalle > 13.9 && intervalle < 14.4);
    images(30, 0); images(4, TIR); images(6, 0);
    CHECK_EQ(m->ay.reg[9] | m->ay.reg[10], 0);

    /* mise en place */
    demarre(argv[1]); sans_tirs(); commence();
    CHECK_EQ(o("nenv"), 55); CHECK_EQ(o("vies"), 3); CHECK_EQ(o2("score"), 0); CHECK_EQ(o("jx"), 32);
    CHECK_EQ(env(0)[0], 1); CHECK_EQ(env(54)[0], 3); CHECK_EQ(env(44)[2] - env(0)[2], 64); CHECK_EQ(abris(), 0);

    /* dessins en deux couleurs */
    CHECK(attend()); CHECK_EQ(faux_dessin("vaisseau", o("jx"), 32, 5), 0);
    static const char *const sorte[4] = {"", "drone", "robot", "cyclope"};
    static const int teinte[4] = {0, 4, 1, 2};
    for (int i = 0; i < 55; i++) { char d[20]; uint8_t *e = env(i); int bons = 0; for (int p = 1; p < 3; p++) { snprintf(d, sizeof d, "%s%d", sorte[e[0]], p); bons += !faux_dessin(d, e[1], e[2], teinte[e[0]]); } CHECK_EQ(bons, 1); }

    images(1, 0);

    /* 60 pas par seconde pour 50 images ; un envahisseur par pas ; le vaisseau avance d'un point par pas */
    int t0 = o2("tictac"), i0 = o2("images"), f0 = (int)m->frames, x0 = o("jx");
    images(100, DROITE);
    CHECK_EQ(o2("tictac") - t0, 120); CHECK_EQ(o2("images") - i0, (int)m->frames - f0); CHECK(abs(o("jx") - x0 - 120) <= 2);
    images(200, DROITE); CHECK_EQ(o("jx"), 201);
    images(300, GAUCHE); CHECK_EQ(o("jx"), 32);

    /* un tir à la fois, un appui par tir, quatre points par pas */
    demarre(argv[1]); sans_tirs(); commence();
    images(2, TIR); CHECK_EQ(o("tir"), 1); CHECK_EQ(o("ntirs"), 1);
    attend();
    int y0 = o("tiry"); t0 = o2("tictac"); images(5, TIR);
    /* le missile se voit à la fin de chaque image, celle que montre la fenêtre */
    int vu = 0;
    for (int i = 0; i < 12; i++) { images(1, TIR); int n = 0; for (int y = -3; y < 8; y++) for (int x = -1; x < 2; x++) n += point(o("tirx") + x, o("tirv") + y) == 0; vu += n >= 8; }
    CHECK(vu >= 10);
    attend(); CHECK_EQ(o("tiry") - y0, 4 * (o2("tictac") - t0));
    images(100, TIR); CHECK_EQ(o("ntirs"), 1); images(3, 0); images(3, TIR); CHECK_EQ(o("ntirs"), 2);

    /* points de chaque sorte ; la flotte s'arrête pendant l'éclat */
    static const struct { int i, points; } prix[] = {{0, 0x10}, {11, 0x10}, {22, 0x20}, {33, 0x20}, {44, 0x30}};
    for (int k = 0; k < 5; k++) {
        demarre(argv[1]); sans_tirs(); commence();
        for (int i = 0; i < 55; i++) if (i != prix[k].i && i != 54 && i != 53) env(i)[0] = 0;
        met("nenv", 3);
        for (int i = 0; i < 60 && !o2("score"); i++) { met("tir", 1); met("tirx", env(prix[k].i)[1] + 6); met("tiry", env(prix[k].i)[2] - 6); met("tirv", env(prix[k].i)[2] - 6); images(1, 0); }
        CHECK_EQ(o2("score"), prix[k].points); CHECK_EQ(o("nenv"), 2); CHECK_EQ(env(prix[k].i)[0], 0);
        int x = env(54)[1]; images(8, 0); CHECK_EQ(env(54)[1], x); images(20, 0); CHECK(env(54)[1] != x);
    }

    /* rythme de la marche : pas entre deux notes */
    static const int rythme[][2] = {{55, 52}, {49, 46}, {13, 21}, {8, 16}, {2, 7}, {1, 5}};
    for (int k = 0; k < 6; k++) {
        demarre(argv[1]); sans_tirs(); commence();
        met("nenv", rythme[k][0]); met("marche_t", 1); int max = 0;
        for (int i = 0; i < 4; i++) { images(1, 0); if (o("marche_t") > max) max = o("marche_t"); }
        CHECK(max <= rythme[k][1] && max >= rythme[k][1] - 1);
    }

    /* demi-tour : huit points plus bas */
    demarre(argv[1]); sans_tirs(); commence();
    int bas = env(0)[2];
    for (int i = 0; i < 4000 && env(0)[2] == bas; i++) images(1, 0);
    CHECK_EQ(env(0)[2], bas - 8); CHECK_EQ((int8_t)o("dx"), -2);

    /* le dernier : trois points vers la droite, deux vers la gauche */
    demarre(argv[1]); sans_tirs(); commence();
    for (int i = 1; i < 55; i++) env(i)[0] = 0;
    met("nenv", 1); images(5, 0); CHECK_EQ((int8_t)o("dx"), 3);
    for (int i = 0; i < 200 && (int8_t)o("dx") > 0; i++) images(1, 0);
    CHECK_EQ((int8_t)o("dx"), -2);

    /* le dernier, quel qu'il soit, descend cran par cran, une seule fois par bord */
    for (int k = 0; k < 55; k += 3) {
        demarre(argv[1]); sans_tirs(); commence(); images(5 * k, 0);
        for (int i = 0; i < 55; i++) if (i != k) env(i)[0] = 0;
        met("nenv", 1);
        int y = env(k)[2], quand = -99, brusque = 0;
        for (int i = 0; i < 2000 && !o("etat"); i++) {
            images(1, 0);
            if (env(k)[2] == y) continue;
            brusque += y - env(k)[2] != 8 || i - quand < 40;
            y = env(k)[2]; quand = i;
        }
        CHECK_EQ(brusque, 0); CHECK_EQ(o("etat"), 2);
    }

    /* bonus : après 1536 pas ; 300 points au 23e tir */
    demarre(argv[1]); sans_tirs(); commence(); t0 = o2("tictac");
    CHECK(o2("bonus_t") <= 1536 && o2("bonus_t") > 1500);
    met2("bonus_t", 2); images(10, 0); CHECK_EQ(o("bonus"), 0); met("refy", 112); images(3, 0); CHECK_EQ(o("bonus"), 1);
    int phases = 0;                                          /* les lumières de la soucoupe défilent */
    for (int i = 0; i < 40; i++) { images(1, 0); if (!attend()) continue; int ph = -1; for (int k = 0; k < 4; k++) { char d[20]; snprintf(d, sizeof d, "soucoupe%d", k); if (!faux_dessin(d, o("bonusx"), 208, 3)) ph = k; } CHECK(ph >= 0); if (ph >= 0) phases |= 1 << ph; }
    CHECK_EQ(phases, 15);
    images(5, 0); met("ntirs", 23); met("tir", 1); met("tirx", o("bonusx") + 8); met("tiry", 200); met("tirv", 200);
    images(3, 0); CHECK(o("bonus") > 1); CHECK_EQ(o2("score"), 0x300);
    images(80, 0); CHECK_EQ(o("bonus"), 0);
    for (int x = 20; x < 236; x++) for (int y = 208; y < 216; y++) if (point(x, y) != FOND) { CHECK_EQ(x, -1); x = 300; break; }

    /* vie supplémentaire à 1500, une seule fois */
    demarre(argv[1]); sans_tirs(); commence(); met2("score", 0x1490);
    for (int k = 0; k < 2; k++) {
        for (int i = 0; i < 60 && env(k)[0]; i++) { met("tir", 1); met("tirx", env(k)[1] + 6); met("tiry", env(k)[2] - 6); met("tirv", env(k)[2] - 6); images(1, 0); }
        CHECK_EQ(o("vies"), 4); images(20, 0);
    }
    CHECK_EQ(o2("record"), o2("score"));

    demarre(argv[1]); commence();
    /* sans bouger : trois morts, fin, retour au titre ; le record reste */
    /* autant de petits vaisseaux que de vies, dernier compris */
    int fin = 0, un = petits() / 3, vues_vies = 0;
    CHECK(un > 10); CHECK_EQ(petits(), 3 * un);
    for (int i = 0; i < 40000 && !fin; i++) { images(1, 0); fin = o("etat") == 2; if (o("mort") == 0 && !fin && i % 20 == 0 && attend()) { CHECK_EQ(petits(), o("vies") * un); vues_vies |= 1 << o("vies"); } }
    CHECK_EQ(vues_vies, 14); CHECK_EQ(petits(), 0);
    CHECK(fin); int rec = o2("record"); images(300, 0); sans_tirs(); commence(); CHECK_EQ(o2("score"), 0); CHECK_EQ(o2("record"), rec); CHECK_EQ(o("vies"), 3);

    /* ils arrivent en bas : fini, même avec des vies */
    for (int i = 0; i < 55; i++) env(i)[2] = (uint8_t)(env(i)[2] - 80);
    fin = 0;
    for (int i = 0; i < 6000 && !fin; i++) { images(1, 0); fin = o("etat") == 2; }
    CHECK(fin); CHECK_EQ(o("vies"), 3); CHECK_EQ(env(0)[2], 32);

    /* en descendant, ils emportent les abris */
    demarre(argv[1]); sans_tirs(); commence();
    for (int i = 0; i < 55; i++) env(i)[2] = (uint8_t)(env(i)[2] - 56);
    int reste = 0, faux = 0;
    for (int i = 0; i < 900 && !o("etat"); i++) { images(1, 0); if (i % 10 == 0 && attend()) faux += abris(); }
    for (int i = 0; i < 192; i++) reste += m->ram[S("abris") + (unsigned)i] != 0;
    CHECK_EQ(faux, 0); CHECK(reste < 130);

    /* un tir qui naît au ras d'un reste d'abri le touche au lieu de l'effacer */
    demarre(argv[1]); commence();
    for (int i = 0; i < 55; i++) env(i)[2] = (uint8_t)(env(i)[2] - 56);
    memset(m->ram + S("tirs"), 0, 15);
    for (int k = 0; k < 4; k++) {
        memset(m->ram + S("abris") + 48 * k, 0, 39);
        for (int y = 48; y < 61; y++) for (int x = 0; x < 22; x++) m->gdp.vram[(255 - y) << 8 | (48 + 45 * k + x)] = FOND;
    }
    faux = 0;
    for (int i = 0; i < 400 && !o("etat"); i++) { images(1, 0); if (!o("mort") && attend()) faux += abris(); }
    CHECK_EQ(faux, 0);

    /* Échap rend la main au titre, puis au moniteur */
    images(300, 0); commence(); images(3, ECHAP); images(1, ECHAP); CHECK_EQ(o("etat"), 3);
    images(60, 0); images(5, ECHAP); images(60, 0); CHECK(m->cpu.pc >= 0xF000);

    /* tableaux : annonce, ciel, couleurs ; tirer passe l'annonce ; le cinquième ressemble au premier */
    static const char *const pays[4] = {"lune", "mars", "saturne", "espace"};
    demarre(argv[1]); sans_tirs(); commence();
    for (int t = 1; t <= 5; t++) {
        char d[20];
        images(20, 0); met("etat", 1);
        for (int i = 0; i < 300 && o("enjeu") != 2; i++) images(1, 0);
        CHECK_EQ(o("manche"), t);
        images(75, 0);
        CHECK_EQ(o("enjeu"), 2);
        CHECK_EQ(differe_image(pays[t & 3], 0, 0, 256, 108), 0); CHECK_EQ(differe_image(pays[t & 3], 0, 154, 256, 256), 0);
        int lettres = 0;
        for (int y = 104; y < 146; y++) for (int x = 40; x < 216; x++) lettres += point(x, y) == (y < 124 ? 1 : 0);
        CHECK(lettres > 400);
        for (int i = 0; i < 300 && (o("enjeu") != 1 || o("nenv") != 55 || o("etat") || o("jx") != 32); i++) images(1, 0);
        images(4, 0); CHECK(attend());
        snprintf(d, sizeof d, "ciel_%s", pays[t & 3]);
        CHECK_EQ(differe_image(d, 60, 0, 188, 32), 0); CHECK_EQ(differe_image(d, 0, 32, 15, 241), 0); CHECK_EQ(differe_image(d, 241, 32, 256, 241), 0);
        CHECK_EQ(sol(), 0); CHECK_EQ(abris(), 0); CHECK_EQ(traces(), 0);
        for (int i = 0; i < 55; i++) { uint8_t *e = env(i); int bons = 0; for (int p = 1; p < 3; p++) { snprintf(d, sizeof d, "%s%d", sorte[e[0]], p); bons += !faux_dessin(d, e[1], e[2], corps[t & 3][e[0]]); } CHECK_EQ(bons, 1); }
    }
    met("etat", 1); for (int i = 0; i < 300 && o("enjeu") != 2; i++) images(1, 0);
    images(50, 0); images(4, TIR); images(30, 0); CHECK_EQ(o("enjeu"), 1); CHECK_EQ(o("nenv"), 55); CHECK_EQ(o("ntirs"), 0);

    a_deux(argv[1]);

    /* parties entières : l'écran suit la mémoire, aucune image perdue */
    int manche = 0, faux_abris = 0, faux_traces = 0, vues = 0, meilleur = 0, total = 0;
    for (int partie = 0; partie < 12; partie++) {
        demarre(argv[1]); images(partie * 7, 0); commence();
        i0 = o2("images"); f0 = (int)m->frames;
        for (int i = 0; i < 30000; i++) {
            images(1, joueur());
            total++;
            if (o("etat") == 2) break;
            if (o("etat")) { for (int k = 0; k < 600 && (o("etat") || o("enjeu") != 1 || o("jx") != 32 || o("nenv") != 55); k++) images(1, 0); attend(); i0 = o2("images"); f0 = (int)m->frames; continue; }
            int retard = (((int)m->frames - f0) - (o2("images") - i0)) & 0xFFFF;
            if (retard && retard < 100) { manquees += retard; i0 = o2("images"); f0 = (int)m->frames; }
            if (i % 25 == 0 && !o("mort") && attend()) { vues++; CHECK_EQ(sol(), 0); faux_abris += abris(); faux_traces += traces(); }
            if (o("manche") > manche) manche = o("manche");
            if (o2("score") > meilleur) meilleur = o2("score");
        }
    }
    CHECK_EQ(faux_abris, 0); CHECK_EQ(faux_traces, 0); CHECK(manche >= 2); CHECK(vues > 300);
    CHECK(manquees * 200 < total * 3);                                           /* 1,5 % : un pas en retard de 1/50 s, réparti sur toute la partie */
    printf("  meilleure partie : manche %d, %04X points ; %d images perdues sur %d ; %d contrôles de l'écran\n", manche + 1, (unsigned)meilleur, manquees, total, vues);
    squale_free(m);
    free(m);
    printf("  musique : %d notes de basse, une toutes les %.2f images\n", notes, intervalle);
    return done("Invasion");
}
