/* SPDX-License-Identifier: EUPL-1.2 */
/* Auteur : bmarty */
/* Essais du système sur l'émulateur : essai_dos DOSSIER [groupe]. DOSSIER contient les fichiers construits (systeme.imd, disque, *.CMD).
 * L'écran est relevé aux appels SWI 01 et 40 ; les touches sont fournies aux appels SWI 00 et 03, sauf dans l'essai du vrai clavier.
 * Rend 0 si tout passe. Toutes les disquettes sont faites par disque.c. */
#include "squale.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

enum { ATTENTE = 1, MONITEUR, RETOUR, TROP_LONG };
#define SECONDE 875000L
#define RETOUR_ADR 0x0F00
#define FCB1 0x3000
#define FCB2 0x3200
#define FCB3 0x3400

static squale_t *m;
static const char *dossier;
static char sortie[1 << 17];
static int ns, ecritures, sondages, essais, ratés;           /* sondages : tests du clavier */
static char touches[4096];
static size_t it, nt;
static bool vrai_clavier, hors_invite;                        /* hors_invite : une entrée a été appelée à la main */
static const char *groupe = "";

static bool verifie(bool ok, const char *f, ...)
{
    essais++;
    if (ok) return true;
    va_list v;
    va_start(v, f);
    printf("  RATÉ [%s] ", groupe);
    vprintf(f, v);
    putchar('\n');
    va_end(v);
    ratés++;
    return false;
}

/* ---------- machine ---------- */

static void tape(const char *s) { nt = strlen(s); it = 0; memcpy(touches, s, nt); for (size_t i = 0; i < nt; i++) if (touches[i] == '\n') touches[i] = '\r'; }
static void note(int c) { if (ns < (int)sizeof sortie - 1) { sortie[ns++] = (char)c; sortie[ns] = 0; } }
static void vide(void) { ns = 0; sortie[0] = 0; }

static int pas(void)
{
    m6809_t *c = &m->cpu;
    uint16_t pc = c->pc;
    if (pc < 0xE000 && m->ram[pc] == 0x3F) {
        int n = m->ram[pc + 1];
        if (n == 0x01) note(c->a);
        if (n == 0x40) for (int x = c->x; m->ram[x] != 4 && x < 0xE000; x++) note(m->ram[x]);
        if (n == 0x15 || n == 0x17) ecritures++;
        if (n == 0x03) sondages++;
        if (!vrai_clavier) {
            if (n == 0x09) return MONITEUR;
            if (n == 0x00) { if (it == nt) return ATTENTE; c->a = (uint8_t)touches[it++]; c->pc += 2; return 0; }
            if (n == 0x03) { c->cc = (uint8_t)(it == nt ? c->cc | CC_Z : c->cc & ~CC_Z); c->pc += 2; return 0; }
            if (n == 0x43) { if (it) touches[--it] = (char)c->a; c->pc += 2; return 0; }
        }
    }
    m->audio_len = 0;
    squale_step(m);
    return 0;
}

static int cours(double secondes)                             /* jusqu'à ce que le système attende une touche */
{
    uint64_t fin = m->cycles + (uint64_t)(secondes * SECONDE);
    while (m->cycles < fin) { int r = pas(); if (r) return r; }
    return TROP_LONG;
}

static double chrono(uint64_t t) { return (double)(m->cycles - t) / SECONDE; }
static int lit8(int a) { return m->ram[a & 0xFFFF]; }
static int lit16(int a) { return m->ram[a] << 8 | m->ram[a + 1]; }
static void met8(int a, int v) { m->ram[a] = (uint8_t)v; }
static void met16(int a, int v) { met8(a, v >> 8); met8(a + 1, v & 255); }

static bool disque(const char *f, ...)                        /* l'outil, dans le dossier des essais */
{
    char c[1024]; va_list v;
    int n = snprintf(c, sizeof c, "cd %s/essais && ../disque ", dossier);
    va_start(v, f);
    vsnprintf(c + n, sizeof c - (size_t)n, f, v);
    va_end(v);
    strncat(c, " >/dev/null", sizeof c - strlen(c) - 1);
    int r = system(c);
    if (r) { printf("Outil : %s : code %d\n", c, r); exit(2); }
    return true;
}

static void fichier(const char *nom, const void *d, size_t n)
{
    char p[512];
    snprintf(p, sizeof p, "%s/essais/%s", dossier, nom);
    FILE *f = fopen(p, "wb");
    if (!f || fwrite(d, 1, n, f) != n || fclose(f)) { perror(p); exit(2); }
}

static void insere(int lecteur, const char *image)
{
    char p[512];
    if (m->fdc.disk[lecteur]) {
        verifie(!m->fdc.disk[lecteur]->dirty, "disquette %d modifiée", lecteur);
        m->fdc.disk[lecteur]->dirty = false;
        squale_eject(m, lecteur);
    }
    if (!image) return;
    snprintf(p, sizeof p, "%s/essais/%s", dossier, image);
    if (!squale_load_disk(m, lecteur, p)) { printf("Disquette refusée : %s\n", p); exit(2); }
}

static void eteint(void)
{
    if (!m) return;
    insere(0, NULL); insere(1, NULL);
    verifie(!ecritures, "%d écritures demandées au moniteur", ecritures);
    verifie(!m->cpu.illegal, "code inconnu du 6809");
    ecritures = 0;
    squale_free(m); free(m); m = NULL;
}

static void allume(const char *d0, const char *d1)
{
    char rom[512];
    eteint();
    m = calloc(1, sizeof *m);
    if (!m) exit(2);
    squale_init(m);
    snprintf(rom, sizeof rom, "%s/moniteur.bin", dossier);
    if (!squale_load_rom(m, rom)) { printf("ROM refusée : %s\n", rom); exit(2); }
    if (d0) insere(0, d0);
    if (d1) insere(1, d1);
    squale_reset(m);
    vrai_clavier = hors_invite = false;
    vide(); tape("");
}

static bool demarre(const char *d0, const char *d1)           /* jusqu'à la première invite, date passée */
{
    allume(d0, d1);
    tape("\n");
    int r = cours(60);
    return verifie(r == ATTENTE && ns > 3 && !strcmp(sortie + ns - 3, "+++"), "%s ne démarre pas (%d) : %.60s", d0, r, sortie);
}

static bool commande(const char *c, double secondes)          /* tape une ligne à l'invite ; vrai si l'invite revient */
{
    char s[512];
    if (hors_invite) { m->cpu.pc = 0xCD03; met8(0xCC11, 0); tape(""); cours(10); hors_invite = false; }
    snprintf(s, sizeof s, "%s\n", c);
    vide(); tape(s);
    int r = cours(secondes);
    return verifie(r == ATTENTE && ns >= 3 && !strcmp(sortie + ns - 3, "+++"), "« %s » : l'invite ne revient pas (%d) : %.200s", c, r, sortie);
}
static bool montre(const char *t) { return verifie(strstr(sortie, t) != NULL, "« %s » absent de : %.300s", t, sortie); }
static bool tait(const char *t) { return verifie(!strstr(sortie, t), "« %s » de trop dans : %.300s", t, sortie); }

/* Appelle une entrée par JSR. Y, U, S et DP doivent toujours être gardés ; garde : lettres des autres registres à garder */
static int appelle(int adr, int a, int b, int x, const char *garde, double secondes)
{
    m6809_t *c = &m->cpu;
    hors_invite = true;
    c->s = 0xBF00; c->y = 0x1234; c->u = 0x5678; c->dp = 0x5A; c->cc = CC_I | CC_F; c->wait = 0;
    c->a = (uint8_t)a; c->b = (uint8_t)b; c->x = (uint16_t)x;
    c->s -= 2; met16(c->s, RETOUR_ADR);
    c->pc = (uint16_t)adr;
    uint64_t fin = m->cycles + (uint64_t)(secondes * SECONDE);
    while (m->cycles < fin) {
        int r = pas();
        if (r) return r;
        if (c->pc != RETOUR_ADR) continue;
        verifie(c->y == 0x1234 && c->u == 0x5678 && c->s == 0xBF00 && c->dp == 0x5A, "%04X : Y=%04X U=%04X S=%04X DP=%02X", (unsigned)adr, c->y, c->u, c->s, c->dp);
        if (strchr(garde, 'A')) verifie(c->a == (uint8_t)a, "%04X ne garde pas A", (unsigned)adr);
        if (strchr(garde, 'B')) verifie(c->b == (uint8_t)b, "%04X ne garde pas B", (unsigned)adr);
        if (strchr(garde, 'X')) verifie(c->x == (uint16_t)x, "%04X ne garde pas X", (unsigned)adr);
        return RETOUR;
    }
    verifie(false, "%04X ne rend pas la main", (unsigned)adr);
    return TROP_LONG;
}
static bool vaut(int adr, int a, int b, int x, const char *garde) { return verifie(appelle(adr, a, b, x, garde, 30) == RETOUR, "%04X : pas de retour", (unsigned)adr); }
static bool c1(void) { return m->cpu.cc & CC_C; }
static bool z1(void) { return m->cpu.cc & CC_Z; }

static void ligne(const char *s) { for (int i = 0; i <= (int)strlen(s); i++) met8(0xC080 + i, s[i] ? s[i] : '\r'); met16(0xCC14, 0xC080); }

/* ---------- FCB ---------- */

static int fms(int fcb, int fonction, int a)                  /* rend l'erreur ; A lu dans m->cpu.a */
{
    met8(fcb, fonction);
    if (appelle(0xD406, a, 0x77, fcb, "BX", 60) != RETOUR) return -1;
    int e = lit8(fcb + 1);
    verifie(z1() == !e, "fonction %d : Z=%d et erreur %d", fonction, z1(), e);
    verifie(lit16(0xD40B) == fcb, "D40B ne désigne pas le dernier FCB");
    return e;
}

static void nomme(int fcb, int lecteur, const char *nom)      /* FCB plein de restes, sauf lecteur et nom : rien d'autre n'est à préparer */
{
    for (int i = 0; i < 320; i++) met8(fcb + i, 0xA5);
    met8(fcb + 3, lecteur);
    for (int i = 0; i < 11; i++) met8(fcb + 4 + i, 0);
    for (int i = 0, k = 4; nom[i]; i++) if (nom[i] == '.') k = 12; else met8(fcb + k++, nom[i]);
}
static int ouvre(int fcb, int lecteur, const char *nom) { nomme(fcb, lecteur, nom); return fms(fcb, 1, 0); }

static int octets(int fcb, uint8_t *d, int n, int *erreur)    /* lit n octets ; rend le nombre lu */
{
    int i = 0;
    for (*erreur = 0; i < n; i++) { if ((*erreur = fms(fcb, 0, 0))) break; d[i] = m->cpu.a; }
    return i;
}

/* ---------- disquettes d'essai ---------- */

static uint8_t binaire[40000];
static char texte[30000];                                     /* déjà en CR, tel que le système doit le rendre */
static int ntexte;

static void prepare(void)
{
    char p[512], hote[30001], c[1100];
    snprintf(p, sizeof p, "%s/essais", dossier);
    mkdir(p, 0755);
    snprintf(c, sizeof c, "rm -f %s/*.imd && cp %s/systeme.imd %s/", p, dossier, p);
    if (system(c)) exit(2);
    for (int i = 0; i < (int)sizeof binaire; i++) binaire[i] = (uint8_t)(i * 7 + i / 252 * 13 + i / 256);
    ntexte = 0;
    for (int l = 1; l <= 300; l++) {
        static const int vides[] = {1, 2, 3, 40, 127, 128, 130, 255, 0, 5};
        ntexte += sprintf(texte + ntexte, "ligne %d%*sfin\r", l, l % 7 ? vides[l % 3] : vides[l / 7 % 10], "");
    }
    memcpy(hote, texte, (size_t)ntexte);
    for (int i = 0; i < ntexte; i++) if (hote[i] == '\r') hote[i] = '\n';
    fichier("long.txt", hote, (size_t)ntexte);
    fichier("donnees", binaire, 252 * 100);
    fichier("petit", binaire, 252 * 5);
    static const uint8_t brut[] = "A\0B\x18" "C\x09\x05" "D\x09\x02" "E\x09\0F\x09\x01" "G\r";
    fichier("brut", brut, sizeof brut - 1);
    static const uint8_t sanslan[] = {2, 0x20, 0, 3, 1, 2, 3};
    fichier("sanslan", sanslan, sizeof sanslan);
    /* deux blocs séparés par du remplissage, deux lancements : le dernier compte. Pose $77 en $2FF0 et revient */
    static const uint8_t prog[] = {0, 0, 2, 0x20, 0, 5, 0x86, 0x77, 0xB7, 0x2F, 0xF0, 0, 0xFF, 0x16, 0x11, 0x11, 2, 0x20, 5, 3, 0x7E, 0xCD, 3, 2, 0x21, 0, 0, 0x16, 0x20, 0, 0, 0};
    fichier("prog", prog, sizeof prog);
    static const uint8_t tronque[230 + 4] = {[230] = 2, 0x20, 0, 200};       /* le bloc dépasse la fin du secteur */
    fichier("tronque", tronque, sizeof tronque);
    /* appelle DOCMND avec « DATE:PROG », puis range B en $2FF1 et revient */
    static const uint8_t double_[] = {2, 0x24, 0, 24, 0x8E, 0x24, 0x20, 0x10, 0x8E, 0xC0, 0x80, 0xA6, 0x80, 0xA7, 0xA0, 0x81, 0x0D, 0x26, 0xF8, 0xBD, 0xCD, 0x4B, 0xF7, 0x2F, 0xF1, 0x7E, 0xCD, 3,
                                      2, 0x24, 0x20, 10, 'D', 'A', 'T', 'E', ':', 'P', 'R', 'O', 'G', '\r', 0x16, 0x24, 0};
    fichier("double", double_, sizeof double_);
    fichier("startup.txt", "DATE:LIST LISEZMOI,1-1\nCAT\n", 27);
    fichier("vide", "", 0);
    fichier("suppr", "A\x7F" "B\r", 4);

    /* cas.imd : le nécessaire à la plupart des essais, sur le lecteur 0 */
    static const char *const range[] = {"-t long.txt LONG.TXT", "-d donnees DIRECT.DAT", "-b petit PETIT.BIN", "-b brut BRUT.TXT", "-b sanslan SANSLAN.CMD", "-b prog PROG.CMD",
                                        "-b tronque TRONQUE.CMD", "-b double DOUBLE.CMD", "-b vide VIDE.TXT", "-b petit CACHE.BIN", "-b petit EFFACE.BIN", "-b suppr SUPPR.DAT", NULL};
    snprintf(c, sizeof c, "cp %s/systeme.imd %s/cas.imd", dossier, p);
    if (system(c)) exit(2);
    for (int i = 0; range[i]; i++) disque("ajouter cas.imd %s", range[i]);
    disque("proteger cas.imd CACHE.BIN C");
    disque("proteger cas.imd PETIT.BIN WD");
    disque("effacer cas.imd EFFACE.BIN");
    disque("controler cas.imd");

    /* même contenu utile, sur d'autres formats */
    static const struct { const char *nom, *options; } formats[] = {
        {"simple.imd", "-s -n SIMPLE -v 2"}, {"uneface.imd", "-f 1 -n UNEFACE"}, {"simple1.imd", "-s -f 1 -n PETITE"}, {"morceaux.imd", "-m 37 -n MORCEAUX"}, {"p80.imd", "-p 80 -n GRANDE"}};
    for (int i = 0; i < 5; i++) {
        disque("creer %s -d 01/02/85 %s", formats[i].nom, formats[i].options);
        disque("ajouter %s -b ../SQDOS.SYS SQDOS.SYS", formats[i].nom);
        disque("ajouter %s -e ../erreurs.txt ERRORS.SYS", formats[i].nom);
        disque("ajouter %s -b ../CAT.CMD CAT.CMD", formats[i].nom);
        disque("ajouter %s -b ../LIST.CMD LIST.CMD", formats[i].nom);
        disque("ajouter %s -t long.txt LONG.TXT", formats[i].nom);
        disque("ajouter %s -d donnees DIRECT.DAT", formats[i].nom);
        disque("amorce %s ../amorce.bin SQDOS.SYS", formats[i].nom);
        disque("controler %s", formats[i].nom);
    }
    snprintf(c, sizeof c, "cd %s && for i in startup.imd boucle.imd repertoire.imd numero.imd abime.imd; do cp cas.imd $i; done", p);
    if (system(c)) exit(2);
    disque("ajouter startup.imd -t startup.txt STARTUP.TXT");
    disque("defaut boucle.imd boucle LONG.TXT");
    disque("defaut repertoire.imd boucle-rep");
    disque("defaut numero.imd numero PETIT.BIN");
    disque("creer deux.imd -s");                              /* même nom que sur cas.imd, autre contenu */
    disque("ajouter deux.imd -b donnees PETIT.BIN");
    disque("creer plein.imd -s -f 1");                        /* répertoire sans entrée vide avant la boucle */
    snprintf(c, sizeof c, "cd %s && for i in $(seq 45); do ../disque ajouter plein.imd -b vide F$i || exit 1; done", p);
    if (system(c)) exit(2);
    disque("defaut plein.imd boucle-rep");
    disque("defaut abime.imd boucle SQDOS.SYS");
}

/* ---------- groupes d'essais ---------- */

static int compte(const char *s, const char *t) { int n = 0; while ((s = strstr(s, t))) { n++; s++; } return n; }

static void demarrage(void)
{
    allume("cas.imd", NULL);
    verifie(cours(30) == ATTENTE, "pas de question sur la date");
    verifie(compte(sortie, "SQDOS 2026.1 PAR BMARTY - EUPL 1.2") == 1, "titre : %.80s", sortie);
    montre("JJ/MM/AA");
    bool nul = true;
    for (int a = 0xC700; a < 0xC840; a++) nul &= !lit8(a);
    verifie(nul, "C700-C83F n'est pas à zéro");
    static const uint8_t depart[] = {8, 0x18, 0x3A, 0, 0, 0, 0, 8, 0, 0xFF, 0x1B, 0, 0};
    for (int i = 0; i < 13; i++) verifie(lit8(0xCC00 + i) == depart[i], "CC%02X vaut %02X", (unsigned)i, (unsigned)lit8(0xCC00 + i));
    verifie(lit16(0xCC2B) == 0xBFFF && lit16(0xCC16) == 0xCD03 && !lit16(0xCC12) && !lit16(0xCC2D) && lit8(0xCC2F) == 0xFF && lit8(0xD435), "autres variables");
    tape("31/02/26\n"); vide();
    verifie(cours(30) == ATTENTE && strstr(sortie, "JJ/MM/AA"), "31/02 accepté");
    verifie(!lit8(0xCC0E), "date fausse rangée");
    tape("abc\n29/02/27\n5/7\n29/02/28\n");
    verifie(cours(30) == ATTENTE && lit8(0xCC0E) == 2 && lit8(0xCC0F) == 29 && lit8(0xCC10) == 28, "29/02/28 : %d %d %d", lit8(0xCC0E), lit8(0xCC0F), lit8(0xCC10));
    verifie(lit16(0xEFE0) && !memcmp(m->ram + 0xEFE2, "29/02/28\x04", 9), "date non donnée au moniteur");

    /* effacement à la question de la date, avec les deux touches, et trop de fois */
    allume("cas.imd", NULL);
    tape("9\x7F\x7F\x08" "28/11\x7F\x08" "12/27\x7F" "6\n");
    verifie(cours(60) == ATTENTE && lit8(0xCC0E) == 12 && lit8(0xCC0F) == 28 && lit8(0xCC10) == 26, "date corrigée : %d %d %d", lit8(0xCC0E), lit8(0xCC0F), lit8(0xCC10));

    /* date gardée par le moniteur, reprise par Ret */
    allume("cas.imd", NULL);
    while (m->cpu.pc != 0xC200 && m->cycles < 60 * SECONDE) pas();
    met16(0xEFE0, 1);
    memcpy(m->ram + 0xEFE2, "14/07/89\x04", 9);
    tape("\n");
    verifie(cours(30) == ATTENTE && lit8(0xCC0E) == 7 && lit8(0xCC0F) == 14 && lit8(0xCC10) == 89, "date du moniteur non reprise");

    demarre("cas.imd", NULL);
    verifie(!lit8(0xCC0E) && !lit16(0xEFE0), "date inventée");
    verifie(lit16(0xCD01) == lit16(0xCD04) || lit16(0xCD01) == 0xCD03, "CD00 mène encore au code recouvert");

    allume("startup.imd", NULL);
    tape("25/12/26\n");
    verifie(cours(60) == ATTENTE, "STARTUP bloque");
    montre("+++DATE:LIST LISEZMOI,1-1"); montre("25 DECEMBRE 26"); montre("Disquette syst"); tait("catalogue"); tait("LIBRE(S)");

    allume("abime.imd", NULL);
    verifie(cours(60) == MONITEUR && strstr(sortie, "SYSTEME ILLISIBLE"), "système en boucle : %.60s", sortie);
}

static void interprete(void)
{
    if (!demarre("cas.imd", "simple.imd")) return;
    commande("", 5); verifie(!strcmp(sortie, "\r\r\n+++"), "ligne vide : %s", sortie);
    commande("1abc", 5); montre("WHAT?");
    commande("RIEN", 20); montre("NOT THERE");
    commande("SANSLAN", 20); montre("NO LINK");
    commande("tronque", 20); montre("Fin du fichier");
    met8(0x2FF0, 0);
    commande("prog", 20); verifie(lit8(0x2FF0) == 0x77, "PROG n'a pas tourné");
    commande("PROG.CMD", 20); commande("0.PROG", 20); commande("PROG.0", 20); commande("PROG.CMD.0", 20);
    commande("4.PROG", 20); montre("WHAT?");
    commande("DATE:PROG", 20); montre("DATE INCONNUE");
    met8(0x2FF0, 0);
    commande(" DATE  :  PROG  ", 20); montre("DATE INCONNUE"); verifie(lit8(0x2FF0) == 0x77, "commande après « : » perdue");
    met8(0x2FF0, 0);
    commande("RIEN:PROG", 20); verifie(!lit8(0x2FF0), "la ligne continue après une erreur");
    met8(0xCC02, '/'); met8(0x2FF0, 0);
    commande("DATE/PROG", 20); verifie(lit8(0x2FF0) == 0x77, "séparateur changé ignoré");
    met8(0xCC02, ':');
    /* lecteur des commandes */
    met8(0xCC0B, 1);
    commande("PROG", 60); montre("NOT THERE");
    met8(0xCC0B, 0xFF); met8(0x2FF0, 0);
    commande("PROG", 60); verifie(lit8(0x2FF0) == 0x77, "recherche sur tous les lecteurs");
    met8(0xCC0B, 0);
    /* décalage laissé par un programme : sans effet sur une commande */
    met16(0xCC1B, 0x1000); met8(0x2FF0, 0);
    commande("PROG", 20); verifie(lit8(0x2FF0) == 0x77, "décalage appliqué à une commande");
    /* table du programmeur, avant la disquette, après les résidentes */
    static const uint8_t table[] = {'P', 'R', 'O', 0, 0x22, 0, 'P', 'R', 'O', 'G', 0, 0x22, 0, 'G', 'E', 'T', 0, 0x22, 0, 0};
    static const uint8_t code[] = {0x7C, 0x2F, 0xF2, 0x7E, 0xCD, 3};
    memcpy(m->ram + 0x2100, table, sizeof table); memcpy(m->ram + 0x2200, code, sizeof code);
    met16(0xCC12, 0x2100); met8(0x2FF0, 0); met8(0x2FF2, 0);
    commande("PROG", 20); verifie(lit8(0x2FF2) == 1 && !lit8(0x2FF0), "table du programmeur");
    commande("PRO", 20); verifie(lit8(0x2FF2) == 2, "nom court de la table");
    commande("PROGR", 20); montre("NOT THERE");
    commande("GET PETIT", 20); verifie(lit8(0x2FF2) == 2, "GET résident masqué par la table");
    commande("PROG.CMD", 20); verifie(lit8(0x2FF0) == 0x77, "extension donnée : doit venir de la disquette");
    met16(0xCC12, 0);
    /* GET et MON */
    memset(m->ram + 0x2000, 0, 16); met8(0x2FF0, 0);
    commande("GET PROG.CMD,SANSLAN.CMD", 20); verifie(lit8(0x2000) == 1 && lit8(0x2003) == 0x2F && !lit8(0x2FF0), "GET de deux fichiers");
    commande("GET", 5); montre("WHAT?");
    commande("GET RIEN", 20); montre("NOT THERE");
    vide(); tape("MON\n");
    verifie(cours(10) == MONITEUR, "MON");
    m->cpu.pc = 0xCD03; vide();
    verifie(cours(10) == ATTENTE && strstr(sortie, "+++"), "CD03 ne ramène pas");
    commande("JUMP 2200", 20); verifie(lit8(0x2FF2) == 3, "JUMP");
    /* DOCMND imbriqué : l'état de l'appelant revient */
    met8(0x2FF0, 0); met8(0x2FF1, 0xEE);
    commande("DOUBLE:PROG", 30); montre("DATE INCONNUE");
    verifie(lit8(0x2FF0) == 0x77 && !lit8(0x2FF1), "DOCMND : %02X %02X", (unsigned)lit8(0x2FF0), (unsigned)lit8(0x2FF1));
    verifie(!lit8(0xCC28), "CC28 reste non nul");
    ligne("PROG"); met8(0x2FF0, 0);
    verifie(appelle(0xCD4B, 0, 0, 0, "", 20) == RETOUR && !m->cpu.b && lit8(0x2FF0) == 0x77, "DOCMND direct");
    ligne("RIEN"); verifie(appelle(0xCD4B, 0, 0, 0, "", 20) == RETOUR && m->cpu.b == 4, "DOCMND : erreur %d", m->cpu.b);
    ligne("LIST RIEN"); verifie(appelle(0xCD4B, 0, 0, 0, "", 30) == RETOUR && m->cpu.b == 4, "DOCMND : erreur de la commande %d", m->cpu.b);
    ligne("1X"); verifie(appelle(0xCD4B, 0, 0, 0, "", 20) == RETOUR && m->cpu.b == 21, "DOCMND : nom faux %d", m->cpu.b);
}

static void saisie(void)
{
    if (!demarre("cas.imd", NULL)) return;
    vide(); tape("abX\x08" "c\n");
    verifie(appelle(0xCD1B, 0, 0, 0, "", 5) == RETOUR && !memcmp(m->ram + 0xC080, "abc\r", 4), "effacement");
    verifie(strstr(sortie, "abX\x08 \x08" "c") != NULL, "écho de l'effacement");
    verifie(lit16(0xCC14) == 0xC080, "CC14 après INBUFF");
    vide(); tape("\x08\x08" "ab\n");
    verifie(appelle(0xCD1B, 0, 0, 0, "", 5) == RETOUR && !memcmp(m->ram + 0xC080, "ab\r", 3) && strstr(sortie, "\x08\x09\x08\x09" "ab"), "effacement au début");
    /* touche d'effacement ($7F) et flèche gauche ($08), mêlées, plusieurs fois, puis plus que de caractères */
    vide(); tape("abXYZ\x7F\x08\x7F" "c\n");
    verifie(appelle(0xCD1B, 0, 0, 0, "", 5) == RETOUR && !memcmp(m->ram + 0xC080, "abc\r", 4) && strstr(sortie, "abXYZ\x08 \x08\x08 \x08\x08 \x08" "c"), "trois effacements");
    vide(); tape("ab\x7F\x7F\x7F\x08\x7F" "cd\n");
    verifie(appelle(0xCD1B, 0, 0, 0, "", 5) == RETOUR && !memcmp(m->ram + 0xC080, "cd\r", 3) && strstr(sortie, "ab\x08 \x08\x08 \x08\x08\x09\x08\x09\x08\x09" "cd"), "trop d'effacements");
    vide(); tape("faux\x18" "bon\n");
    verifie(appelle(0xCD1B, 0, 0, 0, "", 5) == RETOUR && !memcmp(m->ram + 0xC080, "bon\r", 4) && strstr(sortie, "???"), "annulation");
    vide(); tape("a\x01\x0C\x1F" "b\n");
    verifie(appelle(0xCD1B, 0, 0, 0, "", 5) == RETOUR && !memcmp(m->ram + 0xC080, "ab\r", 3) && !strchr(sortie, 0x0C), "caractères de commande");
    vide(); tape("a.b\n"); touches[1] = 0x0A;
    verifie(appelle(0xCD1B, 0, 0, 0, "", 5) == RETOUR && !memcmp(m->ram + 0xC080, "a b\r", 4) && strstr(sortie, "a\r\nb"), "LF");
    char l[202]; memset(l, 'x', 200); l[200] = '\n'; l[201] = 0;
    met8(0xC100, 0x55); tape(l);
    verifie(appelle(0xCD1B, 0, 0, 0, "", 5) == RETOUR && lit8(0xC0FE) == 'x' && lit8(0xC0FF) == '\r' && lit8(0xC100) == 0x55, "ligne trop longue");
    met8(0xCC07, '<'); vide(); tape("ab\x08\n");
    appelle(0xCD1B, 0, 0, 0, "", 5); verifie(strstr(sortie, "ab\x08<") != NULL, "écho changé : %s", sortie);
}

static void entrees(void)
{
    if (!demarre("cas.imd", NULL)) return;
    /* clavier et écran */
    tape("k"); vaut(0xCD09, 0, 1, 2, "BX"); verifie(m->cpu.a == 'k' && sortie[ns - 1] == 'k', "INCH");
    tape("k"); vaut(0xCD0C, 0, 1, 2, "BX"); verifie(m->cpu.a == 'k', "INCH2");
    vide(); vaut(0xCD0F, 'Q', 1, 2, "ABX"); vaut(0xCD12, 'R', 1, 2, "ABX"); vaut(0xCD18, 'S', 1, 2, "ABX"); verifie(!strcmp(sortie, "QRS"), "OUTCH, OUTCH2, PUTCHR");
    tape("z"); vaut(0xCD4E, 1, 2, 3, "ABX"); verifie(!z1(), "STAT : touche non vue");
    tape(""); vaut(0xCD4E, 1, 2, 3, "ABX"); verifie(z1(), "STAT : touche inventée");
    met8(0xCC1A, 9); tape("g"); vaut(0xCD15, 0, 1, 2, "BX"); verifie(m->cpu.a == 'g' && !lit8(0xCC1A), "GETCHR");
    /* effacement : $7F et $08 rendus $08, par chaque entrée et par les mots de la console */
    static const struct { int adr, mot, echo; } entree[] = {{0xCD09, 0, 1}, {0xCD0C, 0, 1}, {0xCD15, 0, 1}, {0xD3E5, 1, 0}, {0xD3FB, 1, 1}};
    for (int i = 0; i < 5; i++) {
        int adr = entree[i].mot ? lit16(entree[i].adr) : entree[i].adr;
        for (const char *k = "\x7F\x08" "e"; *k; k++) {
            char une[2] = {*k, 0}; int voulu = *k == 'e' ? 'e' : 8;
            vide(); tape(une); vaut(adr, 0, 1, 2, "BX");
            verifie(m->cpu.a == voulu && ns == entree[i].echo && (!ns || sortie[0] == voulu), "%04X, touche %02X : A=%02X, %d caractère(s) d'écho", (unsigned)entree[i].adr, (unsigned)*k, m->cpu.a, ns);
        }
    }
    /* autres mots de la console */
    vide(); vaut(lit16(0xD3F9), 'W', 1, 2, "ABX"); verifie(!strcmp(sortie, "W"), "D3F9");
    tape("z"); vaut(lit16(0xD3F7), 1, 2, 3, "ABX"); verifie(!z1(), "D3F7 : touche non vue");
    tape(""); vaut(lit16(0xD3F7), 1, 2, 3, "ABX"); verifie(z1(), "D3F7 : touche inventée");
    verifie(lit16(0xD3F3) == 0xF100 && lit8(lit16(0xD3E7)) == 0x3B, "D3F3 ou D3E7");
    for (int i = 0xD3E9; i <= 0xD3F5; i += 2) if (i != 0xD3F3) vaut(lit16(i), 1, 2, 3, "ABX");
    /* adresses changées, puis RSTRIO */
    met8(0x2300, 0xB7); met16(0x2301, 0x2FF3); met8(0x2303, 0x39);            /* STA $2FF3, RTS */
    met8(0x2310, 0x86); met8(0x2311, '!'); met8(0x2312, 0x39);                /* LDA #'!, RTS */
    met16(0xCD10, 0x2300); met16(0xCD0A, 0x2310);
    vide(); vaut(0xCD18, 'T', 1, 2, "BX"); verifie(lit8(0x2FF3) == 'T' && !ns, "OUTCH détourné");
    vaut(0xCD15, 0, 1, 2, "BX"); verifie(m->cpu.a == '!', "INCH détourné");
    met8(0xCC22, 1); vaut(0xCD18, 'U', 1, 2, "BX"); verifie(lit8(0x2FF3) == 'T' && ns == 1, "CC22");
    met8(0xCC23, 1); tape("v"); vaut(0xCD15, 0, 1, 2, "BX"); verifie(m->cpu.a == 'v', "CC23");
    met16(0xCC24, 1); met16(0xCC26, 1);
    vaut(0xCD2A, 0x11, 0x22, 0, "AB");
    verifie(lit16(0xCD0A) == lit16(0xCD0D) && lit16(0xCD10) == lit16(0xCD13) && !lit16(0xCC22) && !lit16(0xCC24) && !lit16(0xCC26), "RSTRIO");
    /* textes et nombres */
    memcpy(m->ram + 0x2400, "BONJOUR\x04", 8);
    vide(); vaut(0xCD1E, 0, 0x33, 0x2400, "B"); verifie(!strcmp(sortie, "\r\nBONJOUR"), "PSTRNG");
    met8(0xCC05, 3); vide(); vaut(0xCD24, 0, 0, 0x4455, "X"); verifie(ns == 5 && !memcmp(sortie, "\r\n\0\0\0", 5), "zéros après CR LF"); met8(0xCC05, 0);
    static const struct { int v, b; const char *s; } dec[] = {{0, 0, "0"}, {0, 1, "    0"}, {7, 5, "    7"}, {1234, 0, "1234"}, {1234, 0xFF, " 1234"}, {10203, 0, "10203"}, {65535, 1, "65535"}, {100, 0, "100"}, {40000, 0, "40000"}};
    for (int i = 0; i < 9; i++) { met16(0x2400, dec[i].v); vide(); vaut(0xCD39, 0, dec[i].b, 0x2400, ""); verifie(!strcmp(sortie, dec[i].s), "OUTDEC %d,%d : « %s »", dec[i].v, dec[i].b, sortie); }
    met16(0x2400, 0x9AF0); vide(); vaut(0xCD3C, 0, 1, 0x2400, "BX"); verifie(!strcmp(sortie, "9A"), "OUTHEX : %s", sortie);
    vide(); vaut(0xCD45, 0, 1, 0x2400, ""); verifie(!strcmp(sortie, "9AF0"), "OUTADR : %s", sortie);
    vaut(0xCD36, 0, 0xF0, 0x1020, "B"); verifie(m->cpu.x == 0x1110, "ADDBX");
    for (int a = 0; a < 256; a++) {
        bool bon = (a >= '0' && a <= '9') || (a >= 'A' && a <= 'Z') || (a >= 'a' && a <= 'z');
        met8(0xCC11, 0xEE);
        appelle(0xCD21, a, 5, 6, "ABX", 1);
        if (c1() == bon || lit8(0xCC11) != (bon ? 0xEE : a)) { verifie(false, "CLASS %02X", (unsigned)a); break; }
    }
    /* NXTCH */
    ligne("A   B:C");
    vaut(0xCD27, 0, 1, 2, "BX"); verifie(m->cpu.a == 'A' && !c1() && lit8(0xCC18) == 'A', "NXTCH A");
    vaut(0xCD27, 0, 1, 2, "BX"); verifie(m->cpu.a == ' ' && c1() && lit8(0xCC19) == 'A', "NXTCH espace");
    vaut(0xCD27, 0, 1, 2, "BX"); verifie(m->cpu.a == 'B', "NXTCH : un seul espace attendu");
    for (int i = 0; i < 3; i++) { vaut(0xCD27, 0, 1, 2, "BX"); verifie(m->cpu.a == ':' && lit16(0xCC14) == 0xC085, "NXTCH dépasse le séparateur"); }
    ligne(""); vaut(0xCD27, 0, 1, 2, "BX"); vaut(0xCD27, 0, 1, 2, "BX"); verifie(m->cpu.a == '\r' && lit16(0xCC14) == 0xC080, "NXTCH dépasse la fin");
    /* nombres lus */
    static const struct { int adr; const char *s; int c, trouve, x, ptr; } nb[] = {
        {0xCD42, "1A2f,3", 0, 1, 0x1A2F, 5}, {0xCD42, "12345", 0, 1, 0x2345, 5}, {0xCD42, ",5", 0, 0, 0, 1}, {0xCD42, "", 0, 0, 0, 0}, {0xCD42, "1G2 7", 1, 0, 0, 4}, {0xCD42, "FF:X", 0, 1, 0xFF, 2},
        {0xCD48, "1234 5", 0, 1, 1234, 5}, {0xCD48, "65535", 0, 1, 65535, 5}, {0xCD48, "65537", 0, 1, 1, 5}, {0xCD48, "1A", 1, 0, 0, 2}, {0xCD48, "10-20", 0, 1, 10, 3}, {0xCD48, "9  ,  8", 0, 1, 9, 6}};
    for (int i = 0; i < 12; i++) {
        ligne(nb[i].s); vaut(nb[i].adr, 0, 0, 0xEEEE, "");
        verifie(c1() == nb[i].c && (nb[i].c || (!m->cpu.b == !nb[i].trouve && m->cpu.x == nb[i].x)) && lit16(0xCC14) == 0xC080 + nb[i].ptr, "%04X « %s » : C=%d B=%d X=%04X CC14=%04X", (unsigned)nb[i].adr, nb[i].s, c1(), m->cpu.b, m->cpu.x, (unsigned)lit16(0xCC14));
    }
    /* GETFIL */
    met8(0xCC0C, 2);
    static const struct { const char *s; int lecteur; const char *nom; int ptr; } gf[] = {
        {"TOTO", 2, "TOTO\0\0\0\0\0\0\0", 4}, {"1.toto.txt,X", 1, "TOTO\0\0\0\0TXT", 11}, {"TOTO.TXT.0 X", 0, "TOTO\0\0\0\0TXT", 11}, {"TOTO.3", 3, "TOTO\0\0\0\0\0\0\0", 6}, {"A-B_9.C1:X", 2, "A-B_9\0\0\0C1\0", 8},
        {"ABCDEFGH.IJK", 2, "ABCDEFGHIJK", 12}, {"ABCDEFGHI", -1, "", 0}, {"A.BCDE", -1, "", 0}, {"1A", -1, "", 0}, {"5.A", -1, "", 0}, {"", -1, "", 0}, {"A.", -1, "", 0}, {"1.A.0", -1, "", 0}, {"A*B", -1, "", 0}, {"A.1B", -1, "", 0}, {"0.", -1, "", 0}, {"-A", -1, "", 0}};
    for (int i = 0; i < 17; i++) {
        memset(m->ram + FCB1, 0xA5, 320); ligne(gf[i].s); vaut(0xCD2D, 0, 0, FCB1, "X");
        if (gf[i].lecteur < 0) verifie(c1() && lit8(FCB1 + 1) == 21, "GETFIL accepte « %s »", gf[i].s);
        else verifie(!c1() && lit8(FCB1 + 3) == gf[i].lecteur && !memcmp(m->ram + FCB1 + 4, gf[i].nom, 11) && lit16(0xCC14) == 0xC080 + gf[i].ptr, "GETFIL « %s » : lecteur %d, %.8s, CC14 %04X", gf[i].s, lit8(FCB1 + 3), (char *)m->ram + FCB1 + 4, (unsigned)lit16(0xCC14));
    }
    met8(0xCC0C, 0);
    static const char ext[] = "BINTXTCMDBASSYSBAKSCRDATBACDIRPRTOUT";
    for (int a = 0; a < 13; a++) {
        memset(m->ram + FCB1 + 12, 0, 3); vaut(0xCD33, a, 0, FCB1, "X");
        verifie(!memcmp(m->ram + FCB1 + 12, a < 12 ? ext + 3 * a : "\0\0\0", 3), "SETEXT %d", a);
    }
    memcpy(m->ram + FCB1 + 12, "ABC", 3); vaut(0xCD33, 1, 0, FCB1, "X"); verifie(!memcmp(m->ram + FCB1 + 12, "ABC", 3), "SETEXT écrase une extension");
    /* LOAD avec décalage ; fichier ouvert en C840 */
    memset(m->ram + 0x2000, 0, 0x1100);
    ouvre(0xC840, 0, "PROG.CMD"); met16(0xCC1B, 0x1000); vaut(0xCD30, 0, 0, 0, "");
    verifie(lit8(0x3000) == 0x86 && lit8(0x3007) == 3 && !lit8(0x2000) && lit8(0xCC1D) && lit16(0xCC1E) == 0x2000 && !lit16(0xD409), "LOAD avec décalage");
    met16(0xCC1B, 0); ouvre(0xC840, 0, "SANSLAN.CMD"); vaut(0xCD30, 0, 0, 0, ""); verifie(!lit8(0xCC1D), "CC1D sans adresse de lancement");
    /* RPTERR : tous les messages, puis un numéro sans texte et un fichier de messages absent */
    static const int num[] = {1, 2, 3, 4, 7, 8, 9, 10, 11, 12, 13, 16, 18, 19, 21, 23, 24, 25, 26, 27, 28};
    for (int i = 0; i < 21; i++) { met8(FCB1 + 1, num[i]); met8(FCB1 + 3, 1); vide(); vaut(0xCD3F, 0, 0, FCB1, ""); verifie(ns > 6 && !strstr(sortie, "DISK ERROR") && lit8(0xCC20) == num[i], "message %d : %s", num[i], sortie); }
    met8(FCB1 + 1, 4); vide(); vaut(0xCD3F, 0, 0, FCB1, ""); verifie(!strcmp(sortie, "\r\nFichier introuvable"), "message 4 : %s", sortie);
    met8(FCB1 + 1, 5); vide(); vaut(0xCD3F, 0, 0, FCB1, ""); verifie(!strcmp(sortie, "\r\nDISK ERROR #5"), "message 5 : %s", sortie);
    met8(FCB1 + 1, 200); vide(); vaut(0xCD3F, 0, 0, FCB1, ""); verifie(!strcmp(sortie, "\r\nDISK ERROR #200"), "message 200 : %s", sortie);
    memcpy(m->ram + 0x2400, "ABSENT\0\0SYS", 11); met16(0xCC2D, 0x2400);
    met8(FCB1 + 1, 4); vide(); vaut(0xCD3F, 0, 0, FCB1, ""); verifie(!strcmp(sortie, "\r\nDISK ERROR #4"), "fichier de messages absent : %s", sortie);
    met16(0xCC2D, 0);
    verifie(!lit16(0xD409), "RPTERR laisse un fichier ouvert");
    /* fichier d'entrée : lu, montré, puis retour au clavier */
    ouvre(FCB1, 0, "BRUT.TXT"); met16(0xCC26, FCB1); vide(); tape("w");
    char lu[32]; int n = 0;
    do { vaut(0xCD15, 0, 1, 2, "BX"); lu[n++] = (char)m->cpu.a; } while (n < 30 && lu[n - 1] != '\r');
    verifie(n == 16 && !memcmp(lu, "ABC     D  EF G\r", 16), "fichier d'entrée : %d", n);
    verifie(strstr(sortie, "ABC     D") != NULL, "CC2F : lecture non montrée");
    vaut(0xCD15, 0, 1, 2, "BX"); verifie(m->cpu.a == '\r' && !lit16(0xCC26), "fin du fichier d'entrée");
    vaut(0xCD15, 0, 1, 2, "BX"); verifie(m->cpu.a == 'w', "retour au clavier");
    fms(FCB1, 4, 0);
    /* un $7F lu dans un fichier n'est pas une touche */
    ouvre(FCB1, 0, "SUPPR.DAT"); met16(0xCC26, FCB1);
    vaut(0xCD15, 0, 1, 2, "BX"); verifie(m->cpu.a == 'A', "fichier SUPPR");
    vaut(0xCD15, 0, 1, 2, "BX"); verifie(m->cpu.a == 0x7F, "$7F d'un fichier changé en %02X", m->cpu.a);
    vaut(0xCD15, 0, 1, 2, "BX"); verifie(m->cpu.a == 'B', "après le $7F du fichier");
    met16(0xCC26, 0); fms(FCB1, 4, 0);
    /* imprimante, octets sans effet, DDFD */
    verifie(lit8(0xCCC0) == 0x39 && lit8(0xCCE4) == 0x39 && !lit8(0xCCFC), "imprimante");
    vaut(0xCCD8, 1, 2, 3, "ABX"); vaut(0xDDFD, 1, 2, 3, "ABX");
    static const int trous[] = {0xC74C, 0xD754, 0xDDA2, 0xCC0D, 0xCC35, 0xCC3D, 0xCC41};
    for (int i = 0; i < 7; i++) met8(trous[i], 0xFF);
    commande("CAT 0:LIST LONG,1-3", 60); montre("LIBRE(S)"); montre("ligne 3");
}

static void pages(void)
{
    if (!demarre("cas.imd", NULL)) return;
    /* largeur : jamais plus de 40 caractères */
    met8(0xCC04, 40);
    commande("LIST LONG,1-60", 60);
    int col = 0, max = 0;
    for (int i = 0; i < ns; i++) { col = (uint8_t)sortie[i] < 32 ? 0 : col + 1; if (col > max) max = col; }
    verifie(max == 40, "largeur 40 : %d", max);
    met8(0xCC21, 1); vide(); for (int i = 0; i < 60; i++) vaut(0xCD18, 'x', 1, 2, "BX"); verifie(ns == 60, "CC21 : largeur appliquée"); met8(0xCC21, 0);
    met8(0xCC04, 0);
    commande("CAT", 60);
    for (int i = col = max = 0; i < ns; i++) { col = (uint8_t)sortie[i] < 32 ? 0 : col + 1; if (col > max) max = col; }
    verifie(max <= 39, "CAT : ligne de %d caractères", max);
    /* le moniteur ne retient une touche que si on l'interroge : aussi en cours de ligne */
    sondages = 0; for (int i = 0; i < 80; i++) vaut(0xCD18, 'x', 1, 2, "BX"); verifie(sondages >= 20, "clavier interrogé %d fois en 80 caractères", sondages); commande("", 5);
    /* pages de 10 lignes, attente, deux lignes blanches */
    met8(0xCC03, 10); met8(0xCC08, 2); met8(0xCC09, 0);
    vide(); tape("LIST LONG,1-30\n");
    verifie(cours(30) == ATTENTE && !strstr(sortie, "+++") && strstr(sortie, "ligne 10") && !strstr(sortie, "ligne 11"), "page : %s", sortie);
    tape("\x1B"); vide();
    verifie(cours(30) == ATTENTE && !strncmp(sortie, "\r\n\r\n\r\nligne 11", 14) && !strstr(sortie, "ligne 21"), "page suivante : %s", sortie);
    tape("\n"); vide();
    verifie(cours(30) == ATTENTE && !strcmp(sortie, "\r\n+++"), "Ret n'abandonne pas : %s", sortie);
    met8(0xCC09, 0xFF); commande("LIST LONG,1-30", 60); montre("ligne 30");
    met8(0xCC03, 0); met8(0xCC08, 0);
    /* touche d'arrêt */
    vide(); tape("LIST LONG\n\x1B");
    verifie(cours(30) == ATTENTE && !strstr(sortie, "+++"), "arrêt sans effet"); int avant = ns;
    tape("xy"); verifie(cours(5) == ATTENTE && ns == avant, "une autre touche relance");
    tape("\x1B\x1B"); verifie(cours(5) == ATTENTE && ns > avant && !strstr(sortie, "+++"), "la touche d'arrêt ne relance pas");
    met8(0xCC11, ':'); tape("\n"); verifie(cours(5) == ATTENTE && !strcmp(sortie + ns - 3, "+++") && !lit8(0xCC11), "abandon");
    verifie(!lit16(0xD409), "fichier resté ouvert après un abandon");
    vide(); tape("LIST LONG,1-3\nDATE\n");
    verifie(cours(60) == ATTENTE && strstr(sortie, "ligne 3") && strstr(sortie, "DATE INCONNUE"), "frappe d'avance perdue : %s", sortie);
}

static void commandes(void)
{
    if (!demarre("cas.imd", "simple.imd")) return;
    commande("CAT", 60);
    montre("LECTEUR 0 SQDOS  NUMERO 1"); montre("SQDOS.SYS "); montre("PETIT.BIN      5 WD"); montre("VIDE.TXT       0"); tait("CACHE"); tait("EFFACE"); tait("SIMPLE");
    commande("CAT 1", 60); montre("LECTEUR 1 SIMPLE  NUMERO 2"); tait("PETIT");
    commande("CAT 0,1", 60); montre("LECTEUR 0"); montre("LECTEUR 1");
    commande("cat p,.TXT", 60); montre("PETIT.BIN"); montre("PROG.CMD"); montre("LONG.TXT"); tait("SQDOS.SYS"); montre("6 FICHIER(S)");
    commande("CAT 1 D.DA", 60); montre("DIRECT.DAT   102"); montre("1 FICHIER(S)");
    commande("CAT 5", 60); montre("INCORRECT"); commande("CAT 0A", 60); montre("INCORRECT"); commande("CAT ABCDEFGHI", 60); montre("INCORRECT");
    commande("LIST LONG,2-4", 60); montre("\r\nligne 2 "); montre("\r\nligne 4 "); tait("ligne 1 "); tait("ligne 5");
    commande("LIST LONG,298", 60); montre("ligne 298"); montre("ligne 300"); tait("ligne 297");
    commande("LIST LONG,-2,+N", 60); montre("    1 ligne 1"); montre("    2 ligne 2"); tait("ligne 3");
    commande("LIST LONG +N 9-10", 60); montre("   10 ligne 10"); tait("ligne 11");
    commande("LIST BRUT", 60); montre("\r\nABC     D  EF G\r\n+++");
    commande("LIST VIDE", 60); montre("LIST VIDE\r\r\n+++");
    commande("LIST LONG,X", 60); montre("INCORRECT"); commande("LIST", 60); montre("Nom de fichier incorrect");
    commande("LIST 1.LONG,1-1", 60); montre("ligne 1");
    commande("LIST LONG,1-1:LIST LONG,3-3", 60); montre("ligne 1"); montre("ligne 3");
    /* tout LONG, comparé au texte de départ */
    met8(0xCC21, 1); commande("LIST LONG", 200); met8(0xCC21, 0);
    static char attendu[60000]; int k = 0;
    for (const char *p = texte; *p; p++) { if (p == texte || p[-1] == '\r') { attendu[k++] = '\r'; attendu[k++] = '\n'; } if (*p != '\r') attendu[k++] = *p; }
    attendu[k] = 0; montre(attendu);
    commande("DATE 7,14,89", 60); montre("14 JUILLET 89"); verifie(lit8(0xCC0E) == 7 && lit8(0xCC0F) == 14 && lit8(0xCC10) == 89, "DATE");
    verifie(!memcmp(m->ram + 0xEFE2, "14/07/89\x04", 9), "DATE ne prévient pas le moniteur");
    commande("DATE 12 1 5", 60); montre("1 DECEMBRE 05"); commande("DATE", 60); montre("1 DECEMBRE 05");
    static const char *const faux[] = {"DATE 13,1,85", "DATE 0,1,85", "DATE 2,29,85", "DATE 4,31,85", "DATE 1,0,85", "DATE 1,1", "DATE 1,1,100", "DATE A", "DATE 257,1,85"};
    for (int i = 0; i < 9; i++) { commande(faux[i], 60); montre("MOIS,JOUR,ANNEE"); verifie(lit8(0xCC0E) == 12 && lit8(0xCC0F) == 1 && lit8(0xCC10) == 5, "%s : date changée", faux[i]); }
    commande("ASN", 60); montre("(W) : 0"); montre("(S) : 0");
    commande("ASN W=1", 60); montre("(W) : 1"); verifie(lit8(0xCC0C) == 1 && !lit8(0xCC0B), "ASN W=1");
    commande("LIST LONG,1-1", 60); montre("ligne 1"); commande("CAT", 60); montre("LECTEUR 1");
    commande("ASN S=A,W=a", 60); montre("(W) : TOUS"); montre("(S) : TOUS"); verifie(lit16(0xCC0B) == 0xFFFF, "ASN tous");
    commande("CAT .DAT", 60); montre("LECTEUR 0"); montre("LECTEUR 1");
    commande("LIST PETIT.BIN,1-1", 60); tait("introuvable");
    static const char *const asn[] = {"ASN W=4", "ASN X=1", "ASN W", "ASN W=12", "ASN W1", "ASN W=1,S=9"};
    for (int i = 0; i < 6; i++) { commande(asn[i], 60); montre("ASN :"); verifie(lit16(0xCC0B) == 0xFFFF, "%s : réglage changé", asn[i]); }
    commande("ASN W=0 S=0", 60); verifie(!lit16(0xCC0B), "ASN avec un espace");
    commande("VERSION CAT", 60); montre("VERSION 1"); commande("VERSION PETIT.BIN", 60); montre("PAS D'OCTET"); commande("VERSION RIEN", 60); montre("introuvable");
    commande("VERSION SANSLAN", 60); montre("PAS D'OCTET"); commande("VERSION", 60); montre("incorrect");
    commande("JUMP", 5); montre("ATTENDUE"); commande("JUMP XYZ", 5); montre("ATTENDUE");
    static const char *const noms[] = {"CAT", "LIST", "JUMP", "DATE", "ASN", "VERSION"};
    for (int i = 0; i < 6; i++) {                             /* forme : à C100, BRA, version, jamais au-delà de C6FF, lancement en C100 */
        char p[512]; uint8_t d[2048]; snprintf(p, sizeof p, "%s/%s.CMD", dossier, noms[i]);
        FILE *f = fopen(p, "rb"); int n = f ? (int)fread(d, 1, sizeof d, f) : 0; if (f) fclose(f);
        bool ok = n > 7 && d[0] == 2 && d[1] == 0xC1 && !d[2] && d[4] == 0x20;
        for (int j = 0; ok && j + 3 <= n; j += d[j] == 2 ? 4 + d[j + 3] : 3) ok = d[j] == 2 ? (d[j + 1] << 8 | d[j + 2]) + d[j + 3] <= 0xC700 : d[j] == 0x16 && d[j + 1] == 0xC1 && !d[j + 2];
        verifie(ok, "%s : forme de la commande", noms[i]);
    }
}

static void fichiers(void)
{
    static uint8_t d[30000];
    int e, n;
    if (!demarre("cas.imd", NULL)) return;
    /* texte et binaire, séquentiels */
    verifie(!ouvre(FCB1, 0, "LONG.TXT"), "ouverture"); verifie(!lit8(FCB1) && !lit8(FCB1 + 59) && lit8(FCB1 + 2) == 1 && lit16(0xD409) == FCB1 + 28, "état après ouverture");
    n = octets(FCB1, d, ntexte + 10, &e);
    verifie(n == ntexte && e == 8 && !memcmp(d, texte, (size_t)ntexte), "texte : %d octets sur %d, erreur %d", n, ntexte, e);
    verifie(fms(FCB1, 0, 0) == 8, "fin de fichier répétée");
    verifie(!fms(FCB1, 5, 0) && !lit8(FCB1), "retour au début"); octets(FCB1, d, 8, &e); verifie(!memcmp(d, "ligne 1 ", 8), "relecture");
    verifie(fms(FCB1, 1, 0) == 2, "double ouverture"); verifie(!fms(FCB1, 4, 0) && !lit8(FCB1 + 2) && !lit16(0xD409), "fermeture");
    verifie(fms(FCB1, 4, 0) == 13, "fermeture d'un FCB fermé"); verifie(fms(FCB1, 0, 0) == 18, "lecture d'un FCB fermé"); verifie(fms(FCB1, 5, 0) == 18, "retour au début d'un FCB fermé");
    verifie(!ouvre(FCB1, 0, "PETIT.BIN"), "ouverture"); met8(FCB1 + 59, 0xFF);
    n = octets(FCB1, d, 3000, &e); verifie(n == 1260 && e == 8 && !memcmp(d, binaire, 1260), "binaire : %d octets, erreur %d", n, e);
    fms(FCB1, 5, 0); verifie(lit8(FCB1 + 59) == 0xFF, "retour au début : binaire oublié");
    verifie(!fms(FCB1, 15, 0), "secteur suivant sans effet"); octets(FCB1, d, 3, &e); verifie(!memcmp(d, binaire, 3) && lit8(FCB1 + 34) == 7 && lit16(FCB1 + 32) == 1, "place dans le secteur");
    verifie(!fms(FCB1, 15, 0) && !fms(FCB1, 15, 0), "secteur suivant"); octets(FCB1, d, 252, &e); verifie(!memcmp(d, binaire + 252, 252) && !lit8(FCB1 + 34), "après le secteur suivant");
    octets(FCB1, d, 300, &e); verifie(lit16(FCB1 + 32) == 4, "enregistrement %d", lit16(FCB1 + 32));
    verifie(!fms(FCB1, 22, 0) && lit16(FCB1 + 32) == 3, "recul"); octets(FCB1, d, 10, &e); verifie(!memcmp(d, binaire + 504, 10), "après le recul");
    fms(FCB1, 22, 0); fms(FCB1, 22, 0); verifie(lit16(FCB1 + 32) == 1 && fms(FCB1, 22, 0) == 24, "recul avant le début");
    verifie(fms(FCB1, 21, 0) == 18, "accès direct à un fichier séquentiel");
    met8(FCB1 + 35, 0xFF); verifie(!fms(FCB1, 17, 0) && m->cpu.a == lit8(FCB1 + 64 + 255), "octet de rang 35");
    fms(FCB1, 4, 0);
    verifie(!ouvre(FCB1, 0, "BRUT.TXT"), "ouverture"); n = octets(FCB1, d, 100, &e); verifie(n == 16 && !memcmp(d, "ABC     D  EF G\r", (size_t)n), "espaces serrés : %d « %.16s »", n, d); fms(FCB1, 4, 0);
    verifie(!ouvre(FCB1, 0, "VIDE.TXT") && fms(FCB1, 0, 0) == 8, "fichier vide"); fms(FCB1, 4, 0);
    verifie(ouvre(FCB1, 0, "ABSENT.TXT") == 4 && !lit16(0xD409), "absent"); verifie(ouvre(FCB1, 0, "EFFACE.BIN") == 4, "fichier effacé retrouvé"); verifie(ouvre(FCB1, 0, "") == 21, "sans nom");
    verifie(!memcmp(m->ram + FCB1 + 4, "\0", 1), "nom changé");
    static const int absents[] = {3, 7, 2};
    for (int i = 0; i < 3; i++) { e = ouvre(FCB1, absents[i], "LONG.TXT"); verifie(e == 16, "lecteur %d : erreur %d", absents[i], e); }
    /* accès direct */
    verifie(!ouvre(FCB1, 0, "DIRECT.DAT") && !lit16(FCB1 + 32), "ouverture directe"); met8(FCB1 + 59, 0xFF);
    octets(FCB1, d, 300, &e); verifie(!memcmp(d, binaire, 300), "le séquentiel ne passe pas la carte");
    static const int rangs[] = {1, 100, 50, 17, 2, 99, 33, 32, 34, 1};
    for (int i = 0; i < 10; i++) { met16(FCB1 + 32, rangs[i]); e = fms(FCB1, 21, 0); int f; octets(FCB1, d, 252, &f); verifie(!e && !f && !memcmp(d, binaire + (rangs[i] - 1) * 252, 252), "enregistrement %d : erreur %d", rangs[i], e); }
    met16(FCB1 + 32, 101); verifie(fms(FCB1, 21, 0) == 24, "au-delà de la fin"); met16(FCB1 + 32, 5000); verifie(fms(FCB1, 21, 0) == 24, "très au-delà");
    met16(FCB1 + 32, 0); verifie(!fms(FCB1, 21, 0) && lit16(FCB1 + 30) == lit16(FCB1 + 17) && !lit16(FCB1 + 66), "enregistrement 0 : la carte");
    met16(FCB1 + 32, 40); fms(FCB1, 21, 0); verifie(!fms(FCB1, 22, 0) && lit16(FCB1 + 66) == 39, "recul direct");
    /* plusieurs fichiers ouverts, fermés dans le désordre */
    ouvre(FCB2, 0, "LONG.TXT"); ouvre(FCB3, 0, "PETIT.BIN"); fms(FCB2, 4, 0); verifie(fms(FCB2, 4, 0) == 13 && lit16(0xD409) == FCB3 + 28 && lit16(FCB3 + 28) == FCB1 + 28, "chaîne des FCB");
    vaut(0xD403, 0, 0, 0, ""); verifie(z1() && !lit16(0xD409) && !lit8(FCB1 + 2) && !lit8(FCB3 + 2), "tout fermer");
    ouvre(FCB1, 0, "LONG.TXT"); memset(m->ram + FCB1, 0, 320); vaut(0xD403, 0, 0, 0, ""); verifie(z1() && !lit16(0xD409), "FCB recouvert dans la chaîne");
    /* répertoire */
    nomme(FCB1, 0, ""); verifie(!fms(FCB1, 6, 0), "ouvre le répertoire");
    int noms = 0, effaces = 0, libres = 0;
    while (!(e = fms(FCB1, 7, 0)) && noms + effaces + libres < 1000) {
        int c = lit8(FCB1 + 4); if (!c) libres++; else if (c & 0x80) effaces++; else noms++;
        if (!memcmp(m->ram + FCB1 + 4, "PETIT\0\0\0BIN", 11)) verifie(!lit8(FCB1 + 47) && lit8(FCB1 + 48) == 6 && lit8(FCB1 + 49) == 16 + 24 * ((noms + effaces - 1) % 10) && lit16(FCB1 + 21) == 5 && lit8(FCB1 + 15) == 0xC0, "place de l'entrée %d,%d,%d", lit8(FCB1 + 47), lit8(FCB1 + 48), lit8(FCB1 + 49));
    }
    verifie(e == 8 && noms == 20 && effaces == 1 && noms + effaces + libres == 160, "répertoire : %d, %d, %d, erreur %d", noms, effaces, libres, e);
    verifie(!lit16(0xD409), "le répertoire entre dans la chaîne");
    verifie(!fms(FCB1, 16, 0) && !memcmp(m->ram + FCB1 + 80, "SQDOS\0", 6) && lit8(FCB1 + 64 + 39) == 32, "SIR");
    nomme(FCB1, 0, ""); met16(FCB1 + 30, 3); verifie(!fms(FCB1, 9, 0) && lit8(FCB1 + 64 + 38) == 39, "secteur désigné");
    met8(FCB1 + 3, 0xFF); verifie(!fms(FCB1, 20, 0) && !lit8(FCB1 + 3) && !c1(), "lecteur suivant : 0"); verifie(!fms(FCB1, 20, 0) && lit8(FCB1 + 3) == 1, "lecteur suivant : 1"); verifie(fms(FCB1, 20, 0) == 16 && c1() && lit8(FCB1 + 3) == 1, "lecteur suivant : fini");
    /* pas encore écrites, ou inconnues */
    static const int non[] = {2, 3, 8, 10, 11, 12, 13, 14, 18, 19, 23, 24, 128, 255};
    for (int i = 0; i < 14; i++) { nomme(FCB1, 0, "NEUF.TXT"); met16(FCB1 + 30, 0x0101); verifie(fms(FCB1, non[i], 'x') == 1, "fonction %d : erreur %d", non[i], lit8(FCB1 + 1)); }
    met8(FCB1 + 2, 2); verifie(fms(FCB1, 0, 'x') == 1, "écriture d'un octet");
    vaut(0xD400, 0, 0, 0, ""); verifie(!lit16(0xD409) && !lit16(0xD40B) && lit8(0xD435), "D400");
}

static void formats(void)
{
    static const struct { const char *nom; int spt; } f[] = {{"simple.imd", 20}, {"uneface.imd", 16}, {"simple1.imd", 10}, {"morceaux.imd", 32}, {"p80.imd", 32}};
    static uint8_t d[30000];
    int e;
    for (int i = 0; i < 5; i++) {
        if (!demarre(f[i].nom, NULL)) continue;
        commande("CAT", 60); montre("6 FICHIER(S)");
        ouvre(FCB1, 0, "LONG.TXT"); int n = octets(FCB1, d, ntexte + 1, &e); verifie(n == ntexte && e == 8 && !memcmp(d, texte, (size_t)ntexte), "%s : LONG.TXT, %d octets, erreur %d", f[i].nom, n, e); fms(FCB1, 4, 0);
        ouvre(FCB1, 0, "DIRECT.DAT"); met8(FCB1 + 59, 0xFF);
        for (int r = 100; r >= 1; r -= 3) { met16(FCB1 + 32, r); e = fms(FCB1, 21, 0); if (e || memcmp(m->ram + FCB1 + 68, binaire + (r - 1) * 252, 252)) { verifie(false, "%s : enregistrement %d, erreur %d", f[i].nom, r, e); break; } }
        met16(FCB1 + 32, 101); verifie(fms(FCB1, 21, 0) == 24, "%s : au-delà de la fin", f[i].nom); fms(FCB1, 4, 0);
        fms(FCB1, 16, 0); verifie(lit8(FCB1 + 64 + 39) == f[i].spt, "%s : %d secteurs par piste", f[i].nom, lit8(FCB1 + 64 + 39));
    }
    /* disquette changée entre deux commandes, dans les deux sens */
    if (!demarre("cas.imd", NULL)) return;
    static const char *const suite[] = {"simple.imd", "cas.imd", "simple1.imd", "uneface.imd", "cas.imd"};
    for (int i = 0; i < 5; i++) { insere(0, suite[i]); uint64_t t = m->cycles; commande("LIST LONG,1-2", 60); montre("ligne 2"); verifie(chrono(t) < 6, "%s : %.1f s après le changement", suite[i], chrono(t)); }
    /* accès au secteur sans avoir lu le SIR : l'autre densité est essayée */
    insere(0, "simple.imd"); nomme(FCB1, 0, "");
    vaut(0xDE0C, 0, 0, FCB1, "X"); verifie(z1() && !c1(), "DE0C");
    vaut(0xDE00, 10, 7, 0x3800, "X"); verifie(z1() && !m->cpu.b && !memcmp(m->ram + 0x3800, m->fdc.disk[0]->t[10][0]->s[8].data, 256), "autre densité non essayée, B=%02X", m->cpu.b);
}

static void defauts(void)
{
    static uint8_t d[30000];
    int e; uint64_t t;
    if (!demarre("boucle.imd", NULL)) return;
    ouvre(FCB1, 0, "LONG.TXT"); int n = octets(FCB1, d, (int)sizeof d, &e); verifie(e == 25 && n >= ntexte, "fichier en boucle : %d octets, erreur %d", n, e); fms(FCB1, 4, 0);
    met8(0xCC21, 1); commande("LIST LONG", 200); montre("num");
    if (!demarre("repertoire.imd", NULL)) return;
    t = m->cycles; verifie(ouvre(FCB1, 0, "ABSENT.TXT") == 4, "absent : la première entrée jamais servie arrête la recherche");
    nomme(FCB1, 0, ""); fms(FCB1, 6, 0); n = 0; while (!(e = fms(FCB1, 7, 0)) && n < 2000) n++; verifie(e == 25 && n < 200, "répertoire en boucle : %d entrées, erreur %d", n, e);
    commande("CAT", 60); montre("LIBRE(S)"); verifie(chrono(t) < 60, "répertoire en boucle : %.0f s", chrono(t));
    insere(1, "plein.imd"); verifie(ouvre(FCB1, 1, "ABSENT.TXT") == 25, "recherche dans un répertoire en boucle : erreur %d", lit8(FCB1 + 1));
    verifie(!ouvre(FCB1, 1, "F40"), "fichier d'un répertoire en boucle");
    commande("CAT 1", 60); montre("F40"); montre("mal num");
    if (!demarre("numero.imd", NULL)) return;
    ouvre(FCB1, 0, "PETIT.BIN"); met8(FCB1 + 59, 0xFF); n = octets(FCB1, d, 2000, &e); verifie(n == 1008 && e == 25, "mauvais numéro : %d octets, erreur %d", n, e); fms(FCB1, 4, 0);
    /* secteur illisible : le second de PETIT.BIN */
    ouvre(FCB1, 0, "DIRECT.DAT"); met16(FCB1 + 32, 5); fms(FCB1, 21, 0); int p = lit8(FCB1 + 30), s = lit8(FCB1 + 31); fms(FCB1, 4, 0);
    char c[600]; snprintf(c, sizeof c, "cp %s/essais/cas.imd %s/essais/illisible.imd", dossier, dossier); if (system(c)) exit(2);
    disque("defaut illisible.imd illisible %d %d", p, s);
    if (!demarre("illisible.imd", NULL)) return;
    ouvre(FCB1, 0, "DIRECT.DAT"); met16(FCB1 + 32, 5); t = m->cycles; verifie(fms(FCB1, 21, 0) == 9, "secteur illisible : erreur %d", lit8(FCB1 + 1)); verifie(chrono(t) < 20, "secteur illisible : %.1f s", chrono(t));
    met16(FCB1 + 32, 6); verifie(!fms(FCB1, 21, 0), "secteur suivant perdu"); fms(FCB1, 4, 0);
    nomme(FCB1, 0, ""); vaut(0xDE0C, 0, 0, FCB1, "X"); vaut(0xDE00, p, s, 0x3800, "X"); verifie(!z1() && !c1() && m->cpu.b & 8, "DE00 : état %02X", m->cpu.b);
    vaut(0xDE00, 1, 60, 0x3800, "X"); verifie(!z1() && !c1() && m->cpu.b & 0x10, "DE00, introuvable : état %02X", m->cpu.b);
    nomme(FCB1, 0, ""); met16(FCB1 + 30, 0x3C01); t = m->cycles; verifie(fms(FCB1, 9, 0) == 9, "piste absente"); verifie(chrono(t) < 25, "piste absente : %.1f s", chrono(t));
    /* lecteur vide */
    t = m->cycles; verifie(ouvre(FCB1, 1, "LONG.TXT") == 16 && chrono(t) < 10, "lecteur vide : erreur %d en %.1f s", lit8(FCB1 + 1), chrono(t));
    static const char *const vides[] = {"CAT 1", "LIST 1.LONG", "1.CAT", "GET 1.A"};
    for (int i = 0; i < 4; i++) { t = m->cycles; commande(vides[i], 60); montre("absent ou vide"); verifie(chrono(t) < 10, "%s : %.1f s", vides[i], chrono(t)); }
    insere(0, NULL); t = m->cycles; commande("CAT", 60); montre("DISK ERROR #16"); verifie(chrono(t) < 10, "lecteur 0 vidé : %.1f s", chrono(t));
    insere(0, "cas.imd"); commande("CAT", 60); montre("LIBRE(S)");
    /* recherche partout avec le lecteur 1 vide */
    verifie(!ouvre(FCB1, 0xFF, "LONG.TXT") && !lit8(FCB1 + 3), "partout : trouvé en 0"); fms(FCB1, 4, 0); verifie(ouvre(FCB1, 0xFF, "ABSENT.TXT") == 4 && lit8(FCB1 + 3) == 0xFF, "partout : introuvable");
    /* accès aux disques, autres entrées */
    nomme(FCB1, 1, ""); vaut(0xDE0F, 0, 0, FCB1, "X"); verifie(z1() && !c1(), "lecteur 1 toujours prêt"); met8(FCB1 + 3, 3); vaut(0xDE12, 0, 0, FCB1, "X"); verifie(!z1() && c1(), "lecteur 3 prêt");
    vaut(0xDE09, 0, 0, FCB1, "X"); verifie(!z1() && c1() && m->cpu.b == 0x0F, "DE09 : lecteur 3"); met8(FCB1 + 3, 0); vaut(0xDE09, 0, 0, FCB1, "X"); verifie(z1() && !c1() && !m->fdc.head[0], "DE09");
    static const uint8_t repere[4] = {0x5A, 0xA5, 0x5A, 0xA5}; memcpy(m->ram + 0x3800, repere, 4);
    vaut(0xDE03, 5, 5, 0x3800, "X"); verifie(!z1() && m->cpu.b, "DE03"); vaut(0xDE06, 0, 0, 0, "X"); verifie(!z1() && m->cpu.b, "DE06");
}

static void deux(void)
{
    static uint8_t a[30000], b[30000];
    int e = 0, f = 0, na = 0, nb = 0;
    if (!demarre("cas.imd", "deux.imd")) return;
    verifie(!ouvre(FCB1, 0, "LONG.TXT") && !ouvre(FCB2, 1, "PETIT.BIN"), "ouvertures"); met8(FCB2 + 59, 0xFF);
    while (!e || !f) { if (!e) na += octets(FCB1, a + na, 97, &e); if (!f) nb += octets(FCB2, b + nb, 301, &f); }
    verifie(na == ntexte && e == 8 && !memcmp(a, texte, (size_t)na), "lecteur 0 : %d octets, erreur %d", na, e);
    verifie(nb == 25200 && f == 8 && !memcmp(b, binaire, 25200), "lecteur 1 : %d octets, erreur %d", nb, f);
    vaut(0xD403, 0, 0, 0, ""); verifie(z1() && !lit16(0xD409), "fermeture des deux");
}

static void images(int n)
{
    while (n--) { type_tick(m); uint64_t fin = m->cycles + FRAME_CYCLES; while (m->cycles < fin) pas(); }
}
static void appuie(int rangee, int bit, int duree) { key_set(m, rangee, bit, true); images(duree); key_set(m, rangee, bit, false); }

/* Échap jusqu'à l'arrêt : le moniteur ne voit pas une touche enfoncée pendant une lecture de disquette, on insiste comme une personne */
static bool suspend(void)
{
    for (int k = 0; k < 4; k++) { appuie(2, 1, 15); images(200); int n = ns; images(150); if (ns == n) return true; }
    return false;
}

/* Avec les vraies touches : l'écran doit revenir au point près à ce qu'il était avant la frappe, curseur compris */
static void efface_ecran(const char *ou, const char *texte_tape, int fois, int en_trop)
{
    static uint8_t avant[sizeof m->gdp.vram];
    images(20); memcpy(avant, m->gdp.vram, sizeof avant);
    squale_type(m, texte_tape); images(8 * (int)strlen(texte_tape) + 20);
    verifie(memcmp(avant, m->gdp.vram, sizeof avant) != 0, "%s : rien de tapé", ou);
    for (int i = 0; i < fois + en_trop; i++) { if (i % 2) appuie(5, 7, 5); else appuie(1, 6, 5); images(8); }   /* effacement, flèche gauche */
    verifie(!memcmp(avant, m->gdp.vram, sizeof avant), "%s : l'écran garde une trace après %d effacements", ou, fois + en_trop);
}

static void clavier(void)                                     /* de bout en bout, avec la matrice du clavier et le moniteur */
{
    if (!demarre("cas.imd", NULL)) return;
    vrai_clavier = true; vide();
    squale_type(m, "date 7,14,89\n");
    for (int i = 0; i < 600 && !strstr(sortie, "89\r\n+++"); i++) images(1);
    montre("14 JUILLET 89");
    vide(); squale_type(m, "list long\n");
    images(400); verifie(strstr(sortie, "ligne 5 ") != NULL, "LIST au vrai clavier : %.100s", sortie);
    verifie(suspend(), "Échap n'arrête pas l'affichage"); tait("+++");
    int n = ns; appuie(2, 1, 15); images(150); verifie(ns > n, "Échap ne relance pas l'affichage");
    verifie(suspend(), "second Échap sans effet");
    appuie(2, 7, 5); images(100); verifie(!strcmp(sortie + ns - 3, "+++"), "Ret n'abandonne pas");
    /* le vrai moniteur : MON, retour par G, puis redémarrage par D, qui garde la date */
    vide(); squale_type(m, "mon\n"); images(100); verifie(!strstr(sortie, "+++") && m->cpu.pc >= 0xF000, "MON ne mène pas au moniteur");
    squale_type(m, "gcd03"); images(120); montre("+++");
    vide(); squale_type(m, "mon\n"); images(100); 
    vide(); squale_type(m, "d"); images(400); montre("SQDOS 2026.1"); squale_type(m, "\n"); images(100); montre("+++");
    verifie(lit8(0xCC0E) == 7 && lit8(0xCC0F) == 14 && lit8(0xCC10) == 89, "date perdue au redémarrage");
    /* effacement à l'invite puis à la date, et entrée du moniteur par D3F3 */
    efface_ecran("invite", "abc", 3, 0); efface_ecran("invite", "abc", 3, 4);
    vide(); squale_type(m, "datx"); images(50); appuie(1, 6, 5); images(8); squale_type(m, "e\n"); images(200); montre("14 JUILLET 89");
    vide(); squale_type(m, "datx"); images(50); appuie(5, 7, 5); images(8); squale_type(m, "e\n"); images(200); montre("14 JUILLET 89");
    m->cpu.pc = (uint16_t)lit16(0xD3F3); images(100); verifie(m->cpu.pc >= 0xF000, "D3F3 ne mène pas au moniteur");
    vide(); squale_type(m, "d"); images(400); montre("JJ/MM/AA");
    efface_ecran("date", "31/1", 4, 3);
    squale_type(m, "25/12/27"); images(90); appuie(1, 6, 5); images(8); squale_type(m, "6\n"); images(200); montre("+++");
    verifie(lit8(0xCC0E) == 12 && lit8(0xCC0F) == 25 && lit8(0xCC10) == 26, "date corrigée au vrai clavier : %d %d %d", lit8(0xCC0E), lit8(0xCC0F), lit8(0xCC10));
    vrai_clavier = false;
}

int main(int argc, char **argv)
{
    static const struct { const char *nom; void (*f)(void); } groupes[] = {
        {"demarrage", demarrage}, {"interprete", interprete}, {"saisie", saisie}, {"entrees", entrees}, {"pages", pages}, {"commandes", commandes},
        {"fichiers", fichiers}, {"formats", formats}, {"defauts", defauts}, {"deux", deux}, {"clavier", clavier}};
    if (argc < 2) { fprintf(stderr, "essai_dos DOSSIER [groupe]\n"); return 2; }
    setvbuf(stdout, NULL, _IOLBF, 0);
    dossier = argv[1];
    prepare();
    for (size_t i = 0; i < sizeof groupes / sizeof *groupes; i++) {
        if (argc > 2 && strcmp(argv[2], groupes[i].nom)) continue;
        groupe = groupes[i].nom;
        int e = essais, r = ratés;
        groupes[i].f();
        eteint();
        printf("%-12s %5d contrôles, %d ratés\n", groupe, essais - e, ratés - r);
    }
    printf("%d contrôles, %d ratés\n", essais, ratés);
    return ratés != 0 || !essais;
}
