/* SPDX-License-Identifier: EUPL-1.2 */
/* Exemples du manuel de développement, sur la machine entière : test_exemples DOSSIER. */
#include "check.h"
#include "squale.h"
#include <stdlib.h>
#include <string.h>

static squale_t *m;
static struct { char nom[32]; unsigned v; } s[1024];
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
    for (ns = 0; ns < 1024 && fscanf(f, "%31s %x", s[ns].nom, &s[ns].v) == 2; ns++) {}
    fclose(f);
    snprintf(ch, sizeof ch, "%s/%s.rom", dossier, nom);
    squale_reset(m);
    CHECK(squale_load_cart(m, ch));
    images(100);
}

/* ---------- bibliothèque de sprites ---------- */

static unsigned adr(const char *n) { for (int i = 0; i < ns; i++) if (!strcmp(s[i].nom, n)) return s[i].v; printf("symbole absent : %s\n", n); exit(1); }
static int px(int x, int y) { return m->gdp.vram[(255 - (y & 255)) << 8 | (x & 255)]; }
static void toile(int c) { memset(m->gdp.vram, c, sizeof m->gdp.vram); }

/* appelle un sous-programme, et rend sa durée, tracés compris ; A, B, X, U, DP et la pile doivent revenir intacts */
static long appel(const char *nom, int a, int b, unsigned x, unsigned u)
{
    m6809_t *p = &m->cpu;
    while (!ef_ready(&m->gdp)) squale_step(m);
    p->a = (uint8_t)a; p->b = (uint8_t)b; p->x = (uint16_t)x; p->u = (uint16_t)u; p->dp = 0; p->s = 0xBEFE; p->pc = (uint16_t)adr(nom);
    m->ram[0xBEFE] = 0xA0; m->ram[0xBEFF] = 0;
    long t = 0;
    while (p->pc != 0xA000 && t < 5000000) t += squale_step(m);
    CHECK_EQ(p->pc, 0xA000); CHECK_EQ(p->s, 0xBF00); CHECK_EQ(p->x, x); CHECK_EQ(p->u, u); CHECK_EQ(p->dp, 0);
    if (strcmp(nom, "touche") && strcmp(nom, "copie")) { CHECK_EQ(p->a, a); CHECK_EQ(p->b, b); }
    while (!ef_ready(&m->gdp)) t += squale_step(m);
    m->audio_len = 0;
    return t;
}

static char art[64][40];                                     /* le dessin attendu, lu dans la source */
static int al, ah;
static void lit_art(const char *source, const char *nom)
{
    char l[128], n[40];
    FILE *f = fopen(source, "r");
    al = ah = 0;
    while (f && fgets(l, sizeof l, f)) if (sscanf(l, "sprite %39s %d %d", n, &al, &ah) == 3 && !strcmp(n, nom)) break;
    for (int y = 0; f && y < ah; y++) if (!fgets(art[y], sizeof art[y], f)) break; else if (*art[y] == 'g') y--;
    if (f) fclose(f);
    CHECK(al && ah);
}
static int voulu(int x, int y, int px0, int py0, int fond)   /* couleur du point x, y avec le dessin posé en px0, py0 */
{
    int c = (x - px0) & 255, l = (py0 - y) & 255;
    if (c >= al || l >= ah || art[l][c] == '.') return fond;
    return art[l][c] <= '9' ? art[l][c] - '0' : (art[l][c] | 32) - 'a' + 10;
}
static int ecarts(int x0, int y0, int fond) { int n = 0; for (int y = 0; y < 256; y++) for (int x = 0; x < 256; x++) n += px(x, y) != voulu(x, y, x0, y0, fond); return n; }

static void sprites(void)
{
    static const int8_t sens[4][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
    long d = 0, e = 0, g = 0, t;
    demarre("flotte");
    int tours = o("tours"), calme = 0, vus = 0;
    unsigned ob = adr("objets"), tr = adr("trame");
    images(200); CHECK_EQ((o("tours") - tours) & 255, 200);  /* cinq sprites à 50 images par seconde */
    lit_art("exemples/flotte.txt", "vaisseau");
    for (int k = 0; k < 1500; k++) {                         /* chaque image, une fois finie : rien ne traîne, et un vaisseau troué par un autre est vite réparé */
        static uint8_t bon[65536];
        int sale = 0, faux = 0;
        images(1); while (m->cpu.pc != tr) squale_step(m);
        while (!ef_ready(&m->gdp)) squale_step(m);
        memset(bon, 7, sizeof bon);
        calme++;
        for (int i = 0; i < 5; i++) {
            int u = m->ram[ob + 3 * i], v = m->ram[ob + 3 * i + 1];
            for (int j = 0; j < i; j++) if (abs(u - m->ram[ob + 3 * j]) < 18 && abs(v - m->ram[ob + 3 * j + 1]) < 16) calme = 0;
            for (int l = 0; l < ah; l++) for (int c = 0; c < al; c++) if (art[l][c] != '.') bon[(255 - v + l) << 8 | (u + c)] = (uint8_t)voulu(u + c, v - l, u, v, 7);
        }
        for (int i = 0; i < 65536; i++) { sale += bon[i] == 7 && m->gdp.vram[i] != 7; faux += bon[i] != m->gdp.vram[i]; }
        CHECK_EQ(sale, 0);
        if (calme > 5) { CHECK_EQ(faux, 0); vus++; }
    }
    CHECK(vus > 500);
    /* dessin, effacement et glissements : exacts partout, bords compris */
    unsigned l = adr("vaisseau"), le = adr("vaisseau_e");
    static const int place[][2] = {{100, 100}, {0, 255}, {240, 255}, {0, 13}, {240, 13}, {37, 201}};
    for (int i = 0; i < 6; i++) {
        toile(7); t = appel("sprite", place[i][0], place[i][1], l, 0x1234); if (t > d) d = t;
        CHECK_EQ(ecarts(place[i][0], place[i][1], 7), 0);
        t = appel("sprite", place[i][0], place[i][1], le, 0); if (t > e) e = t;
        int traces = 0;
        for (int k = 0; k < 65536; k++) traces += m->gdp.vram[k] != 7;
        CHECK_EQ(traces, 0);
    }
    toile(6); appel("sprite", 100, 100, l, 0); CHECK_EQ(ecarts(100, 100, 6), 0);         /* les trous restent transparents */
    for (int k = 0; k < 4; k++) {
        char n[20]; snprintf(n, sizeof n, "vaisseau_g%d", k);
        toile(7); int u = 120, v = 120; appel("sprite", u, v, l, 0);
        for (int i = 0; i < 30; i++) { u += sens[k][0]; v += sens[k][1]; t = appel("sprite", u, v, adr(n), 0); if (t > g) g = t; CHECK_EQ(ecarts(u, v, 7), 0); }
    }
    /* motif : comme l'ancien « dessin », point pour point, et plus vite */
    static uint8_t a[65536]; long tm = 0, td = 0;
    met("haut", 8); met("couleur", 0x43);
    for (int k = 0; k < 60; k++) {
        for (int i = 0; i < 8; i++) m->ram[0xA100 + i] = (uint8_t)(k < 2 ? -k : rand() >> 5);
        int u = rand() % 249, v = 7 + rand() % 249;
        toile(7); tm += appel("motif", u, v, 0xA100, 0); memcpy(a, m->gdp.vram, sizeof a); toile(7);
        m->cpu.a = (uint8_t)u; m->cpu.b = (uint8_t)v; m->cpu.x = 0xA100; m->cpu.s = 0xBEFE; m->cpu.pc = (uint16_t)adr("dessin"); m->ram[0xBEFE] = 0xA0; m->ram[0xBEFF] = 0;
        while (m->cpu.pc != 0xA000 || !ef_ready(&m->gdp)) td += squale_step(m);
        CHECK(!memcmp(a, m->gdp.vram, sizeof a));
    }
    CHECK(tm < td);
    /* disque : tout ce qui est nettement dedans, rien de ce qui est nettement dehors */
    long tk = 0;
    for (int r = 0; r <= 127; r++) {
        toile(7); met("rayon", r); t = appel("disque", 128, 127, 0, 0); if (r == 30) tk = t;
        int faux = 0;
        for (int i = 0; i < 65536; i++) { int dx = (i & 255) - 128, dy = (i >> 8) - 127, q = dx * dx + dy * dy, c = px(i & 255, i >> 8); faux += c == 3 ? q > (r + .75) * (r + .75) : c != 7 || (r && q < (r - .75) * (r - .75)); }
        CHECK_EQ(faux, 0);
    }
    /* polygones sans creux, dans les deux sens, plats, verticaux, d'un bord à l'autre */
    long tp = 0;
    for (int k = 0; k < 600; k++) {
        static const uint8_t cas[6][8] = {{0, 0, 255, 0, 255, 255, 0, 255}, {0, 0, 255, 255, 0, 255, 0, 0}, {10, 50, 200, 50, 100, 50, 10, 50}, {80, 0, 80, 255, 80, 100, 80, 0}, {5, 5, 5, 5, 5, 5, 5, 5}, {128, 0, 255, 128, 128, 255, 0, 128}};
        int n = k < 6 ? 4 : 3 + k % 2, X[4], Y[4];
        for (;;) {
            for (int i = 0; i < n; i++) { X[i] = k < 6 ? cas[k][2 * i] : rand() & 255; Y[i] = k < 6 ? cas[k][2 * i + 1] : rand() & 255; }
            int p = 0, q = 0;
            for (int i = 0; i < n; i++) { int j = (i + 1) % n, h = (i + 2) % n; long c = (long)(X[j] - X[i]) * (Y[h] - Y[j]) - (long)(Y[j] - Y[i]) * (X[h] - X[j]); p += c > 0; q += c < 0; }
            if (k < 6 || !p || !q) { if (k < 6 || p + q == n) break; }
        }
        m->ram[0xA100] = (uint8_t)n;
        for (int i = 0; i < n; i++) { m->ram[0xA101 + 2 * i] = (uint8_t)X[i]; m->ram[0xA102 + 2 * i] = (uint8_t)Y[i]; }
        toile(7); t = appel("polygon", 1, 2, 0xA100, 0x4321); if (k == 5) tp = t;
        long aire = 0; int bx0 = 255, bx1 = 0, by0 = 255, by1 = 0, manque = 0, trop = 0;
        for (int i = 0; i < n; i++) { int j = (i + 1) % n; aire += (long)X[i] * Y[j] - (long)X[j] * Y[i]; if (X[i] < bx0) bx0 = X[i]; if (X[i] > bx1) bx1 = X[i]; if (Y[i] < by0) by0 = Y[i]; if (Y[i] > by1) by1 = Y[i]; }
        for (int i = 0; i < 65536; i++) {
            int u = i & 255, v = i >> 8; bool dans = u >= bx0 && u <= bx1 && v >= by0 && v <= by1, pres = dans;
            for (int a0 = 0; a0 < n; a0++) {
                int b0 = (a0 + 1) % n, dx = X[b0] - X[a0], dy = Y[b0] - Y[a0]; long c = (long)dx * (v - Y[a0]) - (long)dy * (u - X[a0]);
                if (aire < 0) c = -c;
                if (c < 0) dans = false;
                if (2 * c < -(long)(abs(dx) > abs(dy) ? abs(dx) : abs(dy)) - 1) pres = false;
            }
            bool peint = px(u, v) == 3; manque += dans && !peint; trop += peint && !pres;
        }
        CHECK_EQ(manque, 0); CHECK_EQ(trop, 0);
    }
    /* copie : prise à un multiple de 4, posée n'importe où, avec ou sans couleur transparente */
    long tc = 0;
    for (int k = 0; k < 40; k++) {
        static uint8_t av[65536];
        int gl = k ? 1 + rand() % 8 : 4, gh = k ? 1 + rand() % 32 : 16, zx = rand() % (253 - 4 * gl), zy = gh - 1 + rand() % (257 - gh), ax = rand() % (257 - 4 * gl), ay = gh - 1 + rand() % (257 - gh), vide = k % 3 ? rand() & 15 : 255;
        for (int i = 0; i < 65536; i++) m->gdp.vram[i] = (uint8_t)(rand() % 3 && i ? m->gdp.vram[i - 1] : rand() & 15);
        memcpy(av, m->gdp.vram, sizeof av);
        met("zonex", zx); met("zoney", zy); met("zonel", gl); met("zoneh", gh); met("vide", vide);
        t = appel("copie", ax, ay, 0x8000, 0); if (!k) tc = t;
        int faux = 0;
        for (int i = 0; i < 65536; i++) {
            int u = i & 255, v = i >> 8, c = av[(255 - v) << 8 | u];
            if (u >= ax && u < ax + 4 * gl && v <= ay && v > ay - gh) { int w = av[(255 - (zy - (ay - v))) << 8 | ((zx & 252) + u - ax)]; if (w != vide) c = w; }
            faux += px(u, v) != c;
        }
        CHECK_EQ(faux, 0);
    }
    /* rectangles */
    for (int k = 0; k < 2000; k++) {
        int r[8]; for (int i = 0; i < 8; i++) { r[i] = i % 4 < 2 ? 60 + rand() % 60 : 1 + rand() % 30; m->ram[0xA100 + i] = (uint8_t)r[i]; }
        bool vrai = r[0] < r[4] + r[6] && r[4] < r[0] + r[2] && r[1] - r[3] < r[5] && r[5] - r[7] < r[1];
        appel("touche", 9, 9, 0xA100, 0xA104); CHECK_EQ(!(m->cpu.cc & 4), vrai);
    }
    printf("cycles : vaisseau %ld, effacé %ld, glissé %ld ; motif %ld (dessin %ld) ; disque de 30 %ld ; losange de 256 %ld ; copie 16 x 16 %ld\n", d, e, g, tm / 60, td / 60, tk, tp, tc);
}

/* ---------- cartouche de démonstration ---------- */

static int o2(const char *n) { unsigned a = adr(n); return m->ram[a] << 8 | m->ram[a + 1]; }
static void jusqua(const char *n) { unsigned a = adr(n); long t = 0; do t += squale_step(m); while (m->cpu.pc != a && t < 40000000); CHECK_EQ(m->cpu.pc, a); m->audio_len = 0; }

/* un tableau animé : aucune image perdue, et le compteur de la machine dit vrai */
static void anime(const char *nom, int limite)
{
    unsigned entree = adr("mesure"), sortie = adr("mesure3");
    long pire = 0, travail = 0;
    int vus = 0, avant = -1;
    bool au_travail = false;
    jusqua(nom); jusqua("mesure3");
    long t = 0;
    for (int n = 0; n < 480; ) {                             /* du début d'une image à la fin de son travail */
        if (m->cpu.pc == sortie) { travail = 0; au_travail = true; n++; }
        if (m->cpu.pc == entree && au_travail) {
            au_travail = false;
            if (travail > pire) pire = travail;
            int tours = o("tours");
            if (avant >= 0) CHECK_EQ(tours, (avant + 1) & 255);
            avant = tours;
        }
        int c = squale_step(m); travail += c; t += c;
        if (m->cpu.pc == adr("mesure5")) { int lu = o2("maxi"); if (lu > vus) vus = lu; }
        m->audio_len = 0;
    }
    CHECK(labs(t - 479L * 17472) < 17472);                   /* 480 images de suite */
    CHECK(pire < limite); CHECK(abs((int)pire - vus) < 120);
    printf("%s : %ld cycles au plus, %d affichés\n", nom, pire, vus);
}

static void vitrine(void)
{
    demarre("vitrine");
    /* lettres : chaque signe, comparé à son dessin ; les minuscules comme les capitales ; la 64e au bord */
    static int but[64];
    char l[80], c;
    FILE *f = fopen("exemples/lettres.txt", "r");
    int n = 0;
    while (f && fgets(l, sizeof l, f)) if (sscanf(l, "lettre %c", &c) == 1) { for (int y = 4; y >= 0 && fgets(l, sizeof l, f); y--) for (int x = 0; x < 3; x++) if (l[x] == '#') but[c - 32] |= 1 << (3 * y + x); n++; }
    if (f) fclose(f);
    CHECK_EQ(n, 63);
    met("couleur", 0x43);
    long pire = 0;
    for (int ligne = 0; ligne < 3; ligne++) {
        for (int i = 0; i < 64; i++) m->ram[0xA100 + i] = (uint8_t)(ligne == 1 && i >= 33 && i <= 58 ? i + 64 : ligne == 2 ? 'E' : i + 32);
        m->ram[0xA100 + 64] = 0;
        toile(7); m->gdp.reg[8] = 1;                         /* X laissé hors de l'écran par un tracé précédent */
        long t = appel("petit", 0, 100, 0xA100, 0x1234); if (t > pire) pire = t;
        int faux = 0;
        for (int j = 0; j < 65536; j++) {
            int x = j & 255, y = (j >> 8) - 100, i = m->ram[0xA100 + x / 4];
            if (i >= 96) i -= 32;
            int v = y >= 0 && y < 5 && x % 4 < 3 && but[i - 32] >> (3 * y + x % 4) & 1 ? 3 : 7;
            faux += px(x, j >> 8) != v;
        }
        CHECK_EQ(faux, 0);
    }
    printf("petites lettres : %ld cycles l'une, au plus\n", pire / 64);
    /* contre le bord droit, tout dessin, puis un autre ailleurs */
    static const char *const nom[] = {"boule", "boule_e", "boule_g0", "boule_g1", "boule_g2", "boule_g3"};
    lit_art("exemples/vitrine.txt", "boule");
    for (int i = 0; i < 6; i++) {
        toile(7);
        appel("sprite", 224, 255, adr("boule"), 0); CHECK_EQ(ecarts(224, 255, 7), 0);
        if (i == 1) appel("sprite", 224, 255, adr(nom[i]), 0);
        if (i > 1) {
            int dx = i & 1 ? -1 : 1, dy = i < 4 ? 1 : -1, x = dx > 0 ? 224 : 223;
            toile(7); appel("sprite", x - dx, 200 - dy, adr("boule"), 0); appel("sprite", x, 200, adr(nom[i]), 0); CHECK_EQ(ecarts(x, 200, 7), 0);
        }
        toile(7); appel("sprite", 40, 90, adr("boule"), 0); CHECK_EQ(ecarts(40, 90, 7), 0);
    }
    /* les tableaux, du début */
    demarre("vitrine");
    jusqua("flotte5"); CHECK(points(0) > 3000); CHECK(points(4) > 200);
    anime("flo5_1", 17000);
    anime("flo10_1", 17000);
    anime("boules1", 17000);
    jusqua("bandes1");
    jusqua("tissage");                                       /* 32 bandes de huit lignes, chacune d'une seule couleur, sans un point faux */
    int faux = 0;
    for (int j = 0; j < 65536; j++) faux += m->gdp.vram[j] != m->gdp.vram[j & ~2047];
    CHECK_EQ(faux, 0);
    jusqua("tissa5"); int teintes = 0; for (int i = 0; i < 16; i++) teintes += points(i) > 1000; CHECK_EQ(teintes, 12);
    jusqua("vitesse"); jusqua("patiente");
    int un = o2("v_un"), deux = o2("v_deux");
    CHECK(un > 2300 && un < 2600); CHECK(deux > un * 14 / 10 && deux < 2 * un);
    printf("traits de 256 points en une seconde : %d, écran coupé %d\n", un, deux);
    for (int i = 0; i < 5; i++) jusqua("trame");
    CHECK(points(1) > 50);
    key_set(m, 4, 4, true); jusqua("encore"); key_set(m, 4, 4, false);                   /* espace : tableau suivant, ici le premier */
    CHECK(o2("tis_x")); jusqua("page2");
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
    key_set(m, 6, 7, true); images(100); key_set(m, 6, 7, false); CHECK_EQ(o("x"), 248); CHECK_EQ(points(1), 64);        /* contre le bord droit */
    key_set(m, 0, 7, true); images(300); key_set(m, 0, 7, false); CHECK_EQ(o("y"), 248); CHECK_EQ(points(1), 64);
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

    sprites();
    vitrine();

    demarre("modele");
    CHECK(points(4) > 100);
    squale_free(m);
    free(m);
    return done("exemples du manuel");
}
