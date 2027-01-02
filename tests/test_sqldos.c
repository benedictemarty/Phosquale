/* SPDX-License-Identifier: EUPL-1.2 */
/* Auteur : bmarty */
/* Essais du système sur l'émulateur : essai_dos DOSSIER [groupe | rapide]. DOSSIER contient les fichiers construits (systeme.imd, disque, *.CMD).
 * L'écran est relevé aux appels SWI 01 et 40 ; les touches sont fournies aux appels SWI 00 et 03, sauf dans l'essai du vrai clavier.
 * Rend 0 si tout passe. Toutes les disquettes sont faites par disque.c. */
#include "config.h"
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <arpa/inet.h>
#include <signal.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

enum { ATTENTE = 1, MONITEUR, RETOUR, TROP_LONG, COUPURE };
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
static bool permis;                                           /* écrire sur les disquettes est prévu */
static bool arretee;                                          /* elle l'est */
static bool mauvaise[128];                                    /* pistes où toute lecture échoue */
static int rate;                                              /* relectures à faire échouer */
static int muet;                                              /* fonction 11, bit 7 de B à 1 : 1, X et Y restent ; 2, ils valent $FFFF ; 3, 0 */
static int inversions;                                        /* changements de densité demandés */
static int coupe_a;                                           /* non nul : arrêter la machine avant cette écriture */
static const char *groupe = "";
static bool reseau_reel;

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
        if (n == 0x15 || n == 0x17) { ecritures++; if (ecritures == coupe_a) { arretee = true; return COUPURE; } }
        if (n == 0x14 && mauvaise[c->a & 127] && m->fdc.drive == 1) { c->b = 8; c->cc &= (uint8_t)~CC_Z; c->pc += 2; return 0; }
        if (n == 0x16 && rate) { rate--; c->b = 8; c->cc &= (uint8_t)~CC_Z; c->pc += 2; return 0; }
        if (n == 0x03) sondages++;
        if (n == 0x11 && !(c->b & 0x80)) inversions++;
        else if (n == 0x11 && muet) {
            uint16_t x = c->x, y = c->y;
            do { m->audio_len = 0; squale_step(m); } while (c->pc != (uint16_t)(pc + 2));
            c->x = muet == 1 ? x : muet == 2 ? 0xFFFF : 0;
            c->y = muet == 1 ? y : c->x;
            return 0;
        }
        if (n == 0x17 && muet) {                              /* le moniteur d'origine choisit la face d'après B, pas d'après l'image */
            const bool face = c->b > (c->a ? 16 : 10);
            do { m->audio_len = 0; squale_step(m); m->fdc.side = face; } while (c->pc != (uint16_t)(pc + 2));
            if (c->cc & CC_Z) c->b = 0;
            return 0;
        }
        if (!vrai_clavier) {
            if (n == 0x09) return MONITEUR;
            if (n == 0x00) { if (it == nt) return ATTENTE; c->a = (uint8_t)touches[it++]; c->pc += 2; return 0; }
            if (n == 0x03) { c->cc = (uint8_t)(it == nt ? c->cc | CC_Z : c->cc & ~CC_Z); c->pc += 2; return 0; }
            if (n == 0x43) { if (it) touches[--it] = (char)c->a; c->pc += 2; return 0; }
        }
    }
    m->audio_len = 0;
    squale_step(m);
    static int tours;
    if (reseau_reel && m->wifi && pc >= 0xE5C0 && pc < 0xE600 && !(wifi_peek(m->wifi, 0) & 1) && !(++tours & 511)) usleep(60);   /* le pilote attend un octet : la machine va plus vite que le serveur */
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
        verifie(permis || !m->fdc.disk[lecteur]->dirty, "disquette %d modifiée", lecteur);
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
    verifie(permis || !ecritures, "%d écritures demandées au moniteur", ecritures);
    verifie(!m->cpu.illegal, "code inconnu du 6809");
    ecritures = coupe_a = rate = 0; arretee = false;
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
    if (arretee) return COUPURE;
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

/* ---------- écriture ---------- */

static void sauve(int lecteur, const char *image)             /* la disquette telle qu'elle est maintenant */
{
    char p[512];
    snprintf(p, sizeof p, "%s/essais/%s", dossier, image);
    if (!disk_save(m->fdc.disk[lecteur], p)) { perror(p); exit(2); }
}

static bool controle(int lecteur, const char *ou, bool coupure)    /* contrôle complet par disque.c */
{
    char c[1100], l[256], dit[512] = "";
    sauve(lecteur, "controle.imd");
    snprintf(c, sizeof c, "%s/disque controler %s/essais/controle.imd%s", dossier, dossier, coupure ? " -c" : "");
    FILE *f = popen(c, "r");
    while (f && fgets(l, sizeof l, f)) if (strlen(dit) + strlen(l) < sizeof dit) strcat(dit, l);
    return verifie(f && !pclose(f), "%s, lecteur %d : %s", ou, lecteur, dit);
}

typedef struct { char nom[13]; int secteurs, prot, direct, j, mo, an; unsigned somme; } fiche_t;
static int fiches(int lecteur, fiche_t *t, int max)           /* les fichiers, lus par disque.c */
{
    char c[1100]; int n = 0;
    sauve(lecteur, "controle.imd");
    snprintf(c, sizeof c, "%s/disque sommes %s/essais/controle.imd", dossier, dossier);
    FILE *f = popen(c, "r");
    if (!f) exit(2);
    while (n < max && fscanf(f, "%12s %d %x %x %d %d/%d/%d", t[n].nom, &t[n].secteurs, &t[n].somme, (unsigned *)&t[n].prot, &t[n].direct, &t[n].mo, &t[n].j, &t[n].an) == 8) n++;
    pclose(f);
    return n;
}
static const fiche_t *fiche(const fiche_t *t, int n, const char *nom) { for (int i = 0; i < n; i++) if (!strcmp(t[i].nom, nom)) return t + i; return NULL; }
static bool pareille(const fiche_t *a, const fiche_t *b) { return a && b && a->secteurs == b->secteurs && a->prot == b->prot && a->direct == b->direct && a->somme == b->somme && a->j == b->j && a->mo == b->mo && a->an == b->an; }
static unsigned somme(const uint8_t *d, int n)                /* comme disque.c : complété par des zéros jusqu'au secteur */
{
    unsigned s = 0xFFFFFFFF;
    for (int i = 0; i < (n + 251) / 252 * 252; i++) { s ^= i < n ? d[i] : 0; for (int z = 0; z < 8; z++) s = s >> 1 ^ (s & 1 ? 0xEDB88320 : 0); }
    return ~s;
}

static int cree(int fcb, int lecteur, const char *nom, int genre)   /* genre : 0 texte, 1 binaire, 2 direct */
{
    nomme(fcb, lecteur, nom);
    int e = fms(fcb, 2, 0);
    if (!e && genre) met8(fcb + 59, 0xFF);
    if (!e && genre == 2) met8(fcb + 23, 1);
    return e;
}
static int ecrit(int fcb, const uint8_t *d, int n)            /* rend l'erreur */
{
    for (int i = 0; i < n; i++) { int e = fms(fcb, 0, d[i]); if (e) return e; }
    return 0;
}
static void renomme(int fcb, const char *nom)
{
    for (int i = 0; i < 11; i++) met8(fcb + 53 + i, 0);
    for (int i = 0, k = 53; nom[i]; i++) if (nom[i] == '.') k = 61; else met8(fcb + k++, nom[i]);
}
static void copie_image(const char *de, const char *vers)
{
    char c[1100];
    snprintf(c, sizeof c, "cp %s/essais/%s %s/essais/%s", dossier, de, dossier, vers);
    if (system(c)) exit(2);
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
    /* range « DATE:PROG » en C080, y met CC14, appelle DOCMND, puis range B en $2FF1 et revient */
    static const uint8_t double_[] = {2, 0x24, 0, 32, 0x8E, 0x24, 0x20, 0x10, 0x8E, 0xC0, 0x80, 0xA6, 0x80, 0xA7, 0xA0, 0x81, 0x0D, 0x26, 0xF8, 0x10, 0x8E, 0xC0, 0x80, 0x10, 0xBF, 0xCC, 0x14, 0xBD, 0xCD, 0x4B, 0xF7, 0x2F, 0xF1, 0x7E, 0xCD, 3,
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
        disque("ajouter %s -b ../SQLDOS.SYS SQLDOS.SYS", formats[i].nom);
        disque("ajouter %s -e ../erreurs.txt ERRORS.SYS", formats[i].nom);
        disque("ajouter %s -b ../CAT.CMD CAT.CMD", formats[i].nom);
        disque("ajouter %s -b ../LIST.CMD LIST.CMD", formats[i].nom);
        disque("ajouter %s -t long.txt LONG.TXT", formats[i].nom);
        disque("ajouter %s -d donnees DIRECT.DAT", formats[i].nom);
        disque("amorce %s ../amorce.bin SQLDOS.SYS", formats[i].nom);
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
    disque("defaut abime.imd boucle SQLDOS.SYS");
}

/* ---------- groupes d'essais ---------- */

static int compte(const char *s, const char *t) { int n = 0; while ((s = strstr(s, t))) { n++; s++; } return n; }

static void demarrage(void)
{
    allume("cas.imd", NULL);
    verifie(cours(30) == ATTENTE, "pas de question sur la date"); verifie(media_net_state(m) == NET_AILLEURS, "menu : la question sur la date passe pour l'invite");
    verifie(compte(sortie, "SQLDOS 2026.1 PAR BMARTY - EUPL 1.2") == 1, "titre : %.80s", sortie);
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
        {"ABCDEFGH.IJK", 2, "ABCDEFGHIJK", 12}, {"ABCDEFGHI", -1, "", 0}, {"A.BCDE", -1, "", 0}, {"1A", -1, "", 0}, {"5.A", -1, "", 0}, {"", -1, "", 0}, {"A.", -1, "", 0}, {"1.A.0", -1, "", 0}, {"A*B", 2, "A\0\0\0\0\0\0\0\0\0\0", 2}, {"  B.C", 2, "B\0\0\0\0\0\0\0C\0\0", 5}, {"A.1.TXT", -1, "", 0}, {"A.TXT.1B", -1, "", 0}, {"1.S.F77\x04", 1, "S\0\0\0\0\0\0\0F77", 8}, {"A.1B", -1, "", 0}, {"0.", -1, "", 0}, {"-A", -1, "", 0}};
    for (int i = 0; i < 21; i++) {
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
    montre("LECTEUR 0 SQLDOS  NUMERO 1"); montre("SQLDOS.SYS "); montre("PETIT.BIN      5 WD"); montre("VIDE.TXT       0"); tait("CACHE"); tait("EFFACE"); tait("SIMPLE");
    commande("CAT 1", 60); montre("LECTEUR 1 SIMPLE  NUMERO 2"); tait("PETIT");
    commande("CAT 0,1", 60); montre("LECTEUR 0"); montre("LECTEUR 1");
    commande("cat p,.TXT", 60); montre("PETIT.BIN"); montre("PROG.CMD"); montre("LONG.TXT"); tait("SQLDOS.SYS"); montre("8 FICHIER(S)");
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
    static const char *const noms[] = {"CAT", "LIST", "JUMP", "DATE", "ASN", "VERSION", "COPY", "FORMAT", "DELETE", "RENAME", "BUILD", "APPEND", "SAVE", "PROT", "LINK", "VERIFY", "TTYSET"};
    for (int i = 0; i < 17; i++) {                             /* forme : à C100, BRA, version, jamais au-delà de C6FF, lancement en C100 */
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
    verifie(!fms(FCB1, 15, 0) && lit8(FCB1 + 34) == 4 && lit16(FCB1 + 32) == 1 && lit8(FCB1 + 68) == binaire[0], "secteur suivant, du début : le premier"); octets(FCB1, d, 3, &e); verifie(!memcmp(d, binaire, 3) && lit8(FCB1 + 34) == 7 && lit16(FCB1 + 32) == 1, "place dans le secteur");
    verifie(!fms(FCB1, 15, 0) && lit8(FCB1 + 34) == 4 && lit16(FCB1 + 32) == 2, "secteur suivant"); octets(FCB1, d, 252, &e); verifie(!memcmp(d, binaire + 252, 252) && !lit8(FCB1 + 34), "après le secteur suivant");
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
    /* fonction 15, mesurée sur les FLEX du Squale et du Goupil : lit un secteur à chaque appel, place 4, puis erreur 8 */
    fms(FCB1, 4, 0);
    for (int dir = 0; dir < 2; dir++) {
        const char *f = dir ? "DIRECT.DAT" : "PETIT.BIN"; int total = dir ? 100 : 5, k;
        verifie(!ouvre(FCB1, 0, f), "%s", f); met8(FCB1 + 59, 0xFF);
        for (k = 1; k <= total && !fms(FCB1, 15, 0) && lit8(FCB1 + 34) == 4 && lit16(FCB1 + 66) == k && !memcmp(m->ram + FCB1 + 68, binaire + (k - 1) * 252, 252); k++) { }
        verifie(k == total + 1 && fms(FCB1, 15, 0) == 8, "%s, fonction 15 : arrêt à %d", f, k); fms(FCB1, 4, 0);
        /* mise à jour : le premier enregistrement est là dès l'ouverture */
        f = dir ? f : "LONG.TXT"; nomme(FCB1, 0, f); verifie(!fms(FCB1, 3, 0) && lit8(FCB1 + 2) == 3 && lit8(FCB1 + 34) == 4 && lit16(FCB1 + 32) == 1 && lit16(FCB1 + 66) == 1, "%s, mise à jour : enregistrement %d", f, lit16(FCB1 + 66));
        met8(FCB1 + 59, 0xFF); verifie(!fms(FCB1, 15, 0) && lit16(FCB1 + 66) == 2, "%s, mise à jour puis 15", f); fms(FCB1, 4, 0);
    }
    nomme(FCB1, 0, "VIDE.TXT"); verifie(!fms(FCB1, 3, 0) && fms(FCB1, 0, 0) == 8, "fichier vide en mise à jour"); fms(FCB1, 4, 0);
    /* SBASIC, tableau virtuel : ouvre en lecture, met lui-même le mode à 3, puis fonction 15 pour passer de la carte aux données */
    ouvre(FCB1, 0, "DIRECT.DAT"); met8(FCB1 + 2, 3); verifie(!fms(FCB1, 15, 0) && lit16(FCB1 + 66) == 1 && !memcmp(m->ram + FCB1 + 68, binaire, 252), "SBASIC : premier enregistrement"); fms(FCB1, 4, 0);
    ouvre(FCB1, 0, "PETIT.BIN"); met8(FCB1 + 59, 0xFF);
    /* plusieurs fichiers ouverts, fermés dans le désordre */
    ouvre(FCB2, 0, "LONG.TXT"); ouvre(FCB3, 0, "PETIT.BIN"); fms(FCB2, 4, 0); verifie(fms(FCB2, 4, 0) == 13 && lit16(0xD409) == FCB1 + 28 && lit16(FCB1 + 28) == FCB3 + 28 && !lit16(FCB3 + 28), "chaîne des FCB, premier ouvert en tête");
    vaut(0xD403, 0, 0, 0, ""); verifie(z1() && !lit16(0xD409) && !lit8(FCB1 + 2) && !lit8(FCB3 + 2), "tout fermer");
    ouvre(FCB1, 0, "LONG.TXT"); memset(m->ram + FCB1, 0, 320); vaut(0xD403, 0, 0, 0, ""); verifie(z1() && !lit16(0xD409), "FCB recouvert dans la chaîne");
    /* répertoire */
    nomme(FCB1, 0, ""); verifie(!fms(FCB1, 6, 0), "ouvre le répertoire");
    int noms = 0, effaces = 0, libres = 0;
    while (!(e = fms(FCB1, 7, 0)) && noms + effaces + libres < 1000) {
        int c = lit8(FCB1 + 4); if (!c) libres++; else if (c & 0x80) effaces++; else noms++;
        if (!memcmp(m->ram + FCB1 + 4, "PETIT\0\0\0BIN", 11)) verifie(!lit8(FCB1 + 47) && lit8(FCB1 + 48) == 5 + (noms + effaces - 1) / 10 && lit8(FCB1 + 49) == 16 + 24 * ((noms + effaces - 1) % 10) && lit16(FCB1 + 21) == 5 && lit8(FCB1 + 15) == 0xC0, "place de l'entrée %d,%d,%d", lit8(FCB1 + 47), lit8(FCB1 + 48), lit8(FCB1 + 49));
    }
    verifie(e == 8 && noms == 35 && effaces == 1 && noms + effaces + libres == 160, "répertoire : %d, %d, %d, erreur %d", noms, effaces, libres, e);
    verifie(!lit16(0xD409), "le répertoire entre dans la chaîne");
    verifie(!fms(FCB1, 16, 0) && !memcmp(m->ram + FCB1 + 80, "SQLDOS\0", 7) && lit8(FCB1 + 64 + 39) == 32, "SIR");
    nomme(FCB1, 0, ""); met16(FCB1 + 30, 3); verifie(!fms(FCB1, 9, 0) && lit8(FCB1 + 64 + 38) == 39, "secteur désigné");
    met8(FCB1 + 3, 0xFF); verifie(!fms(FCB1, 20, 0) && !lit8(FCB1 + 3) && !c1(), "lecteur suivant : 0"); verifie(!fms(FCB1, 20, 0) && lit8(FCB1 + 3) == 1, "lecteur suivant : 1"); verifie(fms(FCB1, 20, 0) == 16 && c1() && lit8(FCB1 + 3) == 1, "lecteur suivant : fini");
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
    for (int i = 0; i < 5; i++) { insere(0, suite[i]); uint64_t t = m->cycles; commande("LIST LONG,1-2", 60); montre("ligne 2"); verifie(chrono(t) < 3, "%s : %.1f s après le changement", suite[i], chrono(t)); }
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
    m->fdc.disk[0]->protect = true; vaut(0xDE03, 5, 5, 0x3800, "X"); verifie(!z1() && !c1() && m->cpu.b & 0x40, "DE03, protégée : %02X", m->cpu.b); m->fdc.disk[0]->protect = false;
    permis = true;
    vaut(0xDE03, 5, 5, 0x3800, "X"); verifie(z1() && !m->cpu.b && !memcmp(m->fdc.disk[0]->t[5][0]->s[4].data, repere, 4), "DE03 : %02X", m->cpu.b); vaut(0xDE06, 0, 0, 0, "X"); verifie(z1() && !m->cpu.b, "DE06");
    vaut(0xDE03, 5, 40, 0x3800, "X"); verifie(!z1() && !c1() && m->cpu.b & 0x10, "DE03, introuvable : %02X", m->cpu.b);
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

static int tasse(const uint8_t *t, int n, uint8_t *d)         /* espaces serrés, comme SQLDOS doit les écrire */
{
    int k = 0;
    for (int i = 0; i < n;) {
        int v = 0;
        while (i + v < n && t[i + v] == ' ' && v < 127) v++;
        if (v < 2) d[k++] = t[i++]; else { d[k++] = 9; d[k++] = (uint8_t)v; i += v; }
    }
    return k;
}

static bool voit(int lecteur, const char *nom, const uint8_t *d, int n, int direct)    /* le fichier vaut-il d, d'après disque.c ? */
{
    static fiche_t t[400];
    const fiche_t *f = fiche(t, fiches(lecteur, t, 400), nom);
    int secteurs = (n + 251) / 252 + (direct ? 2 : 0);
    return verifie(f, "%s absent", nom) && verifie(f->secteurs == secteurs && f->somme == somme(d, n) && f->direct == direct, "%s : %d secteurs au lieu de %d, somme %08X, direct %d", nom, f->secteurs, secteurs, f->somme, f->direct);
}
static bool absent(int lecteur, const char *nom)
{
    static fiche_t t[400];
    return verifie(!fiche(t, fiches(lecteur, t, 400), nom), "%s encore là", nom);
}

static void ecriture(void)
{
    static uint8_t d[40000], s[40000];
    static fiche_t t[400];
    int e, n;
    permis = true;
    if (!demarre("cas.imd", "simple.imd")) return;
    met8(0xCC0E, 12); met8(0xCC0F, 28); met8(0xCC10, 26);
    /* un fichier de texte */
    verifie(!cree(FCB1, 0, "NEUF.TXT", 0), "ouverture en écriture : %d", lit8(FCB1 + 1));
    verifie(lit8(FCB1 + 2) == 2 && !lit8(FCB1) && !lit8(FCB1 + 59) && lit16(0xD409) == FCB1 + 28, "état après ouverture");
    verifie(cree(FCB2, 0, "NEUF.TXT", 0) == 3 && fms(FCB1, 2, 0) == 2, "ouvert deux fois");
    verifie(!ecrit(FCB1, (uint8_t *)texte, ntexte) && !fms(FCB1, 4, 0) && !lit16(0xD409) && !lit8(FCB1 + 2), "écriture : %d", lit8(FCB1 + 1));
    n = tasse((uint8_t *)texte, ntexte, s); controle(0, "texte", false); voit(0, "NEUF.TXT", s, n, 0);
    { const fiche_t *f = fiche(t, fiches(0, t, 400), "NEUF.TXT"); verifie(f && f->mo == 12 && f->j == 28 && f->an == 26 && !f->prot, "date ou protections"); }
    verifie(!ouvre(FCB1, 0, "NEUF.TXT"), "relecture"); n = octets(FCB1, d, ntexte + 1, &e); verifie(n == ntexte && e == 8 && !memcmp(d, texte, (size_t)n), "relu : %d octets, erreur %d", n, e); fms(FCB1, 4, 0);
    /* bords des secteurs, sur les deux lecteurs */
    static const int tailles[] = {1, 251, 252, 253, 504, 505};
    for (int l = 0; l < 2; l++) for (int i = 0; i < 6; i++) {
        char nom[13]; sprintf(nom, "B%d.BIN", tailles[i]);
        verifie(!cree(FCB1, l, nom, 1) && !ecrit(FCB1, binaire, tailles[i]) && !fms(FCB1, 4, 0), "%s : %d", nom, lit8(FCB1 + 1)); voit(l, nom, binaire, tailles[i], 0);
    }
    controle(0, "tailles", false); controle(1, "tailles", false);
    /* espaces en attente à la fermeture et au passage au secteur suivant ; $00 et $18 non filtrés */
    verifie(!cree(FCB1, 0, "ESPACES.TXT", 0) && !ecrit(FCB1, (const uint8_t *)" a  b   \0\x18", 10) && !fms(FCB1, 15, 0) && !fms(FCB1, 15, 0) && !ecrit(FCB1, (const uint8_t *)"c    ", 5) && !fms(FCB1, 4, 0), "espaces : %d", lit8(FCB1 + 1));
    memset(s, 0, 512); memcpy(s, " a\x09\x02" "b\x09\x03\0\x18", 9); memcpy(s + 252, "c\x09\x04", 3); voit(0, "ESPACES.TXT", s, 255, 0);
    /* jamais écrit : le nom disparaît ; sa place sert de nouveau */
    fms(FCB1, 6, 0); verifie(!cree(FCB1, 0, "RIEN.TXT", 0) && !fms(FCB1, 4, 0), "fichier jamais écrit"); absent(0, "RIEN.TXT"); controle(0, "jamais écrit", false);
    /* deux, puis trois fichiers mêlés sur la même disquette, et un sur l'autre */
    verifie(!cree(FCB1, 0, "MA.BIN", 1) && !cree(FCB2, 0, "MB.TXT", 0) && !cree(FCB3, 1, "MC.BIN", 1), "trois ouvertures");
    for (int i = 0; i < 20; i++) verifie(!ecrit(FCB1, binaire + i * 301, 301) && !ecrit(FCB2, (uint8_t *)texte + i * 97, 97) && !ecrit(FCB3, binaire + i * 111, 111), "mêlés, tour %d", i);
    verifie(ouvre(0x3600, 0, "MA.BIN") == 0 && fms(0x3600, 0, 0) == 8, "lire un fichier en cours d'écriture"); fms(0x3600, 4, 0);
    verifie(!fms(FCB2, 4, 0), "fermeture du second"); verifie(!ecrit(FCB1, binaire + 6020, 700) && !fms(FCB1, 4, 0) && !fms(FCB3, 4, 0), "suite après une fermeture : %d", lit8(FCB1 + 1));
    controle(0, "mêlés", false); controle(1, "mêlés", false); voit(0, "MA.BIN", binaire, 6720, 0); n = tasse((uint8_t *)texte, 1940, s); voit(0, "MB.TXT", s, n, 0); voit(1, "MC.BIN", binaire, 2220, 0);
    /* effacer pendant qu'un autre s'écrit */
    verifie(!cree(FCB1, 0, "MD.BIN", 1) && !ecrit(FCB1, binaire, 1000), "MD"); nomme(FCB2, 0, "MA.BIN"); verifie(!fms(FCB2, 12, 0), "effacer pendant l'écriture : %d", lit8(FCB2 + 1));
    verifie(!ecrit(FCB1, binaire + 1000, 1000) && !fms(FCB1, 4, 0), "écrire après l'effacement"); controle(0, "effacé pendant l'écriture", false); voit(0, "MD.BIN", binaire, 2000, 0); absent(0, "MA.BIN");
    /* effacer : refus et effet */
    static const struct { const char *nom; int e; } eff[] = {{"PETIT.BIN", 12}, {"ABSENT.TXT", 4}, {"", 21}, {"MB.TXT", 0}, {"B1.BIN", 0}, {"VIDE.TXT", 0}, {"DIRECT.DAT", 0}};
    ouvre(FCB3, 0, "LONG.TXT");
    nomme(FCB2, 0, "LONG.TXT"); verifie(fms(FCB2, 12, 0) == 2, "effacer un fichier ouvert : %d", lit8(FCB2 + 1)); renomme(FCB2, "LONGUE"); nomme(FCB2, 0, "LONG.TXT"); renomme(FCB2, "LONGUE"); verifie(fms(FCB2, 13, 0) == 2, "renommer un fichier ouvert"); verifie(fms(FCB3, 12, 0) == 2, "effacer par un FCB ouvert");
    fms(FCB3, 4, 0);
    for (int i = 0; i < 7; i++) { nomme(FCB1, 0, eff[i].nom); verifie(fms(FCB1, 12, 0) == eff[i].e, "effacer « %s » : erreur %d", eff[i].nom, lit8(FCB1 + 1)); if (!eff[i].e) absent(0, eff[i].nom); controle(0, eff[i].nom, false); }
    /* renommer */
    static const struct { const char *de, *vers; int e; const char *fin; } ren[] = {{"B252.BIN", "AUTRE.DAT", 0, "AUTRE.DAT"}, {"AUTRE.DAT", "SUITE", 0, "SUITE.DAT"}, {"SUITE.DAT", "LONG.TXT", 3, "SUITE.DAT"},
        {"SUITE.DAT", "SUITE.DAT", 3, "SUITE.DAT"}, {"PETIT.BIN", "GROS.BIN", 11, "PETIT.BIN"}, {"ABSENT", "GROS.BIN", 4, NULL}, {"SUITE.DAT", "", 21, "SUITE.DAT"}};
    for (int i = 0; i < 7; i++) {
        nomme(FCB1, 0, ren[i].de); renomme(FCB1, ren[i].vers); verifie(fms(FCB1, 13, 0) == ren[i].e, "%s en « %s » : erreur %d", ren[i].de, ren[i].vers, lit8(FCB1 + 1));
        n = fiches(0, t, 400); if (ren[i].fin) verifie(fiche(t, n, ren[i].fin) != NULL, "%s absent", ren[i].fin); if (!ren[i].e) verifie(!fiche(t, n, ren[i].de), "%s encore là", ren[i].de);
    }
    voit(0, "SUITE.DAT", binaire, 252, 0); voit(0, "PETIT.BIN", binaire, 1260, 0); controle(0, "renommés", false);
    /* sortie de PUTCHR et fermeture par le retour à chaud */
    verifie(!cree(FCB1, 0, "SORTIE.TXT", 0), "sortie"); met16(0xCC24, FCB1); met8(0xCC04, 20); met8(0xCC05, 2); vide();
    for (int i = 0; i < 30; i++) vaut(0xCD18, 'a' + i % 26, 1, 2, "BX");
    vaut(0xCD24, 0, 0, 0x4455, "X"); memcpy(m->ram + 0x2400, "FIN\x04", 4); vaut(0xCD1E, 0, 3, 0x2400, "B"); verifie(!ns, "la sortie passe par l'écran : %s", sortie);
    met8(0xCC04, 0); met8(0xCC05, 0); commande("", 20); verifie(!lit16(0xCC24) && !lit16(0xD409), "retour à chaud"); voit(0, "SORTIE.TXT", (const uint8_t *)"abcdefghijklmnopqrstuvwxyzabcd\r\rFIN", 35, 0); controle(0, "PUTCHR", false);
    /* une commande dont la sortie va dans un fichier : DOCMND remet la sortie à l'écran, on appelle donc l'affichage seulement */
    /* secteur désigné et entrée de répertoire */
    nomme(FCB1, 0, ""); met16(FCB1 + 30, 4); for (int i = 0; i < 256; i++) met8(FCB1 + 64 + i, i ^ 0x55); verifie(!fms(FCB1, 10, 0) && m->fdc.disk[0]->t[0][0], "fonction 10 : %d", lit8(FCB1 + 1));
    memset(m->ram + FCB1 + 64, 0, 256); verifie(!fms(FCB1, 9, 0) && lit8(FCB1 + 64 + 9) == (9 ^ 0x55) && lit8(FCB1 + 64) == 0x55, "fonction 10 relue");
    met16(FCB1 + 30, 0x3C01); verifie(fms(FCB1, 10, 0) == 10, "fonction 10 hors de la disquette : %d", lit8(FCB1 + 1)); met16(FCB1 + 30, 0x0100); verifie(fms(FCB1, 10, 0) == 10, "fonction 10, secteur 0");
    nomme(FCB1, 0, ""); fms(FCB1, 6, 0); do e = fms(FCB1, 7, 0); while (!e && memcmp(m->ram + FCB1 + 4, "SUITE", 5)); met8(FCB1 + 15, 0x80); met8(FCB1 + 25, 1); verifie(!fms(FCB1, 8, 0), "fonction 8 : %d", lit8(FCB1 + 1));
    { const fiche_t *f = fiche(t, fiches(0, t, 400), "SUITE.DAT"); verifie(f && f->prot == 0x80 && f->mo == 1, "fonction 8 : entrée"); } controle(0, "fonction 8", false);
    met8(FCB1 + 49, 17); verifie(fms(FCB1, 8, 0) == 25, "fonction 8 : place fausse"); met8(FCB1 + 49, 16); met16(FCB1 + 47, 0x0202); verifie(fms(FCB1, 8, 0) == 25, "fonction 8 : pas un répertoire");
    nomme(FCB1, 0, "SUITE.DAT"); verifie(fms(FCB1, 12, 0) == 12, "effacer malgré W"); controle(0, "refus", false);
    /* FCB recouvert pendant l'écriture : rien n'est écrit */
    verifie(!cree(FCB1, 0, "PERDU.BIN", 1) && !ecrit(FCB1, binaire, 600), "PERDU"); memset(m->ram + FCB1 + 30, 0x33, 290); e = ecritures; vaut(0xD403, 0, 0, 0, ""); verifie(!z1() && !lit16(0xD409) && ecritures == e, "FCB recouvert : %d écritures", ecritures - e); controle(0, "FCB recouvert", false);
    /* recouvert de valeurs plausibles, qui ont l'air d'un fichier à prolonger : seule la marque de l'ouverture le trahit */
    verifie(!cree(FCB1, 0, "PERDU2.BIN", 1) && !ecrit(FCB1, binaire, 600), "PERDU"); memset(m->ram + FCB1 + 17, 5, 11); met8(FCB1 + 23, 0); memset(m->ram + FCB1 + 30, 5, 290); e = ecritures; vaut(0xD403, 0, 0, 0, ""); verifie(!z1() && !lit16(0xD409) && ecritures == e, "FCB recouvert, valeurs plausibles : %d écritures", ecritures - e); controle(0, "FCB recouvert, valeurs plausibles", false);
    /* lecteur 1 : FF pour l'écriture vaut 0 ; lecteur vide */
    verifie(!cree(FCB1, 0xFF, "PARTOUT.BIN", 1) && !lit8(FCB1 + 3) && !ecrit(FCB1, binaire, 10) && !fms(FCB1, 4, 0), "écrire avec le lecteur $FF"); insere(1, NULL); verifie(cree(FCB1, 1, "X.BIN", 1) == 16, "lecteur vide : %d", lit8(FCB1 + 1)); verifie(cree(FCB1, 3, "X.BIN", 1) == 16, "lecteur 3"); verifie(cree(FCB1, 2, "X.BIN", 1) == 16, "cartouche absente : %d", lit8(FCB1 + 1));
}

static int depose(int l, const char *nom, const uint8_t *d, int n, int direct);
static void directs(void)                                     /* fichiers directs neufs, mise à jour */
{
    static uint8_t d[45000];
    int e, n;
    permis = true;
    for (int i = 0; i < 45000; i++) d[i] = (uint8_t)(i * 11 + i / 252);
    if (!demarre("cas.imd", "morceaux.imd")) return;
    for (int l = 0; l < 2; l++) {
        static const int enr[] = {1, 2, 60, 90};
        for (int i = 0; i < 4; i++) {
            char nom[13]; sprintf(nom, "D%d.DAT", enr[i]); n = enr[i] * 252 - 7;
            verifie(!cree(FCB1, l, nom, 2) && !ecrit(FCB1, d, n) && !fms(FCB1, 4, 0), "%s, lecteur %d : erreur %d", nom, l, lit8(FCB1 + 1)); voit(l, nom, d, n, 1);
        }
        controle(l, "directs", false);
        ouvre(FCB1, l, "D90.DAT"); for (int r = 90; r > 0; r -= 7) { met16(FCB1 + 32, r); e = fms(FCB1, 21, 0); if (e || memcmp(m->ram + FCB1 + 68, d + (r - 1) * 252, 245)) { verifie(false, "D90, enregistrement %d : erreur %d", r, e); break; } } fms(FCB1, 4, 0);
    }
    /* carte pleine : 168 groupes d'un secteur */
    verifie(!cree(FCB1, 1, "PLEINE.DAT", 2), "PLEINE"); n = 0; while (!(e = ecrit(FCB1, d + n, 252)) && n < 44000) n += 252;
    verifie(e == 23 && n == 168 * 252, "carte pleine : erreur %d après %d enregistrements", e, n / 252); verifie(!fms(FCB1, 4, 0), "fermeture, carte pleine"); controle(1, "carte pleine", false); voit(1, "PLEINE.DAT", d, n, 1);
    /* plus de 255 secteurs à la suite : deux groupes */
    disque("creer dest.imd -n DEST"); insere(1, "dest.imd"); static uint8_t long_[300 * 252]; for (int i = 0; i < 300 * 252; i++) long_[i] = (uint8_t)(i * 3 + i / 252);
    verifie(!depose(1, "SUITE.DAT", long_, 300 * 252, 1), "300 enregistrements"); controle(1, "300 enregistrements", false); voit(1, "SUITE.DAT", long_, 300 * 252, 1);
    verifie(!ouvre(FCB1, 1, "SUITE.DAT"), "SUITE"); for (int r = 254; r < 259; r++) { met16(FCB1 + 32, r); verifie(!fms(FCB1, 21, 0) && !memcmp(m->ram + FCB1 + 68, long_ + (r - 1) * 252, 252), "enregistrement %d", r); } fms(FCB1, 4, 0);
    /* deux directs mêlés */
    verifie(!cree(FCB1, 0, "XA.DAT", 2) && !cree(FCB2, 0, "XB.DAT", 2), "deux directs"); for (int i = 0; i < 30; i++) verifie(!ecrit(FCB1, d + i * 252, 252) && !ecrit(FCB2, d + 1000 + i * 252, 252), "directs mêlés"); vaut(0xD403, 0, 0, 0, ""); verifie(z1(), "fermeture des deux");
    controle(0, "directs mêlés", false); voit(0, "XA.DAT", d, 7560, 1); voit(0, "XB.DAT", d + 1000, 7560, 1);
    /* mise à jour */
    nomme(FCB1, 0, "PETIT.BIN"); verifie(fms(FCB1, 3, 0) == 11, "mise à jour d'un fichier protégé : %d", lit8(FCB1 + 1)); verifie(ouvre(FCB1, 0, "XA.DAT") == 0, "XA"); nomme(FCB2, 0, "XA.DAT"); verifie(fms(FCB2, 3, 0) == 2, "mise à jour d'un fichier ouvert"); fms(FCB1, 4, 0);
    nomme(FCB1, 0, "XA.DAT"); verifie(!fms(FCB1, 3, 0) && lit8(FCB1 + 2) == 3 && !lit8(FCB1), "mise à jour : %d", lit8(FCB1 + 1)); met8(FCB1 + 59, 0xFF);
    met8(FCB1 + 35, 100); verifie(!fms(FCB1, 18, 'z'), "écrire dès l'ouverture : %d", lit8(FCB1 + 1)); d[96] = 'z'; verifie(!fms(FCB1, 5, 0) && fms(FCB1, 18, 'y') == 24, "écrire avant d'avoir un enregistrement");
    static const int rangs[] = {5, 30, 1, 17};
    for (int i = 0; i < 4; i++) { met16(FCB1 + 32, rangs[i]); verifie(!fms(FCB1, 21, 0), "aller en %d", rangs[i]); met8(FCB1 + 35, 4 + i); verifie(!fms(FCB1, 18, 0xC0 + i), "écrire en %d", rangs[i]); met8(FCB1 + 35, 255); verifie(!fms(FCB1, 18, 0xD0 + i), "écrire en %d", rangs[i]); d[(rangs[i] - 1) * 252 + i] = (uint8_t)(0xC0 + i); d[(rangs[i] - 1) * 252 + 251] = (uint8_t)(0xD0 + i); }
    met8(FCB1 + 35, 3); verifie(fms(FCB1, 18, 0) == 19, "écrire dans la chaîne"); met16(FCB1 + 32, 31); verifie(fms(FCB1, 21, 0) == 24, "pas d'agrandissement"); met8(FCB1 + 35, 9); verifie(fms(FCB1, 18, 0) == 24, "écrire après un échec");
    met16(FCB1 + 32, 9); fms(FCB1, 21, 0); met8(FCB1 + 35, 50); fms(FCB1, 18, 0x99); d[8 * 252 + 46] = 0x99; verifie(!fms(FCB1, 22, 0) && lit16(FCB1 + 66) == 8, "recul"); fms(FCB1, 18, 0x98); d[7 * 252 + 46] = 0x98; { int f; static uint8_t b[300]; octets(FCB1, b, 260, &f); verifie(!f && lit16(FCB1 + 66) == 9 && b[46] == 0x98, "lecture à la suite, mise à jour"); }
    fms(FCB1, 18, 0x97); d[8 * 252 + 46] = 0x97; verifie(!fms(FCB1, 17, 0) && m->cpu.a == 0x97, "relire le rang"); verifie(!fms(FCB1, 5, 0), "retour au début"); verifie(!fms(FCB1, 4, 0), "fermeture"); controle(0, "mise à jour", false); voit(0, "XA.DAT", d, 7560, 1);
    /* fichier séquentiel en mise à jour, retour à chaud sans fermer */
    nomme(FCB1, 0, "LONG.TXT"); static uint8_t s[40000]; n = tasse((uint8_t *)texte, ntexte, s); verifie(!fms(FCB1, 3, 0) && !fms(FCB1, 0, 0), "LONG en mise à jour"); met8(FCB1 + 35, 4); fms(FCB1, 18, 'L'); s[0] = 'L'; commande("", 20); voit(0, "LONG.TXT", s, n, 0); controle(0, "retour à chaud", false);
    static const int non[] = {14, 19, 23, 24, 128, 255};
    for (int i = 0; i < 6; i++) { nomme(FCB1, 0, "NEUF.TXT"); verifie(fms(FCB1, non[i], 'x') == 1, "fonction %d : erreur %d", non[i], lit8(FCB1 + 1)); }
    met8(FCB1 + 2, 1); verifie(fms(FCB1, 18, 0) == 18, "écrire au rang en lecture"); met8(FCB1 + 2, 2); verifie(fms(FCB1, 17, 0) == 0 && fms(FCB1, 21, 0) == 18 && fms(FCB1, 5, 0) == 18, "lire en écriture"); met8(FCB1 + 59, 0xFF); met8(FCB1 + 34, 0); verifie(fms(FCB1, 0, 'x') == 18, "écrire hors de la chaîne : %d", lit8(FCB1 + 1));
}

/* ---------- ce que des programmes d'époque attendent au-delà du manuel ---------- */

static int efface_nom(int l, const char *nom);
static int depose(int l, const char *nom, const uint8_t *d, int n, int direct);
static int lit_direct(int fcb, const uint8_t *d, int n)       /* n enregistrements relus par la fonction 21 ; rend le premier faux, 0 si tout va */
{
    for (int r = n; r > 0; r--) { met16(fcb + 32, r); if (fms(fcb, 21, 0) || memcmp(m->ram + fcb + 68, d + (r - 1) * 252, 252)) return r; }
    return 0;
}
/* Prolonge comme XBASIC : lit le dernier enregistrement par la fonction 9, met le mode à 2, écrit à la suite et ferme */
static int prolonge(int l, const char *nom, int de, const uint8_t *d, int n)
{
    int e = ouvre(FCB1, l, nom);
    if (e) return e;
    met16(FCB1 + 30, lit16(FCB1 + 19)); e = fms(FCB1, 9, 0); if (e) return e;
    met16(FCB1 + 32, de); met8(FCB1 + 34, 0); met8(FCB1 + 2, 2); met8(FCB1 + 59, 0xFF);
    e = ecrit(FCB1, d, n);
    int f = fms(FCB1, 4, 0);
    return e ? e : f;
}

static void epoque(void)
{
    static uint8_t d[60000], lu[60000];
    int e, n;
    permis = true;
    for (int i = 0; i < 60000; i++) d[i] = (uint8_t)(i * 5 + i / 252 * 3 + 1);
    if (!demarre("cas.imd", "morceaux.imd")) return;
    /* TEST, VALIDATE : le SIR par les fonctions 16 et 7 */
    nomme(FCB1, 0, ""); verifie(!fms(FCB1, 16, 0) && m->cpu.a == 16 && !fms(FCB1, 7, 0) && !memcmp(m->ram + FCB1 + 4, "SQLDOS\0", 7) && !memcmp(m->ram + FCB1 + 4, m->ram + FCB1 + 80, 24) && lit8(FCB1 + 34) == 40, "SIR par la fonction 7");
    /* registres */
    vaut(0xCD24, 0x41, 7, 8, "BX"); verifie(z1() && !m->cpu.a, "PCRLF : A = %02X", m->cpu.a);
    tape("k"); vaut(0xCD15, 0, 1, 2, "BX"); verifie(z1() && m->cpu.a == 'k', "GETCHR : Z");
    memset(m->ram + FCB1 + 12, 0, 3); vaut(0xCD33, 1, 7, FCB1, "X"); verifie(z1() && !m->cpu.b, "SETEXT : B = %02X", m->cpu.b);
    /* LLOAD, RELASMB : le nom reste en 36-46 après une recherche */
    verifie(ouvre(FCB1, 0, "ABSENT.REL") == 4 && !memcmp(m->ram + FCB1 + 36, "ABSENT\0\0REL", 11), "nom gardé, fichier absent");
    verifie(!depose(0, "OTE.REL", d, 300, 0) && !efface_nom(0, "OTE.REL") && !memcmp(m->ram + FCB3 + 36, "OTE\0\0\0\0\0REL", 11), "nom gardé, fichier effacé");
    /* fonctions 1, 2, 3 : A ; 15 et 21 : octet 0 remis à zéro, en erreur aussi */
    verifie(!ouvre(FCB1, 0, "DIRECT.DAT") && m->cpu.a == 1, "ouvrir : A = %d", m->cpu.a); met8(FCB1 + 59, 0xFF);
    met16(FCB1 + 32, 3); verifie(!fms(FCB1, 21, 0) && !lit8(FCB1), "fonction 21 : octet 0"); verifie(!fms(FCB1, 22, 0) && !lit8(FCB1), "fonction 22 : octet 0"); verifie(!fms(FCB1, 15, 0) && !lit8(FCB1), "fonction 15 : octet 0");
    met16(FCB1 + 32, 900); verifie(fms(FCB1, 21, 0) == 24 && !lit8(FCB1), "fonction 21 en erreur : octet 0"); fms(FCB1, 4, 0);
    /* RELASMB : revenir au début sans fonction 5, puis relire par la fonction 9 sans remettre le numéro */
    ouvre(FCB1, 0, "PETIT.BIN"); met8(FCB1 + 59, 0xFF); int debut = lit16(FCB1 + 17);
    fms(FCB3, 16, 0); met16(FCB1 + 30, debut); met16(FCB1 + 32, 0); met8(FCB1 + 34, 4);
    n = octets(FCB1, lu, 2000, &e); verifie(n == 1260 && e == 8 && !memcmp(lu, binaire, 1260), "début sans lecture : %d octets, erreur %d", n, e);
    verifie(lit16(FCB1 + 32) == 6 && fms(FCB1, 0, 0) == 8 && lit16(FCB1 + 32) == 7, "numéro après la fin : %d", lit16(FCB1 + 32));
    met16(FCB1 + 30, debut); met8(FCB1 + 34, 9); verifie(!fms(FCB1, 9, 0) && lit8(FCB1 + 34) == 9, "fonction 9 : place changée"); met8(FCB1 + 34, 4);
    n = octets(FCB1, lu, 2000, &e); verifie(n == 1260 && e == 8 && !memcmp(lu, binaire, 1260), "relire par la fonction 9 : %d octets, erreur %d", n, e); fms(FCB1, 4, 0);
    /* Introl C : ligne en C080, CC14 un octet avant, CC11 = séparateur, retour par CD03 */
    ligne("PROG"); met16(0xCC14, 0xC07F); met8(0xC07F, 'X'); met8(0xCC11, ':'); met8(0x2FF0, 0); m->cpu.pc = 0xCD03; vide(); tape("");
    verifie(cours(30) == ATTENTE && lit8(0x2FF0) == 0x77, "commande enchaînée : %02X, %.80s", lit8(0x2FF0), sortie);
    /* XBASIC : DOCMND lit la ligne là où CC14 la désigne */
    ligne("RIEN"); memcpy(m->ram + 0x2500, "PROG\r", 5); met16(0xCC14, 0x2500); met8(0x2FF0, 0);
    verifie(appelle(0xCD4B, 0, 0, 0, "", 20) == RETOUR && !m->cpu.b && lit8(0x2FF0) == 0x77, "DOCMND, ligne hors de C080 : erreur %d", m->cpu.b);
    /* UNDELETE : fonction 11 */
    nomme(FCB1, 0, "ONZE.BIN"); verifie(fms(FCB1, 11, 0) == 18, "fonction 11, FCB fermé : %d", lit8(FCB1 + 1));
    verifie(!cree(FCB1, 0, "ONZE.BIN", 1), "ONZE"); met16(FCB1 + 21, 0x1234); verifie(!fms(FCB1, 11, 0), "fonction 11 : erreur %d", lit8(FCB1 + 1));
    nomme(FCB3, 0, ""); fms(FCB3, 6, 0); while (!(e = fms(FCB3, 7, 0)) && memcmp(m->ram + FCB3 + 4, "ONZE\0\0\0\0BIN", 11)) { }
    verifie(!e && lit16(FCB3 + 21) == 0x1234, "fonction 11 : entrée non écrite"); verifie(!fms(FCB1, 4, 0), "ONZE, fermeture"); absent(0, "ONZE.BIN"); controle(0, "fonction 11", false);
    /* XBASIC, tableau virtuel : tampon changé par le programme, mode $83 */
    for (int l = 0; l < 2; l++) {
        verifie(!cree(FCB1, l, "TAB.DAT", 2) && !ecrit(FCB1, d, 1) && lit8(FCB1 + 23) == 2 && !fms(FCB1, 4, 0), "TAB : octet 23 = %d", lit8(FCB1 + 23));
        ouvre(FCB1, l, "TAB.DAT"); met8(FCB1 + 2, 3); met16(FCB1 + 32, 1); verifie(!fms(FCB1, 21, 0), "TAB, enregistrement 1");
        memcpy(m->ram + FCB1 + 68, d, 252); met8(FCB1 + 2, 0x83); met16(FCB1 + 32, 2);
        verifie(fms(FCB1, 21, 0) == 24 && lit8(FCB1 + 2) == 3, "mode $83 : erreur %d, mode %02X", lit8(FCB1 + 1), lit8(FCB1 + 2));
        /* agrandi dans le même FCB, un octet par enregistrement, les fonctions 15 et 0 en alternance, un autre fichier s'écrivant à côté */
        verifie(!cree(FCB2, l, "COTE.BIN", 1), "COTE");
        met16(FCB1 + 30, lit16(FCB1 + 19)); verifie(!fms(FCB1, 9, 0), "TAB, dernier secteur"); met16(FCB1 + 32, 1); met8(FCB1 + 34, 4); met8(FCB1 + 2, 2); met8(FCB1 + 59, 0xFF);
        memset(lu, 0, 252 * 120); memcpy(lu, d, 252);
        for (int r = 2; r <= 120; r++) { lu[(r - 1) * 252] = (uint8_t)r; if (fms(FCB1, 15, 0) || fms(FCB1, 0, r) || (r < 40 && ecrit(FCB2, d, 252))) { verifie(false, "agrandir, enregistrement %d : erreur %d", r, lit8(FCB1 + 1)); break; } }
        verifie(!fms(FCB1, 4, 0) && !fms(FCB2, 4, 0), "TAB, fermeture : %d", lit8(FCB1 + 1)); controle(l, "tableau agrandi", false); voit(l, "TAB.DAT", lu, 120 * 252, 1); { static uint8_t c[38 * 252]; for (int i = 0; i < 38; i++) memcpy(c + i * 252, d, 252); voit(l, "COTE.BIN", c, sizeof c, 0); }
        ouvre(FCB1, l, "TAB.DAT"); e = lit_direct(FCB1, lu, 120); verifie(!e, "TAB, enregistrement %d", e);
        met16(FCB1 + 32, 60); fms(FCB1, 21, 0); met8(FCB1 + 68, 0x99); met8(FCB1 + 2, 0x83); vaut(0xD403, 0, 0, 0, ""); lu[59 * 252] = 0x99; verifie(z1() && !lit16(0xD409), "D403, mode $83"); voit(l, "TAB.DAT", lu, 120 * 252, 1);
        /* une seconde fois, la carte étant déjà longue */
        e = prolonge(l, "TAB.DAT", 120, d, 252 * 9); memcpy(lu + 120 * 252, d, 252 * 9); verifie(!e, "TAB prolongé : %d", e); controle(l, "tableau prolongé", false); voit(l, "TAB.DAT", lu, 129 * 252, 1);
        ouvre(FCB1, l, "TAB.DAT"); e = lit_direct(FCB1, lu, 129); verifie(!e, "TAB prolongé, enregistrement %d", e); fms(FCB1, 4, 0);
        /* séquentiel */
        verifie(!depose(l, "SUITE.BIN", d, 1000, 0) && !prolonge(l, "SUITE.BIN", 4, d + 1008, 2000), "SUITE"); memcpy(lu, d, 1000); memset(lu + 1000, 0, 8); memcpy(lu + 1008, d + 1008, 2000);
        controle(l, "séquentiel prolongé", false); voit(l, "SUITE.BIN", lu, 3008, 0);
    }
    /* refus : pas le dernier enregistrement, fichier protégé, ouvert ailleurs ; rien n'est écrit */
    int ec = ecritures;
    ouvre(FCB1, 0, "TAB.DAT"); met16(FCB1 + 32, 5); fms(FCB1, 21, 0); met8(FCB1 + 2, 2); met8(FCB1 + 34, 0); met8(FCB1 + 59, 0xFF); verifie(fms(FCB1, 0, 1) == 18, "prolonger au milieu : %d", lit8(FCB1 + 1)); verifie(fms(FCB1, 4, 0) == 18 && !lit16(0xD409), "fermer après ce refus");
    verifie(prolonge(0, "PETIT.BIN", 5, d, 300) == 11, "prolonger un fichier protégé : %d", lit8(FCB1 + 1));
    ouvre(FCB2, 0, "SUITE.BIN"); verifie(prolonge(0, "SUITE.BIN", 12, d, 300) == 2, "prolonger un fichier ouvert ailleurs : %d", lit8(FCB1 + 1)); fms(FCB2, 4, 0);
    verifie(ecritures == ec, "un refus a écrit %d secteur(s)", ecritures - ec); verifie(!lit16(0xD409), "FCB resté ouvert"); controle(0, "refus", false);
}

static void imprimante(void)                                  /* PRINT.SYS, chargé comme le font les programmes d'époque */
{
    char p[600], papier[64] = "";
    if (!demarre("cas.imd", NULL)) return;
    verifie(lit8(0xCCE4) == 0x39, "pilote déjà là : %02X", lit8(0xCCE4));
    commande("GET PRINT.SYS", 20); verifie(lit8(0xCCE4) != 0x39, "pilote non chargé");
    snprintf(p, sizeof p, "%s/essais/papier.txt", dossier); remove(p);
    /* sans imprimante, l'octet nul part, et rien n'accuse réception */
    vaut(0xCCC0, 0x41, 0x42, 0x4344, "ABX"); vaut(0xCCD8, 0, 0, 0, ""); if (m->cpu.cc & CC_N) vaut(0xCCE4, 'X', 0x42, 0x4344, "ABX");   /* le moniteur libre laisse partir un caractère */
    vaut(0xCCD8, 0x41, 0x42, 0x4344, "ABX"); verifie(!(m->cpu.cc & CC_N), "prête sans imprimante");
    if (!demarre("cas.imd", NULL)) return;
    commande("GET PRINT.SYS", 20);
    printer_t *i = printer_open(PRN_TEXT, p);
    squale_plug_printer(m, i); m->ack = 0;                    /* allumée avant le Squale : pas d'acquittement au branchement */
    vaut(0xCCC0, 0x41, 0x42, 0x4344, "ABX");
    verifie(m->ack || m->cart_pia.p[1].ctl & 0x80, "imprimante non amorcée : le moniteur d'origine attendrait sans fin");
    for (const char *s = "SQUALE\r\n123\r\n"; *s; s++) {
        int n = 0;
        do { vaut(0xCCD8, 0x41, 0x42, 0x4344, "ABX"); } while (!(m->cpu.cc & CC_N) && ++n < 1000);
        verifie(n < 1000, "jamais prête"); vaut(0xCCE4, *s, 0x42, 0x4344, "ABX");
    }
    for (int k = 0; k < 100; k++) { squale_frame(m); m->audio_len = 0; }
    squale_plug_printer(m, NULL);
    FILE *f = fopen(p, "rb");
    if (f) { papier[fread(papier, 1, sizeof papier - 1, f)] = 0; fclose(f); }
    verifie(!strncmp(papier, "SQUALE", 6) && strstr(papier, "\n123"), "papier : %s", papier);
    /* le pilote reste en place d'une commande à l'autre */
    if (!demarre("cas.imd", NULL)) return;
    commande("GET PRINT.SYS", 20); commande("CAT", 60); montre("PRINT.SYS"); verifie(lit8(0xCCE4) != 0x39, "pilote perdu après CAT");
}

/* ---------- N:, lecteur du réseau ; le serveur est ici même, rien ne sort de l'ordinateur ---------- */

enum { S_BON, S_COUPE, S_ABSENT, S_ENTIER, S_MUET, S_BAVARD, S_CASSE, S_REFUS };      /* coupe : raccroche après chaque réponse ; entier : ignore Range ; casse : une réponse sur trois tronquée ; refus : le bon contenu sous un code 404 */

static pid_t sert(int genre, int *port)
{
    char p[512]; static uint8_t d[1 << 20];
    snprintf(p, sizeof p, "%s/essais/net.dsk", dossier);
    FILE *f = fopen(p, "rb");
    if (!f) { perror(p); exit(2); }
    const long taille = (long)fread(d, 1, sizeof d, f);
    fclose(f);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t l = sizeof a;
    int e = socket(AF_INET, SOCK_STREAM, 0);
    if (e < 0 || bind(e, (struct sockaddr *)&a, sizeof a) || listen(e, 4) || getsockname(e, (struct sockaddr *)&a, &l)) { perror("serveur"); exit(2); }
    *port = ntohs(a.sin_port);
    fflush(stdout);
    pid_t fils = fork();
    if (fils) { close(e); return fils; }
    prctl(PR_SET_PDEATHSIG, SIGKILL); signal(SIGPIPE, SIG_IGN);
    for (int n = 0;;) {
        int c = accept(e, NULL, NULL);
        char q[2048], r[700]; size_t k = 0;
        for (ssize_t i; c >= 0 && (i = recv(c, q + k, sizeof q - 1 - k, 0)) > 0;) {
            q[k += (size_t)i] = 0;
            if (!strstr(q, "\r\n\r\n")) continue;
            k = 0;
            long x = -1, y = -1;
            const char *g = strstr(q, "\r\nRange: bytes=");
            const bool juste = !strncmp(q, "GET /d/net.dsk HTTP/1.1\r\nHost: 127.0.0.1:", 41) && g && sscanf(g + 15, "%8ld-%8ld\r\n", &x, &y) == 2 && y == x + 255;
            if (genre == S_MUET) continue;
            if (genre == S_BAVARD) { while (send(c, "HTTP/1.1 206 X\r\nX: ", 19, 0) > 0 && send(c, "abcdefgh\r\n", 10, 0) > 0) { } break; }
            if (genre == S_ABSENT || !juste || y >= taille) { int m1 = snprintf(r, sizeof r, "HTTP/1.1 %s\r\nContent-Length: 4\r\n\r\nnon\n", juste && genre != S_ABSENT ? "416 Range Not Satisfiable" : "404 Not Found"); send(c, r, (size_t)m1, 0); continue; }
            int m1 = genre == S_ENTIER ? snprintf(r, 400, "HTTP/1.1 200 OK\r\nContent-Length: %ld\r\n\r\n", taille)
                : snprintf(r, 400, "HTTP/1.1 206 Partial Content\r\nServer: essai\r\nContent-Length: 256\r\nContent-Range: bytes %ld-%ld/%ld\r\n\r\n", x, y, taille);
            if (genre == S_ENTIER) { send(c, r, (size_t)m1, 0); send(c, d, (size_t)taille, 0); continue; }
            if (genre == S_REFUS) memcpy(r + 9, "404", 3);
            const bool casse = genre == S_CASSE && ++n % 3 == 0;
            memcpy(r + m1, d + x, 256); send(c, r, (size_t)m1 + (casse ? 100 : 256), 0);          /* d'un coup, comme un vrai serveur */
            if (casse) break;
            if (genre == S_COUPE) break;
        }
        if (c >= 0) { shutdown(c, SHUT_WR); close(c); }
    }
}
static void arrete(pid_t p) { kill(p, SIGKILL); waitpid(p, NULL, 0); }

static bool demarre_n(int port, bool attendu)
{
    char s[80];
    if (!demarre("net0.imd", "net1.imd")) return false;
    squale_plug_wifi(m, wifi_open()); reseau_reel = true;
    snprintf(s, sizeof s, "NET 127.0.0.1:%d/d/net.dsk", port);
    commande(s, 400);
    return attendu ? montre("N: LOINTAINE") : tait("N: LOINTAINE");
}

static void reseau(void)
{
    int port; pid_t p; char s[200];
    static uint8_t gros[30000]; uint32_t h = 7;
    for (size_t i = 0; i < sizeof gros; i++) gros[i] = (uint8_t)((h = h * 1103515245 + 12345) >> 16);
    fichier("gros.bin", gros, sizeof gros); fichier("loin.txt", "BONJOUR DU SERVEUR\n", 19);
    disque("creer net.imd -n LOINTAINE -v 9 -p 12"); disque("ajouter net.imd -t loin.txt LOIN.TXT"); disque("ajouter net.imd -d gros.bin GROS.DAT"); disque("ajouter net.imd -b ../JUMP.CMD SAUTE.CMD"); disque("brut net.imd net.dsk");
    disque("creer net1.imd -n RECOIT -v 2");
    snprintf(s, sizeof s, "cp %s/systeme.imd %s/essais/net0.imd", dossier, dossier); if (system(s)) exit(2);

    /* sans NET : N: n'existe pas, et « : » sépare toujours les commandes */
    if (!demarre("net0.imd", NULL)) return;
    const uint16_t avant = (uint16_t)lit16(0xDE01);
    /* ligne « Disque N: » du menu F1 : ne tape qu'à l'invite */
    config_t reg; char msg[MSG_CAP]; config_init(&reg);
    verifie(media_net_state(m) == NET_LIBRE, "menu : l'invite n'est pas reconnue"); met8(0xCCFD, 0); verifie(media_net_state(m) == NET_ANCIEN && !media_net(m, &reg, msg) && !m->wifi && !m->type[0], "menu : SQLDOS sans NET"); met8(0xCCFD, 'S');
    verifie(media_net(m, &reg, msg) && m->wifi && reg.wifi && !strcmp(m->type, "NET\n"), "menu : NET n'est pas tapé"); m->type[0] = 0; squale_plug_wifi(m, NULL);
    commande("LIST N:DATE", 30); montre("introuvable"); montre("DATE INCONNUE"); commande("CAT N:", 30); tait("SECTEUR(S) LIBRE(S)");
    commande("NET", 60); montre("PAS DE CARTE WI-FI"); verifie(lit16(0xDE01) == avant && !lit8(0xC74D), "NET a touché au système sans carte");
    squale_plug_wifi(m, wifi_open()); reseau_reel = true;
    for (const char **c = (const char *[]){"NET /X", "NET HOTE", "NET HOTE:80", "NET UN.NOM.D'HOTE.BEAUCOUP.TROP.LONG.POUR.LA.PLACE/X", "NET H/CHEMIN/BEAUCOUP/TROP/LONG/POUR/LA/PLACE/QUI/LUI/EST/DONNEE", NULL}; *c; c++) { commande(*c, 30); montre("ADRESSE ATTENDUE"); }
    commande("NET 127.0.0.1:1/X", 100); montre("SERVEUR INJOIGNABLE"); verifie(lit16(0xDE01) == avant, "N: branché sans serveur");
    met8(0xCCFF, 2); commande("NET", 20); montre("PAS DE CETTE VERSION"); verifie(lit16(0xDE01) == avant, "N: branché sur un autre système");

    p = sert(S_BON, &port); permis = true;
    if (demarre_n(port, true)) {
        verifie(media_net_state(m) == NET_BRANCHE && media_net(m, &reg, msg) && !strcmp(m->type, "NET OFF\n"), "menu : NET OFF n'est pas tapé"); m->type[0] = 0;
        commande("CAT N:", 60); montre("LOIN"); montre("GROS"); commande("CAT 3,GR", 60); montre("GROS"); tait("LOIN.TXT");
        commande("LIST N:LOIN", 60); montre("BONJOUR DU SERVEUR"); commande("LIST n:LOIN.TXT", 60); montre("BONJOUR DU SERVEUR"); commande("LIST 3.LOIN", 60); montre("BONJOUR DU SERVEUR");
        commande("N:SAUTE CD03", 60); tait("NOT THERE"); commande("N:ABSENT", 60); montre("NOT THERE"); commande("N:", 30); montre("WHAT?");
        commande("LIST N:LOIN:LIST N:LOIN", 60); { const char *a = strstr(sortie, "BONJOUR"); verifie(a && strstr(a + 1, "BONJOUR"), "deux commandes sur une ligne"); }
        commande("LIST NET:DATE", 30); montre("introuvable"); montre("DATE INCONNUE");
        /* tout copier, puis comparer hors de SQLDOS */
        commande("COPY N:,1", 400); commande("COPY N:LOIN.TXT,1.AUTRE.TXT", 60); commande("NET", 60); montre("N: LOINTAINE");
        /* rien ne s'écrit sur N: ; FORMAT 3 ne doit toucher à aucune vraie disquette */
        const int e = ecritures;
        for (const char **c = (const char *[]){"DELETE N:LOIN.TXT", "RENAME N:LOIN.TXT,X.TXT", "COPY 0.LISEZMOI.TXT,N:", "SAVE N:X,0,10", "PROT N:LOIN.TXT,W", "LINK N:SAUTE.CMD", "FORMAT 3", "RECUP 3", NULL}; *c; c++) {
            snprintf(s, sizeof s, "%s\nOO\nFORMAT", *c); commande(s, 200); verifie(ecritures == e, "« %s » a écrit sur une disquette", *c);
        }
        commande("RENAME N:LOIN.TXT,X.TXT", 60); montre(" contre l'"); commande("CAT N:", 60); montre("LOIN"); tait("X.TXT");
        commande("ASN W=3,S=3", 30); commande("0.NET OFF", 60); montre("DEBRANCHE"); verifie(lit16(0xDE01) == avant && !lit8(0xCC0B) && !lit8(0xCC0C), "NET OFF laisse des traces");
        commande("CAT 3", 30); tait("LOIN"); commande("CAT 0", 60); montre("NET");
        snprintf(s, sizeof s, "%s/essais/net1b.imd", dossier); verifie(disk_save(m->fdc.disk[1], s), "disquette 1 non enregistrée");
        if (ratés) goto fin;                                    /* rien de juste à extraire */
        disque("controler net1b.imd"); disque("extraire net1b.imd GROS.DAT gros2.bin"); disque("extraire net1b.imd LOIN.TXT loin2.txt -t"); disque("extraire net1b.imd AUTRE.TXT autre2.txt -t");
        snprintf(s, sizeof s, "cd %s/essais && head -c 30000 gros2.bin | cmp -s - gros.bin && cmp -s loin2.txt loin.txt && cmp -s autre2.txt loin.txt", dossier); verifie(!system(s), "copies différentes de l'original");
        /* carte retirée en marche, puis remise : erreur, puis tout reprend */
        snprintf(s, sizeof s, "NET 127.0.0.1:%d/d/net.dsk", port); commande(s, 100); montre("N: LOINTAINE");
        squale_plug_wifi(m, NULL); commande("CAT N:", 100); tait("LOIN"); squale_plug_wifi(m, wifi_open()); commande("CAT N:", 100); montre("LOIN");
    }
    arrete(p); commande("CAT N:", 200); tait("GROS"); commande("CAT 0", 60); montre("NET");

    p = sert(S_COUPE, &port); if (demarre_n(port, true)) { commande("LIST N:LOIN", 100); montre("BONJOUR DU SERVEUR"); } arrete(p);
    p = sert(S_CASSE, &port); if (demarre_n(port, true)) { commande("COPY N:GROS.DAT,1", 900); snprintf(s, sizeof s, "%s/essais/net1b.imd", dossier); disk_save(m->fdc.disk[1], s); disque("extraire net1b.imd GROS.DAT gros2.bin");
        snprintf(s, sizeof s, "cd %s/essais && head -c 30000 gros2.bin | cmp -s - gros.bin", dossier); verifie(!system(s), "copie fausse quand le serveur coupe"); } arrete(p);
    for (const int *g = (const int[]){S_ABSENT, S_ENTIER, S_MUET, S_BAVARD, S_REFUS, -1}; *g >= 0; g++) { p = sert(*g, &port); demarre_n(port, false); verifie(lit16(0xDE01) == avant, "genre %d : N: resté branché", *g); arrete(p); }
fin:
    if (p > 0 && !waitpid(p, NULL, WNOHANG)) arrete(p);
    reseau_reel = false;
    eteint(); permis = false;
}

/* ---------- suite au hasard, comparée à un modèle ---------- */

enum { MODELE = 80 };
typedef struct { char nom[13]; uint8_t *d; int n, direct; } fichier_t;    /* d : octets écrits, n = 0 si la case est libre */
static fichier_t modele[2][MODELE];
static unsigned graine;
static int hasard(int n) { graine = graine * 1103515245u + 12345u; return (int)((graine >> 12) % (unsigned)n); }
static int libres(int l) { const uint8_t *s = m->fdc.disk[l]->t[0][0]->s[0].data; for (int i = 0; i < m->fdc.disk[l]->t[0][0]->count; i++) if (m->fdc.disk[l]->t[0][0]->s[i].r == 3) s = m->fdc.disk[l]->t[0][0]->s[i].data; return s[33] << 8 | s[34]; }
static int au_modele(int l) { int k = hasard(MODELE); for (int i = 0; i < MODELE; i++) if (modele[l][(k + i) % MODELE].n) return (k + i) % MODELE; return -1; }
static fichier_t *place(int l) { for (int i = 0; i < MODELE; i++) if (!modele[l][i].n) return &modele[l][i]; return NULL; }
static void range(int l, const char *nom, const uint8_t *d, int n, int direct)
{
    fichier_t *f = place(l);
    if (!f) { printf("Modèle plein\n"); exit(2); }
    strcpy(f->nom, nom); f->d = malloc((size_t)n); memcpy(f->d, d, (size_t)n); f->n = n; f->direct = direct;
}
static void ote(fichier_t *f) { free(f->d); f->d = NULL; f->n = 0; }
static bool conforme(int etape, const char *quoi)             /* les deux disquettes : bonnes, et rien que le modèle */
{
    static fiche_t t[400];
    bool ok = true;
    for (int l = 0; l < 2 && ok; l++) {
        char ou[80]; snprintf(ou, sizeof ou, "étape %d, %s", etape, quoi);
        ok = controle(l, ou, false);
        int n = fiches(l, t, 400), k = 0;
        for (int i = 0; i < MODELE; i++) {
            const fichier_t *f = &modele[l][i];
            if (!f->n) continue;
            k++;
            const fiche_t *g = fiche(t, n, f->nom);
            ok &= verifie(g && g->somme == somme(f->d, f->n) && g->secteurs == (f->n + 251) / 252 + 2 * f->direct && g->direct == f->direct, "%s, lecteur %d : %s ne vaut pas le modèle, %d octets, direct %d : %d secteurs, direct %d", ou, l, f->nom, f->n, f->direct, g ? g->secteurs : -1, g ? g->direct : -1);
        }
        ok &= verifie(n == k, "%s, lecteur %d : %d fichiers, %d au modèle", ou, l, n, k);
    }
    return ok;
}
static int efface_nom(int l, const char *nom) { nomme(FCB3, l, nom); return fms(FCB3, 12, 0); }
/* Écrit un fichier entier. En erreur, le ferme et l'efface, comme une commande doit le faire */
static int depose(int l, const char *nom, const uint8_t *d, int n, int direct)
{
    int e = cree(FCB2, l, nom, direct ? 2 : 1);
    if (e) return e;
    e = ecrit(FCB2, d, n);
    int f = fms(FCB2, 4, 0);
    if (!e) e = f;
    if (e && !f) { f = efface_nom(l, nom); verifie(!f || f == 4, "%s : effacer le fichier incomplet : erreur %d", nom, f); }
    return e;
}

static void au_hasard(void)
{
    static uint8_t d[40000];
    int etapes = 700, faits[6] = {0}, pleines = 0, serie = 0;
    permis = true; graine = 1984;
    disque("creer h0.imd -s -f 1 -n PETITE"); disque("creer h1.imd -m 37 -n MORCEAUX");
    if (!demarre("cas.imd", NULL)) return;
    insere(0, "h0.imd"); insere(1, "h1.imd");
    for (int i = 1; i <= etapes; i++) {
        int op = hasard(6), l = hasard(2), k = au_modele(l), avant = libres(l), e = 0, besoin = 0;
        char nom[13]; const char *quoi = "";
        int compte_l = 0; for (int j = 0; j < MODELE; j++) compte_l += modele[l][j].n > 0;
        if (compte_l > MODELE - 8) op = 2;
        if (k < 0) op = 0;
        serie++; sprintf(nom, "F%d.%s", serie, serie % 3 ? "BIN" : "D");
        fichier_t *f = k < 0 ? NULL : &modele[l][k];
        int n = 1 + hasard(hasard(4) ? 2500 : 12000), direct = !hasard(3);
        for (int j = 0; j < n; j++) d[j] = (uint8_t)hasard(256);
        faits[op]++;
        switch (op) {
        case 0:                                               /* créer */
            quoi = "créer"; besoin = (n + 251) / 252 + 2 * direct; e = depose(l, nom, d, n, direct); if (!e) range(l, nom, d, n, direct); break;
        case 1: {                                             /* agrandir : relire, récrire plus long sous un autre nom, effacer, renommer */
            quoi = "agrandir"; if (n > 3000) n = 3000;
            int total = f->n + n, ancien = (f->n + 251) / 252 * 252, r; besoin = (total + 251) / 252 + 2 * f->direct;
            if (total > (int)sizeof d) { e = 0; break; }
            memmove(d + f->n, d, (size_t)n); memcpy(d, f->d, (size_t)f->n);
            verifie(!ouvre(FCB1, l, f->nom), "ouvrir %s", f->nom); met8(FCB1 + 59, 0xFF);
            e = cree(FCB2, l, "TRAVAIL.TMP", f->direct ? 2 : 1);
            for (int j = 0; !e && j < total; j++) { int o = d[j]; if (j < f->n) { r = fms(FCB1, 0, 0); if (r || m->cpu.a != o) { verifie(false, "relire %s", f->nom); break; } } e = fms(FCB2, 0, o); }
            (void)ancien; fms(FCB1, 4, 0); r = fms(FCB2, 4, 0); if (e) { if (r != 13) efface_nom(l, "TRAVAIL.TMP"); break; } e = r;
            verifie(!efface_nom(l, f->nom), "effacer l'ancien"); nomme(FCB1, l, "TRAVAIL.TMP"); renomme(FCB1, f->nom); verifie(!fms(FCB1, 13, 0), "renommer le nouveau : %d", lit8(FCB1 + 1));
            strcpy(nom, f->nom); direct = f->direct; ote(f); range(l, nom, d, total, direct); break; }
        case 2: quoi = "effacer"; e = efface_nom(l, f->nom); if (!e) ote(f); break;
        case 3: quoi = "renommer"; nomme(FCB1, l, f->nom); renomme(FCB1, nom); e = fms(FCB1, 13, 0); if (!e) strcpy(f->nom, nom); break;
        case 4: {                                             /* copier, sur l'autre ou sur la même */
            quoi = "copier"; int v = hasard(2); avant = libres(v); besoin = (f->n + 251) / 252 + 2 * f->direct; direct = f->direct; n = 0; int r;
            if (direct && avant < besoin + 1) { faits[op]--; break; }
            verifie(!ouvre(FCB1, l, f->nom), "ouvrir %s", f->nom); met8(FCB1 + 59, 0xFF); e = cree(FCB2, v, nom, direct ? 2 : 1);
            while (!e && !(r = fms(FCB1, 0, 0))) { d[n++] = m->cpu.a; e = fms(FCB2, 0, m->cpu.a); }
            fms(FCB1, 4, 0); r = fms(FCB2, 4, 0); if (e) { if (r != 13) efface_nom(v, nom); } else if (!(e = r)) range(v, nom, d, n, direct);
            break; }
        case 5: {                                             /* deux fichiers écrits en même temps, tour à tour */
            quoi = "mêler"; char autre[13]; sprintf(autre, "G%d.B", serie); besoin = 2 * ((n + 251) / 252 + 1); if (besoin + 2 > avant) { faits[op]--; break; }
            verifie(!cree(FCB1, l, nom, 1) && !cree(FCB2, l, autre, 1), "ouvrir deux fichiers");
            for (int j = 0; j < n; j += 100) { int q = n - j < 100 ? n - j : 100; verifie(!ecrit(FCB1, d + j, q) && !ecrit(FCB2, d + j / 2, q), "écrire deux fichiers"); }
            static uint8_t g[40000]; int ng = 0; for (int j = 0; j < n; j += 100) { int q = n - j < 100 ? n - j : 100; memcpy(g + ng, d + j / 2, (size_t)q); ng += q; }
            verifie(!fms(hasard(2) ? FCB1 : FCB2, 4, 0), "fermer l'un"); vaut(0xD403, 0, 0, 0, ""); verifie(z1(), "fermer l'autre"); range(l, nom, d, n, 0); range(l, autre, g, ng, 0); break; }
        }
        if (e == 7) { pleines++; verifie(besoin >= avant, "étape %d, %s : disquette pleine avec %d secteurs, besoin de %d", i, quoi, avant, besoin); } else verifie(!e, "étape %d, %s : erreur %d", i, quoi, e);
        verifie(!lit16(0xD409), "étape %d : fichier resté ouvert", i);
        if (!conforme(i, quoi)) break;
    }
    printf("  créer %d, agrandir %d, effacer %d, renommer %d, copier %d, mêler %d ; disquette pleine %d fois ; %.0f minutes de la machine\n", faits[0], faits[1], faits[2], faits[3], faits[4], faits[5], pleines, (double)m->cycles / SECONDE / 60);
    verifie(faits[0] + faits[1] + faits[2] + faits[3] + faits[4] + faits[5] >= 500 && pleines > 3, "trop peu d'opérations");
    for (int l = 0; l < 2; l++) for (int i = 0; i < MODELE; i++) if (modele[l][i].n) ote(&modele[l][i]);
}

/* ---------- coupures ---------- */

static uint8_t matiere[12000];
static void op_creer(void) { depose(0, "NEUF.BIN", matiere, 1500, 0); }
static void op_direct(void) { depose(0, "NEUF.DAT", matiere, 3000, 1); }
static void op_effacer(void) { efface_nom(0, "VICTIME.BIN"); }
static void op_remplacer(void) { depose(0, "TRAVAIL.TMP", matiere, 1500, 0); efface_nom(0, "VICTIME.BIN"); nomme(FCB1, 0, "TRAVAIL.TMP"); renomme(FCB1, "VICTIME.BIN"); fms(FCB1, 13, 0); }
static void op_deux(void) { cree(FCB1, 0, "NEUF.BIN", 1); cree(FCB2, 0, "AUTRE.BIN", 1); for (int i = 0; i < 4; i++) { ecrit(FCB1, matiere, 300); ecrit(FCB2, matiere, 300); } fms(FCB1, 4, 0); ecrit(FCB2, matiere, 600); fms(FCB2, 4, 0); }
static void op_maj(void) { nomme(FCB1, 0, "VICTIME.BIN"); fms(FCB1, 3, 0); fms(FCB1, 0, 0); met8(FCB1 + 35, 9); fms(FCB1, 18, 1); fms(FCB1, 15, 0); fms(FCB1, 0, 0); fms(FCB1, 18, 1); fms(FCB1, 4, 0); }

static void op_prolonge(void) { prolonge(0, "VICTIME.BIN", 5, matiere, 1500); }
static void op_prolonge_direct(void) { prolonge(0, "VICTIME.DAT", 5, matiere, 1500); }
static void op_copie(void) { met8(0xCC0B, 1); tape("COPY 1.LONG.TXT,0.VICTIME.BIN\nO\n"); cours(200); }

static void sans_ecrire(const char *c)                       /* RECUP lit toute la disquette 1 : jusqu'à plusieurs minutes, sans rien écrire */
{
    bool avant = m->fdc.disk[1]->dirty; int e = ecritures;
    m->fdc.disk[1]->dirty = false; commande(c, 1200);
    verifie(!m->fdc.disk[1]->dirty && ecritures == e, "« %s » a écrit", c);
    m->fdc.disk[1]->dirty |= avant;
}
static int avant_mot(const char *mot) { const char *p = strstr(sortie, mot); while (p && p > sortie && p[-1] >= '0' && p[-1] <= '9') p--; return p ? atoi(p) : -1; }
static void recupere(const char *ou)                          /* RECUP 1 : plus rien de perdu, et les mêmes fichiers */
{
    static fiche_t a[400], b[400];
    int na = fiches(1, a, 400), memes = 0;
    commande("RECUP 1\nO", 1200);
    verifie(strstr(sortie, "RENDU(S)") || strstr(sortie, "AUCUN SECTEUR PERDU"), "%s, puis RECUP : %.200s", ou, sortie);
    controle(1, ou, false);
    int nb = fiches(1, b, 400);
    for (int i = 0; i < na; i++) memes += pareille(fiche(b, nb, a[i].nom), &a[i]);
    verifie(na == nb && memes == na, "%s, puis RECUP : %d fichiers intacts sur %d", ou, memes, na);
    commande("RECUP 1\nN", 1200); montre("AUCUN SECTEUR PERDU");
}

static void recup(void)
{
    static fiche_t t[400];
    static const char *const f[] = {"simple.imd", "uneface.imd", "simple1.imd", "morceaux.imd", "p80.imd"};
    char c[1100];
    int k, perdus;
    permis = true;
    if (!demarre("cas.imd", NULL)) return;
    /* chaque format : le direct et un autre fichier perdus ; refus, puis accord */
    for (int i = 0; i < 5; i++) {
        copie_image(f[i], "recup.imd"); disque("defaut recup.imd perdre DIRECT.DAT"); disque("defaut recup.imd perdre CAT.CMD"); insere(1, "recup.imd");
        int l = libres(1); uint64_t debut = m->cycles; sans_ecrire("RECUP 1\nN"); printf("  RECUP, contrôle de %s : %.0f s\n", f[i], chrono(debut)); montre("PERDU(S) : RENDRE LIBRES"); montre("RIEN N'EST FAIT"); perdus = avant_mot(" PERDU(S)");
        verifie(perdus > 102 && perdus < 115, "%s : %d perdus", f[i], perdus); recupere(f[i]); verifie(libres(1) == l + perdus, "%s : %d libres au lieu de %d", f[i], libres(1), l + perdus);
        verifie(!depose(1, "NEUF.BIN", binaire, 30000, 0), "%s : écrire ensuite", f[i]); controle(1, f[i], false); voit(1, "NEUF.BIN", binaire, 30000, 0);
        insere(1, f[i]); sans_ecrire("RECUP 1"); montre("AUCUN SECTEUR PERDU");
    }
    /* place libre nulle, puis tout perdu */
    insere(1, NULL); disque("creer recup.imd -s -f 1"); disque("defaut recup.imd libre-compte 0"); insere(1, "recup.imd"); recupere("aucun libre"); verifie(libres(1) == 390, "aucun libre : %d", libres(1));
    /* place libre abîmée : refaite */
    static const char *const ab[] = {"libre-boucle 5", "libre-hors 1", "libre-hors 4", "libre-coupe 6", "libre-compte 3", "libre-compte 9999", "libre-boucle 1"};
    for (int i = 0; i < 7; i++) {
        insere(1, NULL); copie_image("simple.imd", "recup.imd"); insere(1, "recup.imd"); int l = libres(1); insere(1, NULL);
        disque("defaut recup.imd %s", ab[i]); insere(1, "recup.imd"); sans_ecrire("RECUP 1\nN"); montre("PLACE LIBRE ABIMEE"); recupere(ab[i]); verifie(libres(1) == l, "%s : %d libres au lieu de %d", ab[i], libres(1), l);
    }
    /* un fichier ou le répertoire abîmé : rien n'est touché, même si des secteurs sont perdus */
    static const char *const mal[][2] = {{"boucle LONG.TXT", "1.LONG.TXT : FICHIER ABIME"}, {"coupe LONG.TXT", "1.LONG.TXT : FICHIER ABIME"}, {"boucle-rep", "Enregistrement mal"}};
    for (int i = 0; i < 3; i++) { insere(1, NULL); copie_image("simple.imd", "recup.imd"); disque("defaut recup.imd perdre CAT.CMD"); disque("defaut recup.imd %s", mal[i][0]); insere(1, "recup.imd"); sans_ecrire("RECUP 1\nO"); montre(mal[i][1]); tait("RENDU"); }
    insere(1, NULL); copie_image("simple.imd", "recup.imd"); disque("defaut recup.imd perdre CAT.CMD");    /* protégée, absente */
    insere(1, "recup.imd"); m->fdc.disk[1]->protect = true; m->fdc.disk[1]->dirty = false; commande("RECUP 1\nO", 200); montre(" contre l'"); tait("RENDU"); verifie(!m->fdc.disk[1]->dirty, "RECUP d'une disquette protégée"); m->fdc.disk[1]->protect = false;
    insere(1, NULL); commande("RECUP 1", 60); montre("absent");
    /* autre disquette mise pendant la question : elle n'est pas touchée */
    insere(1, "recup.imd"); vide(); tape("RECUP 1\n"); cours(1200); montre("RENDRE LIBRES"); insere(1, "uneface.imd"); m->fdc.disk[1]->dirty = false; tape("O"); cours(200); montre("impossible"); tait("RENDU"); verifie(!m->fdc.disk[1]->dirty, "RECUP écrit sur une autre disquette"); insere(1, NULL);
    /* répertoire prolongé hors de la piste 0 : ses secteurs ne sont pas perdus */
    disque("creer recup.imd -s -f 1"); insere(1, "recup.imd"); for (int i = 1; i <= 80; i++) { char nom[13]; sprintf(nom, "N%d", i); if (!verifie(!depose(1, nom, binaire + i, 10, 0), "%s", nom)) break; }
    controle(1, "80 noms", false); sans_ecrire("RECUP 1"); montre("AUCUN SECTEUR PERDU"); sauve(1, "recup.imd"); insere(1, NULL); disque("defaut recup.imd perdre N79"); insere(1, "recup.imd"); recupere("80 noms");
    /* une piste illisible est laissée, le reste est rendu */
    insere(1, NULL); disque("creer recup.imd -s -f 1"); disque("defaut recup.imd libre-compte 0"); insere(1, "recup.imd"); mauvaise[7] = true; commande("RECUP 1\nO", 900); montre("380 RENDU(S), 380 SECTEUR(S) LIBRE(S)"); montre("10 ILLISIBLE(S), LAISSE(S)"); mauvaise[7] = false; controle(1, "piste illisible", true); verifie(libres(1) == 380, "piste illisible : %d", libres(1));
    /* un fichier ouvert en écriture par le programme qui l'appelle */
    insere(1, NULL); copie_image("simple.imd", "recup.imd"); insere(1, "recup.imd"); verifie(!cree(FCB1, 1, "OUVERT.BIN", 1) && !ecrit(FCB1, binaire, 600), "OUVERT"); ligne("RECUP 1"); tape("O\n"); { int e = ecritures; appelle(0xCD4B, 0, 0, 0, "", 60); montre("ouvert"); verifie(ecritures - e <= 6, "RECUP écrit malgré un fichier ouvert"); } controle(1, "fichier ouvert", true);
    /* RECUP coupé avant chacune de ses écritures : fichiers intacts, et un second RECUP finit le travail */
    for (int cas = 0; cas < 2; cas++) {
        for (k = 1; k < 100; k++) {
            snprintf(c, sizeof c, "RECUP, cas %d, coupé avant l'écriture %d", cas, k);
            if (!demarre("cas.imd", NULL)) return;
            disque("creer recup.imd -s -f 1 -p 6 -m 7"); disque("ajouter recup.imd -b petit A.BIN"); disque("ajouter recup.imd -b petit B.BIN"); disque("ajouter recup.imd -t long.txt C.TXT"); disque("defaut recup.imd perdre B.BIN"); if (cas) disque("defaut recup.imd libre-boucle 2");
            insere(1, "recup.imd"); ecritures = 0; coupe_a = k; tape("RECUP 1\nO\n"); cours(600); bool coupe = arretee; coupe_a = 0;
            if (!coupe) break;
            verifie(fiches(1, t, 400) == 2, "%s : fichiers", c); if (!cas || k > 1) controle(1, c, true);
            sauve(1, "suite.imd"); if (!demarre("cas.imd", NULL)) return;
            insere(1, "suite.imd"); recupere(c);
        }
        printf("  RECUP%s : %d coupures\n", cas ? ", place libre abîmée" : "", k - 1); verifie(k > (cas ? 15 : 6) && k < 100, "RECUP coupé : %d", k);
    }
}

static bool sain(int lecteur, const char *sauf)              /* contrôle après coupure ; seuls les défauts du fichier « sauf » sont tolérés, et rendent faux */
{
    char c[1100], l[256]; bool bon = true;
    sauve(lecteur, "controle.imd");
    snprintf(c, sizeof c, "%s/disque controler %s/essais/controle.imd -c", dossier, dossier);
    FILE *f = popen(c, "r");
    if (!f) exit(2);
    while (fgets(l, sizeof l, f)) if (!strncmp(l + strspn(l, " "), sauf, strlen(sauf))) bon = false; else if (strncmp(l, "Disquette", 9)) verifie(false, "%s", l);
    pclose(f);
    return bon;
}

static void coupures(void)
{
    static const struct { const char *quoi; void (*f)(void); const char *image; } ops[] = {
        {"créer", op_creer, "coupe.imd"}, {"créer un direct", op_direct, "coupe.imd"}, {"effacer", op_effacer, "coupe.imd"}, {"remplacer", op_remplacer, "coupe.imd"}, {"deux fichiers", op_deux, "coupe.imd"},
        {"mettre à jour", op_maj, "coupe.imd"}, {"créer, répertoire plein", op_creer, "coupe60.imd"}, {"COPY qui remplace", op_copie, "coupe.imd"}, {"prolonger", op_prolonge, "coupe.imd"}, {"prolonger un direct", op_prolonge_direct, "coupe_d.imd"}};
    char c[1100];
    permis = true;
    memcpy(matiere, binaire, sizeof matiere);
    /* petite disquette presque pleine, place libre en morceaux ; coupe60 : les soixante entrées du répertoire prises */
    disque("creer coupe.imd -s -f 1 -m 7 -n COUPE"); disque("ajouter coupe.imd -b donnees GROS.BIN"); disque("ajouter coupe.imd -b petit VICTIME.BIN"); disque("ajouter coupe.imd -d donnees AUTRE.DAT"); disque("ajouter coupe.imd -b petit OTE.BIN"); disque("ajouter coupe.imd -b ../lisezmoi.txt TEMOIN.TXT");
    copie_image("coupe.imd", "coupe60.imd"); disque("effacer coupe.imd OTE.BIN");
    copie_image("coupe.imd", "coupe_d.imd"); disque("effacer coupe_d.imd GROS.BIN"); disque("ajouter coupe_d.imd -d petit VICTIME.DAT"); disque("effacer coupe_d.imd VICTIME.BIN"); disque("ajouter coupe_d.imd -b donnees GROS.BIN");
    snprintf(c, sizeof c, "cd %s/essais && for i in $(seq 55); do ../disque ajouter coupe60.imd -b petit F$i >/dev/null || exit 1; [ $i -gt 20 ] || ../disque effacer coupe60.imd F$i || exit 1; [ $i -gt 20 ] || ../disque ajouter coupe60.imd -b vide V$i || exit 1; [ $i -le 30 ] || ../disque effacer coupe60.imd F$i || exit 1; [ $i -le 30 ] || ../disque ajouter coupe60.imd -b vide V$i || exit 1; done", dossier);
    if (system(c)) { printf("coupe60\n"); exit(2); }
    const char *une = getenv("COUPE");                        /* COUPE=n : la seule opération n, pour répartir les essais sur plusieurs cœurs */
    for (int o = une ? atoi(une) : 0; o < (une ? atoi(une) + 1 : 10); o++) {
        static fiche_t avant[400], apres[400];
        int k = 0, avances = 0;
        for (bool fini = false; !fini; ) {
            char ou[100];
            k++; snprintf(ou, sizeof ou, "%s, coupé avant l'écriture %d", ops[o].quoi, k);
            if (!demarre("cas.imd", NULL)) return;
            insere(0, ops[o].image); insere(1, "cas.imd"); int na = fiches(0, avant, 400); ecritures = 0; coupe_a = k; ops[o].f(); fini = !arretee; coupe_a = 0;
            if (k > 200) { verifie(false, "%s ne finit pas", ops[o].quoi); break; }
            /* un fichier qu'on prolongeait peut se contredire : un séquentiel pendant une seule écriture, un direct tant que sa carte est en avance.
               Ce qu'il contenait se lit toujours, et le reste de la disquette est bon */
            bool enavance = o >= 8 && !fini && !sain(0, "VICTIME");
            if (o >= 8) avances += enavance; else controle(0, ou, !fini);
            if (o >= 8) { static uint8_t v[1300]; int f; insere(1, "cas.imd"); sauve(0, "vu.imd"); if (!demarre("cas.imd", "vu.imd")) return; verifie(!ouvre(FCB1, 1, o == 8 ? "VICTIME.BIN" : "VICTIME.DAT"), "%s : ouverture", ou); met8(FCB1 + 59, 0xFF); verifie(octets(FCB1, v, 1260, &f) == 1260 && !memcmp(v, binaire, 1260), "%s : l'ancien contenu est perdu", ou); fms(FCB1, 4, 0); insere(0, "vu.imd"); }
            int n = fiches(0, apres, 400), perdus = 0;
            for (int i = 0; i < na; i++) { if (!strncmp(avant[i].nom, "VICTIME", 7)) continue; const fiche_t *g = fiche(apres, n, avant[i].nom); if (!pareille(g, &avant[i])) perdus++; }
            verifie(!perdus, "%s : %d autres fichiers changés", ou, perdus);
            if (o == 3) { const fiche_t *v = fiche(apres, n, "VICTIME.BIN"), *t = fiche(apres, n, "TRAVAIL.TMP"); verifie((v && v->secteurs) || (t && t->somme == somme(matiere, 1500)), "%s : ni l'ancien ni le nouveau", ou); }
            if (o == 7) { const fiche_t *v = fiche(apres, n, "VICTIME.BIN"), *t = fiche(apres, n, "SQTEMP.TMP"); verifie((v && v->secteurs) || (t && t->secteurs == 18), "%s : ni l'ancien ni le nouveau", ou); }
            if (enavance) continue;
            /* RECUP rend tout ce que la coupure a perdu : la disquette passe alors le contrôle complet */
            sauve(0, "suite.imd"); if (!demarre("cas.imd", NULL)) return;
            copie_image("suite.imd", "recup.imd"); insere(1, "recup.imd"); recupere(ou);
            /* la machine repart avec cette disquette : toute la place libre doit pouvoir être prise, puis rendue */
            if (!demarre("cas.imd", NULL)) return;
            insere(0, "suite.imd"); int l = libres(0), e = cree(FCB1, 0, "TOUT.BIN", 1); if (l < 2) continue;
            verifie(!e, "%s, puis créer : erreur %d", ou, e); n = 0; while (!(e = ecrit(FCB1, matiere, 252)) && n < 500) n++;
            verifie(e == 7 && n >= l - 1 && !fms(FCB1, 4, 0), "%s, puis remplir : %d secteurs sur %d, erreur %d", ou, n, l, e); controle(0, ou, true);
            n = fiches(0, apres, 400); perdus = 0; for (int i = 0; i < na; i++) { if (!strncmp(avant[i].nom, "VICTIME", 7)) continue; const fiche_t *g = fiche(apres, n, avant[i].nom); if (!pareille(g, &avant[i])) perdus++; }
            verifie(!perdus && !efface_nom(0, "TOUT.BIN"), "%s, puis remplir : %d autres fichiers changés", ou, perdus); controle(0, ou, true);
        }
        printf("  %s : %d coupures\n", ops[o].quoi, k - 1);
        verifie(k > 2, "%s : rien n'est écrit", ops[o].quoi);
        verifie(o != 8 || avances <= 1, "prolonger : %d états où le fichier se contredit", avances);
    }
}

/* ---------- disquettes difficiles ---------- */

static void limites(void)
{
    static uint8_t d[110000];
    static fiche_t t[400];
    int e, n;
    permis = true;
    for (int i = 0; i < (int)sizeof d; i++) d[i] = (uint8_t)(i * 13 + i / 251);
    if (!demarre("cas.imd", NULL)) return;
    /* chaque format */
    static const char *const f[] = {"simple.imd", "uneface.imd", "simple1.imd", "morceaux.imd", "p80.imd"};
    for (int i = 0; i < 5; i++) { insere(1, f[i]); verifie(!depose(1, "NEUF.BIN", d, 9000, 0) && !depose(1, "NEUF.DAT", d, 9000, 1) && !efface_nom(1, "CAT.CMD") && !depose(1, "CAT.CMD", d, 3000, 0), "%s", f[i]); controle(1, f[i], false); voit(1, "NEUF.BIN", d, 9000, 0); voit(1, "NEUF.DAT", d, 9000, 1); voit(1, "CAT.CMD", d, 3000, 0); }
    /* pleine */
    disque("creer pleine.imd -s -f 1 -n PLEINE"); insere(1, "pleine.imd");
    verifie(!cree(FCB1, 1, "TOUT.BIN", 1), "TOUT"); n = 0; while (!(e = fms(FCB1, 0, d[n])) && n < 109999) n++;
    verifie(e == 7 && n == 390 * 252 && fms(FCB1, 0, 1) == 7, "pleine : erreur %d après %d octets", e, n); verifie(!fms(FCB1, 4, 0), "fermeture, disquette pleine"); controle(1, "pleine", false); voit(1, "TOUT.BIN", d, n, 0);
    verifie(cree(FCB1, 1, "PLUS.BIN", 1) == 7, "créer sur une disquette pleine"); controle(1, "pleine, encore", false); absent(1, "PLUS.BIN"); verifie(!efface_nom(1, "TOUT.BIN"), "effacer sur une disquette pleine"); controle(1, "vidée", false); verifie(libres(1) == 390, "place rendue : %d", libres(1));
    /* un direct qui n'a pas ses trois secteurs ; des espaces perdus faute de place sont annoncés */
    verifie(!depose(1, "TOUT.BIN", d, 388 * 252, 0) && !cree(FCB1, 1, "D.DAT", 2) && ecrit(FCB1, d, 1) == 7 && !fms(FCB1, 4, 0), "direct sans place"); absent(1, "D.DAT"); controle(1, "direct sans place", false);
    verifie(!cree(FCB1, 1, "E.TXT", 0) && !ecrit(FCB1, (const uint8_t *)texte, 0), "E.TXT"); for (int i = 0; i < 504; i++) e = fms(FCB1, 0, 'x'); verifie(!e && !fms(FCB1, 0, ' ') && !fms(FCB1, 0, ' ') && fms(FCB1, 4, 0) == 7, "espaces perdus sans rien dire"); controle(1, "espaces perdus", false); memset(d, 'x', 504); voit(1, "E.TXT", d, 504, 0);
    /* répertoire plein : soixante entrées, puis des secteurs en plus */
    insere(1, NULL); disque("creer noms.imd -s -f 1"); insere(1, "noms.imd");
    for (int i = 1; i <= 135; i++) { char nom[13]; sprintf(nom, "N%d", i); e = depose(1, nom, d + i, 10, 0); if (!verifie(!e, "fichier %d : erreur %d", i, e)) break; } controle(1, "135 noms", false); n = fiches(1, t, 400); verifie(n == 135 && libres(1) == 390 - 135 - 8, "%d noms, %d libres", n, libres(1)); voit(1, "N135", d + 135, 10, 0);
    verifie(!ouvre(FCB1, 1, "N130"), "lire au-delà de la piste 0"); fms(FCB1, 4, 0); nomme(FCB1, 1, "N131"); renomme(FCB1, "NOUVEAU"); verifie(!fms(FCB1, 13, 0), "renommer au-delà de la piste 0"); for (int i = 1; i < 135; i += 2) { char nom[13]; sprintf(nom, "N%d", i); efface_nom(1, nom); } controle(1, "un sur deux effacé", false);
    for (int i = 0; i < 60; i++) { char nom[13]; sprintf(nom, "R%d", i); verifie(!depose(1, nom, d, 10, 0), "%s", nom); } controle(1, "entrées reprises", false); verifie(libres(1) == 390 - 8 - fiches(1, t, 400), "entrées effacées non reprises : %d libres", libres(1));
    /* protégée */
    insere(1, "noms.imd"); insere(1, "simple.imd"); m->fdc.disk[1]->protect = true;
    verifie(cree(FCB1, 1, "X.BIN", 1) == 11 && !lit16(0xD409), "créer, protégée : %d", lit8(FCB1 + 1)); verifie(efface_nom(1, "LONG.TXT") == 11, "effacer, protégée"); nomme(FCB1, 1, "LONG.TXT"); renomme(FCB1, "AUTRE"); verifie(fms(FCB1, 13, 0) == 11, "renommer, protégée"); nomme(FCB1, 1, ""); met16(FCB1 + 30, 4); verifie(fms(FCB1, 10, 0) == 11, "fonction 10, protégée");
    nomme(FCB1, 1, "LONG.TXT"); verifie(!fms(FCB1, 3, 0) && !fms(FCB1, 0, 0), "mise à jour, protégée"); met8(FCB1 + 35, 5); fms(FCB1, 18, 1); verifie(fms(FCB1, 4, 0) == 11 && !lit16(0xD409), "fermer, protégée"); verifie(!m->fdc.disk[1]->dirty, "disquette protégée modifiée");
    m->fdc.disk[1]->protect = false;
    /* place libre abîmée : l'erreur vient avant toute écriture dans un secteur déjà pris */
    static const struct { const char *defaut; int e, n; } ab[] = {{"libre-boucle 5", 25, 5}, {"libre-hors 1", 25, 0}, {"libre-hors 4", 25, 3}, {"libre-coupe 6", 25, 5}, {"libre-compte 3", 25, 2}, {"libre-boucle 1", 25, 1}};
    for (int i = 0; i < 6; i++) {
        copie_image("simple.imd", "libre.imd"); disque("defaut libre.imd %s", ab[i].defaut); insere(1, "libre.imd"); int na = fiches(1, t, 400); fiche_t *g = malloc(sizeof t); memcpy(g, t, sizeof t);
        verifie(!cree(FCB1, 1, "ABIME.BIN", 1), "%s : ouverture", ab[i].defaut); n = 0; while (!(e = ecrit(FCB1, d, 252)) && n < 50) n++; verifie(e == ab[i].e && n == ab[i].n, "%s : erreur %d après %d secteurs", ab[i].defaut, e, n);
        verifie(ecrit(FCB1, d, 1) == 7, "%s : encore", ab[i].defaut); verifie(!fms(FCB1, 4, 0), "%s : fermeture : %d", ab[i].defaut, lit8(FCB1 + 1)); if (n) { controle(1, ab[i].defaut, true); voit(1, "ABIME.BIN", (memcpy(d + 252, d, 252), memcpy(d + 504, d, 504), memcpy(d + 1008, d, 252), d), n * 252, 0); verifie(!libres(1), "%s : %d secteurs libres", ab[i].defaut, libres(1)); }
        int m2 = fiches(1, t, 400); for (int j = 0; j < na; j++) { const fiche_t *q = fiche(t, m2, g[j].nom); verifie(pareille(q, &g[j]), "%s : %s changé", ab[i].defaut, g[j].nom); } free(g);
    }
    /* fichiers abîmés : les effacer mêlerait leur chaîne à la place libre */
    insere(1, "boucle.imd"); m->fdc.disk[1]->dirty = false; verifie(efface_nom(1, "LONG.TXT") == 25 && !m->fdc.disk[1]->dirty, "effacer un fichier en boucle"); insere(1, "numero.imd"); verifie(efface_nom(1, "PETIT.BIN") == 12 && !m->fdc.disk[1]->dirty, "protégé avant tout");
    /* disquette changée entre deux commandes, puis pendant l'écriture : l'autre n'est pas touchée au répertoire ni au SIR */
    for (int i = 0; i < 6; i++) { copie_image(f[i % 3], i % 2 ? "ch1.imd" : "ch0.imd"); insere(1, i % 2 ? "ch1.imd" : "ch0.imd"); verifie(!depose(1, "CHANGE.BIN", d, 2000, 0), "changement %d : %d", i, lit8(FCB2 + 1)); controle(1, "disquette changée", false); voit(1, "CHANGE.BIN", d, 2000, 0); }
    insere(1, "simple.imd"); verifie(!cree(FCB1, 1, "CHANGE.BIN", 1) && !ecrit(FCB1, d, 200), "avant le changement"); insere(1, "simple1.imd"); m->fdc.disk[1]->dirty = false; verifie(fms(FCB1, 4, 0) == 10 && !m->fdc.disk[1]->dirty, "changée pendant l'écriture : %d", lit8(FCB1 + 1)); controle(1, "changée pendant l'écriture", false);
    /* DE03 sans avoir lu le SIR : l'autre densité est essayée */
    insere(1, "uneface.imd"); fms(FCB1, 16, 0); insere(1, "simple.imd"); memset(m->ram + 0x3800, 0x6B, 256); vaut(0xDE0C, 0, 0, FCB1, "X"); vaut(0xDE03, 10, 7, 0x3800, "X"); { int bon = 0; const track_t *p = m->fdc.disk[1]->t[10][0]; for (int i = 0; i < p->count; i++) bon += p->s[i].r == 7 && p->s[i].data[9] == 0x6B; verifie(z1() && bon, "DE03, autre densité : %02X", m->cpu.b); }
    /* vérification après écriture */
    insere(1, NULL); copie_image("simple.imd", "ch0.imd"); insere(1, "ch0.imd"); rate = 2; verifie(!depose(1, "V1.BIN", d, 600, 0) && !rate, "deux relectures ratées : %d", lit8(FCB2 + 1)); controle(1, "relectures ratées", false); voit(1, "V1.BIN", d, 600, 0);
    rate = 1000; verifie(cree(FCB1, 1, "V2.BIN", 1) == 10, "relecture toujours ratée : %d", lit8(FCB1 + 1)); met8(0xD435, 0); verifie(!depose(1, "V3.BIN", d, 600, 0) && rate == 997, "D435 nul : %d", rate); rate = 0; met8(0xD435, 0xFF); controle(1, "sans vérification", false); voit(1, "V3.BIN", d, 600, 0);
}

/* ---------- commandes de l'étape 2 ---------- */

static bool intacte(int lecteur, const char *c)               /* la commande ne doit rien écrire */
{
    bool avant = m->fdc.disk[lecteur]->dirty; m->fdc.disk[lecteur]->dirty = false; int e = ecritures;
    commande(c, 60);
    bool ok = verifie(!m->fdc.disk[lecteur]->dirty && ecritures == e, "« %s » a écrit", c);
    m->fdc.disk[lecteur]->dirty |= avant;
    return ok;
}
static const fiche_t *cherche(int lecteur, const char *nom) { static fiche_t t[400]; return fiche(t, fiches(lecteur, t, 400), nom); }

static void ecrire(void)
{
    static uint8_t d[70000];
    permis = true;
    if (!demarre("cas.imd", "simple.imd")) return;
    met8(0xCC0E, 12); met8(0xCC0F, 28); met8(0xCC10, 26);
    /* toute faute dans la ligne : erreur 26, rien n'est touché */
    static const char *const faux[] = {"SAVE", "SAVE A", "SAVE A,1000", "SAVE A,1000,XYZ", "SAVE A,2000,1000", "SAVE A,1000,2000,3000,4000", "SAVE 5.A,1000,2000", "SAVE A,10000,2000", "BUILD", "BUILD A,B", "BUILD 1A",
        "DELETE", "DELETE LONG", "DELETE LONG.TXT,PETIT", "DELETE LONG.TXT,5A.TXT", "RENAME", "RENAME LONG.TXT", "RENAME LONG.TXT,1.AUTRE", "RENAME LONG.TXT,A,B", "RENAME LONG.TXT,A.BCDE", "COPY", "COPY LONG.TXT", "COPY 0", "COPY 0,0", "COPY 0,LONG.TXT", "COPY 0,5",
        "COPY LONG.TXT,1,X", "COPY LONG.TXT,5", "COPY 0,1,ABCDEFGHI", "COPY 0,1,A*B", "APPEND", "APPEND LONG", "APPEND LONG,BRUT", "APPEND LONG,BRUT,1A", "PROT", "PROT LONG.TXT", "PROT LONG.TXT,Z", "PROT LONG.TXT,DWA", "VERIFY OUI", "VERIFY ONE", "VERIFY O", "VERIFY ON,1",
        "LINK", "LINK SQLDOS,1", "FORMAT", "FORMAT 5", "FORMAT A", "FORMAT 1,ABCDEFGHIJKL", "FORMAT 1,A.B", "FORMAT 1,A,B", "FORMAT 1,A,1,2", "FORMAT 1A", "TTYSET BS", "TTYSET XX=1", "TTYSET BS=100", "TTYSET DP=256", "TTYSET PS=Z", "TTYSET DL=5 BS=G", "TTYSET BS 8", "RECUP", "RECUP 4", "RECUP A", "RECUP 1,2"};
    for (int i = 0; i < (int)(sizeof faux / sizeof *faux); i++) { intacte(0, faux[i]); if (!strstr(sortie, "Commande mal")) verifie(false, "« %s » accepté : %.150s", faux[i], sortie); }
    verifie(lit8(0xCC00) == 8 && lit8(0xCC01) == 0x18, "TTYSET change avant la faute");
    m->fdc.disk[0]->dirty = false;
    /* SAVE */
    for (int i = 0; i < 0x1000; i++) met8(0x2000 + i, i * 5 + i / 256);
    memcpy(d, m->ram + 0x2000, 0x1000);
    commande("SAVE ESSAI,2000,2456,2010", 60); montre("0.ESSAI.BIN ENREGISTRE"); controle(0, "SAVE", false); memset(m->ram + 0x2000, 0, 0x1000);
    commande("GET ESSAI", 60); verifie(!memcmp(m->ram + 0x2000, d, 0x457) && !lit8(0x2457) && lit8(0xCC1D) && lit16(0xCC1E) == 0x2010, "SAVE puis GET");
    commande("SAVE ESSAI,2000,2000\nN", 60); montre("REMPLACER"); { const fiche_t *f = cherche(0, "ESSAI.BIN"); verifie(f && f->secteurs == 5 && f->mo == 12, "refusé, mais remplacé : %d", f ? f->secteurs : -1); }
    commande("SAVE ESSAI,2000,20F9\nO", 60); { const uint8_t v[] = {2, 0x20, 0, 250}; memcpy(d + 0x2000, v, 4); memcpy(d + 0x2004, d, 250); voit(0, "ESSAI.BIN", d + 0x2000, 254, 0); } absent(0, "SQTEMP.TMP"); controle(0, "SAVE, remplacé", false);
    intacte(0, "SAVE PETIT,2000,2000"); montre("contre l'effacement"); intacte(0, "SAVE X,C000,C100"); montre("C100"); intacte(0, "SAVE X,C6FF,D000"); montre("C100"); commande("SAVE ROM,FF00,FFFF", 60); montre("ENREGISTRE"); commande("SAVE BAS,C000,C0FF", 60); montre("ENREGISTRE"); commande("SAVE HAUT,C700,C701", 60); montre("ENREGISTRE");
    commande("SAVE 1.UN,3000,3000:DATE", 60); montre("1.UN.BIN"); montre("28 DECEMBRE 26"); controle(1, "SAVE 1", false);
    /* BUILD */
    commande("BUILD NOTE:DATE\nPremi\x7F\x7Fier  essai\n\n   fin\n#\n", 60); montre("0.NOTE.TXT ECRIT"); montre("28 DECEMBRE 26"); voit(0, "NOTE.TXT", (const uint8_t *)"Preier\x09\x02" "essai\r\r\x09\x03" "fin\r", 21, 0); controle(0, "BUILD", false);
    intacte(0, "BUILD NOTE"); montre("existe"); commande("LIST NOTE", 60); montre("Preier  essai\r\n\r\n   fin");
    /* PROT */
    commande("PROT NOTE.TXT,DW", 60); montre("PROTEGE : WD"); { const fiche_t *f = cherche(0, "NOTE.TXT"); verifie(f && f->prot == 0xC0, "PROT DW"); } commande("PROT NOTE.TXT C", 60); montre("PROTEGE : WDC"); commande("PROT NOTE.TXT,XW", 60); montre("PROTEGE : W\r"); { const fiche_t *f = cherche(0, "NOTE.TXT"); verifie(f && f->prot == 0x80, "PROT XW"); }
    commande("PROT NOTE.TXT X", 60); montre("SANS PROTECTION"); intacte(0, "PROT RIEN.TXT,D"); montre("introuvable"); controle(0, "PROT", false);
    /* DELETE */
    commande("DELETE NOTE.TXT,ABSENT.BIN,PETIT.BIN,ROM.BIN,BAS.BIN:DATE\nNOO", 90); montre("0.NOTE.TXT : EFFACER"); montre("GARDE"); montre("0.ABSENT.BIN"); montre("introuvable"); montre("0.PETIT.BIN\r"); montre("contre l'effacement"); montre("0.ROM.BIN : EFFACER"); tait("DECEMBRE"); verifie(cherche(0, "NOTE.TXT") != NULL && cherche(0, "PETIT.BIN"), "DELETE efface trop"); absent(0, "ROM.BIN"); absent(0, "BAS.BIN"); controle(0, "DELETE", false);
    commande("DELETE 0.HAUT.BIN\no", 60); montre("EFFACE"); absent(0, "HAUT.BIN");
    /* RENAME */
    commande("RENAME NOTE.TXT,MEMO", 60); montre("0.MEMO.TXT"); verifie(cherche(0, "MEMO.TXT") != NULL, "RENAME"); absent(0, "NOTE.TXT"); commande("RENAME 1.UN.BIN,DEUX.DAT", 60); verifie(cherche(1, "DEUX.DAT") != NULL, "RENAME 1"); commande("RENAME 1.DEUX.DAT,1.TROIS", 60); verifie(cherche(1, "TROIS.DAT") != NULL, "RENAME 1, 1");
    intacte(0, "RENAME MEMO.TXT,LONG"); montre("existe"); intacte(0, "RENAME RIEN.TXT,LONGUE"); montre("introuvable"); intacte(0, "RENAME PETIT.BIN,GROS"); montre("contre l'"); controle(0, "RENAME", false);
    /* COPY d'un fichier */
    met8(0xCC0E, 3); met8(0xCC0F, 5); met8(0xCC10, 27);          /* un autre jour : la copie garde la date de l'original */
    commande("COPY PETIT.BIN,1", 90); montre("1.PETIT.BIN COPIE"); { const fiche_t *a = cherche(0, "PETIT.BIN"); fiche_t b = a ? *a : (fiche_t){0}; const fiche_t *c = cherche(1, "PETIT.BIN"); verifie(pareille(&b, c), "COPY : date, protections ou contenu"); } controle(1, "COPY", false);
    commande("COPY DIRECT.DAT,1.COPIE", 200); voit(1, "COPIE.DAT", binaire, 25200, 1); controle(1, "COPY direct", false); commande("COPY MEMO.TXT,MEMO2.TXT", 60); { const fiche_t *a = cherche(0, "MEMO.TXT"); fiche_t b = a ? *a : (fiche_t){0}; verifie(pareille(&b, cherche(0, "MEMO2.TXT")), "COPY sur la même disquette"); }
    intacte(0, "COPY MEMO.TXT,MEMO.TXT"); montre("existe"); intacte(0, "COPY MEMO.TXT,0"); montre("existe"); intacte(1, "COPY RIEN.TXT,1"); montre("introuvable"); intacte(1, "COPY VIDE.TXT,1"); montre("VIDE"); intacte(1, "COPY PETIT.BIN,1"); montre("contre l'effacement"); intacte(1, "COPY MEMO.TXT,1.LONG\nN"); montre("GARDE");
    commande("COPY MEMO.TXT,1.LONG\nO", 90); montre("1.LONG.TXT COPIE"); { const fiche_t *a = cherche(0, "MEMO.TXT"); fiche_t b = a ? *a : (fiche_t){0}; verifie(pareille(&b, cherche(1, "LONG.TXT")), "COPY : remplacé"); } absent(1, "SQTEMP.TMP"); controle(1, "COPY, remplacé", false); controle(0, "COPY", false);
    /* COPY d'un disque à l'autre */
    disque("creer dest.imd -n DEST"); insere(1, "dest.imd"); commande("COPY 0,1,.TXT,D", 400); montre("1.LONG.TXT COPIE"); montre("1.DIRECT.DAT COPIE"); montre("0.VIDE.TXT VIDE"); montre("1.DATE.CMD COPIE"); tait("PETIT"); controle(1, "COPY 0,1", false);
    { static fiche_t a[400], b[400]; int na = fiches(0, a, 400), nb = fiches(1, b, 400), k = 0; for (int i = 0; i < nb; i++) k += pareille(fiche(a, na, b[i].nom), &b[i]); verifie(nb > 6 && k == nb, "COPY 0,1 : %d fichiers justes sur %d", k, nb); char s[40]; sprintf(s, "%d FICHIER(S) COPIE(S)", nb); montre(s); }
    met8(0xCC0E, 12); met8(0xCC0F, 28); met8(0xCC10, 26);
    commande("COPY 0,1,.TXT:DATE\nNNNNNNN", 200); montre("0 FICHIER(S)"); montre("28 DECEMBRE 26");
    /* disquette pleine : l'ancien reste, le nouveau incomplet disparaît */
    disque("creer dest.imd -n DEST -s -f 1"); disque("ajouter dest.imd -b donnees A.BIN"); disque("ajouter dest.imd -b donnees B.BIN"); disque("ajouter dest.imd -b donnees C.BIN"); disque("ajouter dest.imd -b petit DIRECT.DAT"); insere(1, "dest.imd");
    commande("COPY DIRECT.DAT,1\nO", 200); montre("pleine"); montre("INCOMPLET, EFFACE"); absent(1, "SQTEMP.TMP"); voit(1, "DIRECT.DAT", binaire, 1260, 0); controle(1, "COPY, pleine", false); commande("COPY 0,1\nN", 900); montre("pleine"); controle(1, "COPY 0,1, pleine", false);
    /* source abîmée */
    insere(1, NULL); disque("creer dest.imd -n DEST"); insere(0, "numero.imd"); insere(1, "dest.imd"); commande("COPY 0,1,P", 200); montre("1.PETIT.BIN INCOMPLET, EFFACE"); montre("1.PROG.CMD COPIE"); absent(1, "PETIT.BIN"); verifie(cherche(1, "PROG.CMD") != NULL, "suite après une source abîmée"); controle(1, "source abîmée", false);
    /* APPEND */
    insere(0, "cas.imd"); commande("APPEND LONG,BRUT,LONG,TOUT", 200); montre("0.TOUT.TXT ECRIT"); controle(0, "APPEND", false);
    { int e, n; verifie(!ouvre(FCB1, 0, "TOUT.TXT"), "TOUT"); n = octets(FCB1, d, 70000, &e); verifie(e == 8 && n == 2 * ntexte + 16 && !memcmp(d, texte, (size_t)ntexte) && !memcmp(d + ntexte, "ABC     D  EF G\r", 16) && !memcmp(d + ntexte + 16, texte, (size_t)ntexte), "APPEND : %d octets, erreur %d", n, e); fms(FCB1, 4, 0); }
    commande("APPEND PROG.CMD,SANSLAN.CMD,1.DOUBLE.BIN", 60); memset(m->ram + 0x2000, 0, 16); commande("GET 1.DOUBLE", 60); verifie(lit8(0x2000) == 1 && lit8(0x2003) == 0x2F && lit16(0xCC1E) == 0x2000, "APPEND de binaires");
    intacte(0, "APPEND LONG,BRUT,TOUT"); montre("existe"); intacte(0, "APPEND LONG,RIEN,NEUF"); montre("introuvable"); intacte(0, "APPEND LONG,BRUT,LONG"); montre("existe");
    /* VERIFY, TTYSET */
    commande("VERIFY OFF", 60); montre("NON"); verifie(!lit8(0xD435), "VERIFY OFF"); commande("VERIFY", 60); montre("NON"); commande("verify on", 60); montre("OUI"); verifie(lit8(0xD435), "VERIFY ON");
    commande("TTYSET", 60); montre("BS=08 DL=18 EL=3A DP=0 WD=0 NL=00 \r\nTB=00 BE=08 EJ=00 PS=N ES=1B"); commande("TTYSET WD=64,PS=Y DP=24,BS=7F", 60); verifie(lit8(0xCC04) == 64 && !lit8(0xCC09) && lit8(0xCC03) == 24 && lit8(0xCC00) == 0x7F && lit8(0xCC01) == 0x18, "TTYSET"); commande("TTYSET", 60); montre("DP=24 WD=64"); montre("PS=Y"); commande("TTYSET WD=0 PS=N DP=0 BS=8", 60);
    { bool nul = true; for (int a = 0xC700; a < 0xC840; a++) nul &= !lit8(a); verifie(nul, "une commande déborde en C700"); }
}

static void neuves(void)                                      /* FORMAT, LINK */
{
    char c[1200];
    permis = true;
    if (!demarre("cas.imd", NULL)) return;
    met8(0xCC0E, 7); met8(0xCC0F, 14); met8(0xCC10, 89);
    /* disquette vierge ; le résultat doit être celui de disque.c, au secteur et à l'ordre près */
    insere(1, "deux.imd"); disk_free(m->fdc.disk[1]); m->fdc.disk[1] = disk_blank();
    intacte(1, "FORMAT 1\nN"); montre("PAS DE VOLUME"); montre("RIEN N'EST FAIT"); intacte(1, "FORMAT 1\nOFORMA"); montre("RIEN N'EST FAIT"); intacte(1, "FORMAT 1\nOFORMATS"); montre("RIEN N'EST FAIT"); intacte(0, "FORMAT 0\nOFORMAT"); montre("REFUSE"); intacte(0, "FORMAT 2\nOFORMAT"); montre("absent"); intacte(0, "FORMAT 3\nOFORMAT"); montre("absent");
    uint64_t t = m->cycles;
    commande("FORMAT 1,neuve,1234:DATE\nOformat", 900); montre("FORMATE, 1248 SECTEUR(S)"); montre("14 JUILLET 89"); tait("MAUVAISE"); printf("  FORMAT : %.0f s\n", chrono(t)); controle(1, "FORMAT", false);
    disque("creer modele.imd -n NEUVE -v 1234 -d 14/07/89"); disque("ajouter modele.imd -b petit X.SYS"); disque("amorce modele.imd ../amorce.bin X.SYS");
    disque("creer modele2.imd -n NEUVE -v 1234 -d 14/07/89");
    { char p[512]; snprintf(p, sizeof p, "%s/essais/modele2.imd", dossier); disk_t *v = disk_open(p); int faux = 0; uint8_t am[256] = {0}; snprintf(p, sizeof p, "%s/amorce.bin", dossier); FILE *f = fopen(p, "rb"); if (!f || !fread(am, 1, 256, f)) exit(2); fclose(f);
      memcpy(v->t[0][0]->s[0].data, am, 256);
      for (int i = 0; i < 40; i++) for (int h = 0; h < 2; h++) { const track_t *a = v->t[i][h], *b = m->fdc.disk[1]->t[i][h]; if (!b || a->dd != b->dd || a->count != b->count) { faux++; continue; } for (int s = 0; s < a->count; s++) faux += a->s[s].c != b->s[s].c || b->s[s].h != h || a->s[s].r != b->s[s].r || b->s[s].n != 1 || b->s[s].bad || memcmp(a->s[s].data, b->s[s].data, 256); }
      verifie(!faux && !m->fdc.disk[1]->t[40][0], "FORMAT : %d secteurs ne valent pas ceux de disque.c", faux); disk_free(v); }
    /* elle ne démarre pas, puis si */
    sauve(1, "neuve.imd"); sauve(0, "source.imd"); allume("neuve.imd", NULL); verifie(cours(60) == MONITEUR && strstr(sortie, "PAS DE SYSTEME"), "sans système : %.80s", sortie);
    if (!demarre("source.imd", "neuve.imd")) return;
    commande("CAT 1", 60); montre("NEUVE  NUMERO 1234"); montre("0 FICHIER(S), 1248"); intacte(1, "LINK 1.SQLDOS"); montre("introuvable"); commande("COPY 0,1,SQLDOS,ERRORS,CAT,LIST", 400); montre("4 FICHIER(S)"); intacte(1, "LINK 1.ERRORS"); montre("PAS UN SYSTEME"); commande("LINK 1.SQLDOS", 60); montre("1.SQLDOS.SYS DEMARRERA"); controle(1, "LINK", false);
    sauve(1, "neuve.imd"); if (demarre("neuve.imd", NULL)) { montre("SQLDOS 2026.1"); commande("CAT", 60); montre("4 FICHIER(S)"); commande("LIST RIEN", 60); montre("Fichier introuvable"); }
    /* amorçage étranger : LINK n'y touche pas */
    if (!demarre("source.imd", "simple.imd")) return;
    for (int i = 0; i < 10; i++) if (m->fdc.disk[1]->t[0][0]->s[i].r == 1) m->fdc.disk[1]->t[0][0]->s[i].data[3] = 0;
    intacte(1, "LINK 1.SQLDOS"); montre("ETRANGER");
    /* une disquette à une face et en simple densité devient ordinaire ; son nom est montré */
    insere(1, "simple1.imd"); commande("FORMAT 1\nOFORMAT", 900); montre("VOLUME ACTUEL : PETITE"); montre("1248"); controle(1, "FORMAT sur une disquette simple", false); commande("CAT 1", 60); montre("SANSNOM  NUMERO 1");
    commande("COPY LONG.TXT,1", 200); montre("COPIE"); controle(1, "COPY après FORMAT", false);
    /* pistes mauvaises : au début, au milieu, deux de suite, à la fin */
    static const struct { int p[4], n; } mauv[] = {{{1, 0, 0, 0}, 1}, {{20, 21, 5, 0}, 3}, {{39, 38, 1, 10}, 4}};
    for (int i = 0; i < 3; i++) {
        insere(1, "deux.imd"); memset(mauvaise, 0, sizeof mauvaise); for (int k = 0; k < 4; k++) if (mauv[i].p[k]) mauvaise[mauv[i].p[k]] = true;
        commande("FORMAT 1,TROUEE\nOFORMAT", 1500); sprintf(c, "%d PISTE(S) MAUVAISE(S)", mauv[i].n); montre(c); sprintf(c, "%d SECTEUR(S)", (39 - mauv[i].n) * 32); montre(c); memset(mauvaise, 0, sizeof mauvaise); controle(1, "pistes mauvaises", true); verifie(libres(1) == (39 - mauv[i].n) * 32, "pistes mauvaises : %d libres", libres(1));
        for (int k = 0; k < 4; k++) if (mauv[i].p[k]) for (int h = 0; h < 2; h++) for (int s = 0; s < 16; s++) m->fdc.disk[1]->t[mauv[i].p[k]][h]->s[s].data[7] = 0xEE;
        static uint8_t gros[320000]; int e, n = 0; verifie(!cree(FCB1, 1, "TOUT.BIN", 1), "TOUT"); while (!(e = ecrit(FCB1, gros, 252)) && n < 2000) n++; verifie(e == 7 && n == (39 - mauv[i].n) * 32 && !fms(FCB1, 4, 0), "pistes mauvaises, remplir : %d, erreur %d", n, e); int touche = 0; for (int k = 0; k < 4; k++) if (mauv[i].p[k]) for (int h = 0; h < 2; h++) for (int s = 0; s < 16; s++) touche += m->fdc.disk[1]->t[mauv[i].p[k]][h]->s[s].data[7] != 0xEE; verifie(!touche, "piste mauvaise employée"); controle(1, "pistes mauvaises, rempli", true);
    }
    insere(1, "deux.imd"); mauvaise[0] = true; commande("FORMAT 1\nOFORMAT", 300); montre("PISTE 0 MAUVAISE"); mauvaise[0] = false;
    insere(1, "deux.imd"); m->fdc.disk[1]->protect = true; commande("FORMAT 1\nOFORMAT", 300); montre("PROTEGEE OU ABSENTE"); verifie(!m->fdc.disk[1]->dirty, "FORMAT d'une disquette protégée");
    insere(1, NULL); commande("FORMAT 1\nOFORMAT", 300); montre("PROTEGEE OU ABSENTE");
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
    vide(); squale_type(m, "d"); images(400); montre("SQLDOS 2026.1"); squale_type(m, "\n"); images(100); montre("+++");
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


/* Densité, avec un moniteur qui la dit, puis avec ceux qui ne la disent pas */
static bool redemarre(const char *image)                      /* MON, autre disquette, puis D au vrai clavier du moniteur */
{
    vrai_clavier = true;
    squale_type(m, "mon\n"); images(100);
    verifie(m->cpu.pc >= 0xF000, "MON ne mène pas au moniteur");
    insere(0, image); vide();
    squale_type(m, "d"); images(20);
    vrai_clavier = false; tape("\n");
    int r = cours(60);
    return verifie(r == ATTENTE && ns > 3 && !strcmp(sortie + ns - 3, "+++") && strstr(sortie, "SQLDOS 2026.1"), "%s ne redémarre pas par D (%d) : %.60s", image, r, sortie);
}
static void change(int n, const char *ou) { verifie(inversions == n, "moniteur %d, %s : %d changements de densité au lieu de %d", muet, ou, inversions, n); inversions = 0; }

static void densite(void)
{
    static const struct { const char *nom; int dd; } f[] = {{"cas.imd", 1}, {"uneface.imd", 1}, {"simple.imd", 0}, {"simple1.imd", 0}};
    for (muet = 0; muet < 4; muet++) {
        eteint(); permis = false;
        for (int i = 0; i < 4; i++) {
            const int k = (i + 1) % 4;
            inversions = 0;
            if (demarre(f[i].nom, NULL)) {                    /* à l'allumage, la simple est en cours */
                for (int j = 0; j < 2; j++) { commande("CAT", 60); montre("LIBRE(S)"); }
                change(f[i].dd, f[i].nom);
                if (redemarre(f[k].nom)) { commande("CAT", 60); montre("LIBRE(S)"); change(f[i].dd != f[k].dd, "D"); }
            }
        }
        /* copies d'une densité à l'autre, dans les deux sens */
        permis = true;
        for (int i = 0; i < 2; i++) {
            const char *cmd = i ? "1.COPY" : "COPY";
            char c[80];
            inversions = 0;
            if (!demarre(i ? "simple.imd" : "cas.imd", i ? "cas.imd" : "simple.imd")) continue;
            snprintf(c, sizeof c, "%s %d.LONG.TXT,%d.NEUF", cmd, i, !i); commande(c, 200); montre("COPIE");
            snprintf(c, sizeof c, "%s %d.DIRECT.DAT,%d.RETOUR", cmd, !i, i); commande(c, 200); montre("COPIE");
            static fiche_t t[2][400];
            int n[2]; for (int l = 0; l < 2; l++) { controle(l, "copie entre densités", false); n[l] = fiches(l, t[l], 400); }
            verifie(pareille(fiche(t[i], n[i], "LONG.TXT"), fiche(t[!i], n[!i], "NEUF.TXT")) && pareille(fiche(t[!i], n[!i], "DIRECT.DAT"), fiche(t[i], n[i], "RETOUR.DAT")), "moniteur %d : copies différentes", muet);
            change(1, "copies");
        }
        /* FORMAT, la double densité étant ou non en cours, puis COPY, LINK et démarrage */
        for (int i = 0; i < 2; i++) {
            if (!demarre("cas.imd", i ? "uneface.imd" : "simple1.imd")) continue;
            commande("LIST 1.LONG,1-2", 60); montre("ligne 2"); inversions = 0;
            commande("FORMAT 1\nOFORMAT", 900); montre("FORMATE, 1248"); tait("MAUVAISE"); change(!i, "FORMAT"); controle(1, "FORMAT", false);
            commande("COPY 0,1,SQLDOS,ERRORS,CAT,LIST", 400); montre("4 FICHIER(S)");
            commande("LINK 1.SQLDOS", 60); montre("DEMARRERA"); controle(1, "LINK", false);
            sauve(1, "neuve.imd");
            if (demarre("neuve.imd", NULL) && redemarre("neuve.imd")) { commande("CAT", 60); montre("4 FICHIER(S)"); }
            /* piste 1 mauvaise : elle n'apprend rien sur la densité */
            if (!demarre("cas.imd", i ? "uneface.imd" : "simple1.imd")) continue;
            commande("LIST 1.LONG,1-2", 60); inversions = 0; mauvaise[1] = true;
            commande("FORMAT 1\nOFORMAT", 900); montre("1 PISTE(S) MAUVAISE(S)"); montre("1216 SECTEUR(S)"); mauvaise[1] = false; change(1 + i, "piste 1 mauvaise");
            if (!i) controle(1, "piste 1 mauvaise", true);   /* sinon le dernier essai l'a laissée en simple densité : disque.c n'y voit aucun secteur */
            commande("COPY LONG.TXT,1", 200); montre("COPIE"); commande("LIST 1.LONG,300-300", 60); montre("ligne 300");
        }
    }
    muet = 0;
}

int main(int argc, char **argv)
{
    static const struct { const char *nom; void (*f)(void); } groupes[] = {
        {"demarrage", demarrage}, {"interprete", interprete}, {"saisie", saisie}, {"entrees", entrees}, {"pages", pages}, {"commandes", commandes},
        {"fichiers", fichiers}, {"formats", formats}, {"defauts", defauts}, {"deux", deux}, {"densite", densite}, {"clavier", clavier}, {"ecriture", ecriture}, {"directs", directs}, {"epoque", epoque}, {"imprimante", imprimante}, {"reseau", reseau}, {"ecrire", ecrire}, {"neuves", neuves}, {"limites", limites}, {"recup", recup}, {"coupures", coupures}, {"hasard", au_hasard}};
    if (argc < 2) { fprintf(stderr, "essai_dos DOSSIER [groupe | rapide]\n"); return 2; }
    setvbuf(stdout, NULL, _IOLBF, 0);
    dossier = argv[1];
    prepare();
    for (size_t i = 0; i < sizeof groupes / sizeof *groupes; i++) {
        bool long_ = groupes[i].f == coupures || groupes[i].f == au_hasard;      /* plusieurs minutes : sautés par « rapide » */
        if (argc > 2 && (strcmp(argv[2], "rapide") ? strcmp(argv[2], groupes[i].nom) != 0 : long_)) continue;
        groupe = groupes[i].nom;
        permis = false;
        int e = essais, r = ratés;
        groupes[i].f();
        eteint();
        printf("%-12s %5d contrôles, %d ratés\n", groupe, essais - e, ratés - r);
    }
    printf("%d contrôles, %d ratés\n", essais, ratés);
    return ratés != 0 || !essais;
}
