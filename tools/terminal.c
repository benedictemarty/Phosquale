/* SPDX-License-Identifier: EUPL-1.2 */
/* Écrit cartouches/terminal.rom : petit terminal pour le modem, en texte simple ou Minitel sans dessins. Demande le moniteur 2R1. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

enum { ORG = 0xC100, SIZE = 1024, STATE = ORG + SIZE };       /* variables juste après le programme */
enum { MINITEL = STATE, SKIP, MOSAIC, LAST, REPEAT, POS, COUNT, BACK, ROW, COL, ROW0, COL0, HEAD, TAIL, ESCAPE, RING = 0xC600 };
/* COUNT : caractères LAST encore à écrire ; BACK : puis revenir en ROW0, COL0 ; ROW, COL : curseur, depuis 1 */
static uint8_t rom[SIZE];
static int pc = ORG, errors;
static struct { const char *name; int at; } labels[64];
static struct { const char *name; int at, wide; } refs[128];
static int nlabels, nrefs;

static void b(int v) { if (pc < ORG + SIZE) rom[pc - ORG] = (uint8_t)v; else errors++; pc++; }
static void w(int v) { b(v >> 8); b(v); }
static void L(const char *n) { labels[nlabels].name = n; labels[nlabels++].at = pc; }
static void ref(const char *n, int wide) { refs[nrefs].name = n; refs[nrefs].at = pc; refs[nrefs++].wide = wide; b(0); if (wide) b(0); }
static void op(int o, int v) { b(o); b(v); }                 /* immédiat de 8 bits */
static void ext(int o, int a) { b(o); w(a); }                /* étendu, ou immédiat de 16 bits */
static void br(int o, const char *n) { b(o); ref(n, 0); }
static void to(int o, const char *n) { b(o); ref(n, 1); }
static void swi(int n) { b(0x3F); b(n); }
static void put(int v) { op(0x86, v); swi(0x01); }           /* LDA # ; afficher A */
static void message(const char *n) { to(0x8E, n); swi(0x40); }
static void text(const char *n, const char *s) { L(n); while (*s) b(*s++); b(4); }

enum { BRA = 0x20, BHI = 0x22, BLS = 0x23, BCC = 0x24, BCS = 0x25, BNE = 0x26, BEQ = 0x27, BSR = 0x8D, JMP = 0x7E, JSR = 0xBD, RTS = 0x39,
       LDAI = 0x86, LDAE = 0xB6, STAE = 0xB7, CMPA = 0x81, ANDA = 0x84, BITA = 0x85, SUBA = 0x80, ORAI = 0x8A, CLRE = 0x7F, TSTE = 0x7D, DECE = 0x7A,
       LDBE = 0xF6, LDXI = 0x8E, INCE = 0x7C, CMPBE = 0xF1 };

static void program(void)
{
    /* le moniteur n'a chargé que 256 octets : relire la cartouche entière */
    ext(CLRE, 0xF049); ext(CLRE, 0xF048);                    /* U72, port A en entrée */
    op(LDAI, 0x2C); ext(STAE, 0xF049);                       /* CA2 : une impulsion par lecture */
    op(LDAI, 0x3C); ext(STAE, 0xF047); op(LDAI, 0x34); ext(STAE, 0xF047);     /* compteurs à zéro */
    ext(LDXI, ORG);
    L("copie"); ext(LDAE, 0xF048); b(0xA7); b(0x80);         /* STA ,X+ */
    ext(0x8C, ORG + SIZE); br(BNE, "copie");

    L("debut");
    put(4); put(0); put(5); put(7); put(23); put(12);        /* blanc sur noir, mode page, efface */
    message("titre");
    swi(0x00); op(ANDA, 0x5F);
    ext(CLRE, MINITEL); op(CMPA, 'O'); br(BNE, "regle"); ext(0x7C, MINITEL);  /* INC */
    L("regle");
    ext(CLRE, SKIP); ext(CLRE, MOSAIC); ext(CLRE, LAST); ext(CLRE, REPEAT); ext(CLRE, POS); ext(CLRE, COUNT); ext(CLRE, BACK); ext(CLRE, HEAD); ext(CLRE, TAIL); ext(CLRE, ESCAPE);
    message("appel");
    op(LDAI, 0x22); swi(0x47);                               /* 7 bits, parité paire, 1 arrêt */
    op(LDAI, 0x42); swi(0x47);                               /* prend la ligne, émission à 75 bauds (bit 4 de REG1 à 0) */
    L("attend");                                             /* porteuse */
    ext(LDAE, 0xF050); ext(LDBE, 0xF051); op(BITA, 4); br(BEQ, "ligne");
    swi(0x03); br(BEQ, "attend"); swi(0x00); op(CMPA, 27); br(BNE, "attend"); to(JMP, "fin");
    L("ligne");
    put(21);                                                 /* curseur éteint : le moniteur redessinerait la lettre effacée qu'il cache */
    op(LDAI, 12); ext(STAE, RING); ext(INCE, HEAD);          /* premier caractère à traiter : effacement */

    L("boucle");
    br(BSR, "recoit");
    ext(LDAE, 0xF000); op(BITA, 4); br(BEQ, "boucle");       /* écran occupé : continuer à recevoir */
    ext(TSTE, COUNT); br(BEQ, "retour"); ext(DECE, COUNT); ext(LDAE, LAST); to(JSR, "ecrit"); br(BRA, "boucle");
    L("retour");
    ext(TSTE, BACK); br(BEQ, "un"); ext(CLRE, BACK);
    ext(LDAE, ROW0); ext(STAE, ROW); ext(LDAE, COL0); ext(STAE, COL); to(JSR, "place"); br(BRA, "boucle");
    L("un");
    ext(LDBE, TAIL); ext(CMPBE, HEAD); br(BEQ, "vide");
    ext(LDXI, RING); b(0x3A); b(0xA6); b(0x84); ext(INCE, TAIL);              /* ABX ; LDA ,X */
    to(JSR, "montre"); br(BRA, "boucle");
    L("recoit");                                             /* ACIA vers le tampon */
    ext(LDAE, 0xF050); op(BITA, 1); br(BEQ, "r1");
    ext(LDAE, 0xF051); op(ANDA, 0x7F); ext(LDXI, RING); ext(LDBE, HEAD); b(0x3A); b(0xA7); b(0x84); ext(INCE, HEAD);
    L("r1"); b(RTS);
    L("vide");
    ext(LDAE, 0xF050); op(BITA, 4); br(BNE, "coupe");
    swi(0x03); br(BEQ, "suite"); swi(0x00);
    ext(TSTE, ESCAPE); br(BNE, "apres"); op(CMPA, 27); br(BNE, "touche");
    ext(INCE, ESCAPE);                                       /* Échap : la touche suivante dira laquelle ; on reçoit toujours */
    L("suite"); to(JMP, "boucle");
    L("apres"); ext(CLRE, ESCAPE);
    b(0x1F); b(0x89); b(0xCA); b(0x90);                      /* TFR A,B ; ORB #$90 : chiffre, ou son signe si le clavier est verrouillé, en $B1-$B9 */
    b(0xC1); b(0xB1); br(BEQ, "fin");                        /* CMPB : Échap 1, Connexion/Fin */
    ext(TSTE, MINITEL); br(BNE, "code");
    b(0x34); b(0x02); op(LDAI, 27); swi(0x45); b(0x35); b(0x02); br(BRA, "emet");      /* texte : Échap puis la touche */
    L("code"); b(0x1F); b(0x98);                             /* TFR B,A */
    L("touche");
    ext(TSTE, MINITEL); br(BEQ, "emet");
    to(LDXI, "touches");                                     /* touche, puis code de fonction ; 0 : fin */
    L("cherche"); b(0x6D); b(0x84); br(BEQ, "autres");       /* TST ,X */
    b(0xA1); b(0x81); br(BEQ, "fonction"); br(BRA, "cherche");                /* CMPA ,X++ */
    L("fonction"); op(LDAI, 0x13); swi(0x45); b(0xA6); b(0x1F);               /* SEP, puis LDA -1,X */
    L("autres"); b(0x4D); br(0x2B, "suite");                 /* TSTA, BMI : ni caractère ni fonction */
    L("emet"); swi(0x45); to(JMP, "boucle");
    L("coupe"); message("coupure"); br(BRA, "raccroche");
    L("fin"); message("adieu");
    L("raccroche"); put(22); put(20); op(LDAI, 0x40); swi(0x47); swi(0x00); to(JMP, "debut");

    L("montre");                                             /* un caractère reçu, dans A */
    ext(TSTE, MINITEL); br(BEQ, "texte"); to(JMP, "videotex");
    L("texte"); op(CMPA, 32); br(BCS, "simple");
    L("affiche"); ext(STAE, LAST);
    L("ecrit"); swi(0x01);
    L("avance");
    ext(INCE, COL); ext(LDAE, COL); op(CMPA, 41); br(BNE, "rien"); op(LDAI, 1); ext(STAE, COL);
    L("descend");
    ext(INCE, ROW); ext(LDAE, ROW); op(CMPA, 26); br(BNE, "rien"); op(LDAI, 1); ext(STAE, ROW);
    ext(TSTE, MINITEL); br(BNE, "rien");                     /* en texte, la page pleine s'efface : défiler est trop lent pour 1 200 bauds */
    L("efface");
    ext(CLRE, MOSAIC); op(LDAI, 4); ext(STAE, 0xF000);       /* sans attendre l'EF9365 ; la boucle replacera le curseur */
    op(LDAI, 1); ext(STAE, ROW); ext(STAE, COL); ext(STAE, ROW0); ext(STAE, COL0); ext(STAE, BACK); b(RTS);
    L("place"); put(1); ext(LDAE, ROW); swi(0x01); ext(LDAE, COL); swi(0x01);
    L("rien"); b(RTS);
    L("simple");
    op(CMPA, 12); br(BEQ, "efface"); op(CMPA, 7); br(BCS, "rien"); op(CMPA, 13); br(BHI, "rien");
    b(0x34); b(0x02); swi(0x01); b(0x35); b(0x02);           /* PSHS A ; afficher ; PULS A */
    op(CMPA, 9); br(BEQ, "avance"); op(CMPA, 10); br(BEQ, "descend"); op(CMPA, 13); br(BNE, "s8");
    op(LDAI, 1); ext(STAE, COL); b(RTS);
    L("s8"); op(CMPA, 8); br(BNE, "s11"); ext(DECE, COL); br(BNE, "rien"); op(LDAI, 40); ext(STAE, COL); br(BRA, "monte");
    L("s11"); op(CMPA, 11); br(BNE, "rien");
    L("monte"); ext(DECE, ROW); br(BNE, "rien"); op(LDAI, 25); ext(STAE, ROW); b(RTS);

    L("videotex");
    ext(TSTE, REPEAT); br(BEQ, "v1"); ext(CLRE, REPEAT);     /* REP n */
    op(ANDA, 0x3F); ext(STAE, COUNT); br(BRA, "rien2");
    L("v1");
    ext(TSTE, POS); br(BEQ, "v2"); op(ANDA, 0x3F); ext(DECE, POS); br(BEQ, "colonne");       /* US ligne colonne */
    b(0x4D); br(BNE, "rang"); op(LDAI, 25);                  /* TSTA ; ligne 00 : en bas */
    L("rang"); ext(STAE, ROW); b(RTS);
    L("colonne"); ext(STAE, COL); to(JMP, "place");
    L("v2");
    ext(TSTE, SKIP); br(BEQ, "v3");
    op(CMPA, 27); br(BEQ, "v3");
    ext(LDBE, SKIP); b(0xC1); b(0xFF); br(BEQ, "echappe");   /* CMPB #$FF : octet qui suit ESC */
    ext(DECE, SKIP); b(RTS);
    L("echappe"); ext(CLRE, SKIP);
    op(CMPA, 0x39); br(BCS, "court"); op(CMPA, 0x3B); br(BHI, "attribut");
    op(SUBA, 0x38); ext(STAE, SKIP); b(RTS);                 /* protocoles : un à trois octets */
    L("court"); op(CMPA, 0x30); br(BCC, "rien2"); op(LDAI, 1); ext(STAE, SKIP); b(RTS);
    L("attribut");                                           /* $40-$47 encre, $50-$57 fond ; le reste est ignoré */
    b(0x1F); b(0x89); b(0xC4); b(0xF8);                      /* TFR A,B ; ANDB #$F8 */
    op(ANDA, 7); to(LDXI, "couleurs"); b(0xA6); b(0x86);     /* LDA A,X */
    b(0x1F); b(0x01); b(0xC1); b(0x40); br(BEQ, "encre");    /* TFR D,X : garde la couleur */
    b(0xC1); b(0x50); br(BNE, "rien2"); op(LDAI, 5); br(BRA, "teinte");
    L("encre"); op(LDAI, 4);
    L("teinte"); swi(0x01); b(0x1F); b(0x10); swi(0x01);     /* TFR X,D */
    L("rien2"); b(RTS);
    L("v3");
    op(CMPA, 32); br(BCS, "controle");
    ext(TSTE, MOSAIC); br(BEQ, "garde"); op(LDAI, 32);       /* mosaïques : laissées en blanc */
    L("garde"); to(JMP, "affiche");
    L("controle");
    to(LDXI, "codes");                                       /* code, variable de poids faible, valeur */
    L("suit"); b(0x6D); b(0x84); br(BEQ, "autre"); b(0xA1); b(0x84); br(BEQ, "change"); b(0x30); b(0x03); br(BRA, "suit");      /* LEAX 3,X */
    L("change"); b(0xE6); b(0x01); b(0xA6); b(0x02);         /* LDB 1,X ; LDA 2,X */
    ext(LDXI, STATE); b(0xA7); b(0x85);                      /* STA B,X */
    b(0xC1); b(POS - STATE); br(BNE, "rien2"); ext(CLRE, MOSAIC); b(RTS);
    L("autre");
    op(CMPA, 0x1E); br(BNE, "a1"); op(LDAI, 1); ext(STAE, ROW); ext(STAE, COL); to(JMP, "place");       /* RS : en haut à gauche */
    L("a1"); op(CMPA, 0x18); br(BNE, "a2");                  /* CAN : fin de ligne, espace par espace */
    ext(LDAE, ROW); ext(STAE, ROW0); ext(LDAE, COL); ext(STAE, COL0); op(LDAI, 41); ext(0xB0, COL); ext(STAE, COUNT);           /* SUBA COL */
    op(LDAI, 1); ext(STAE, BACK); op(LDAI, 32); ext(STAE, LAST); b(RTS);
    L("a2"); to(JMP, "simple");

    L("codes");
    b(0x0E); b(MOSAIC - STATE); b(1); b(0x0F); b(MOSAIC - STATE); b(0); b(0x12); b(REPEAT - STATE); b(1); b(0x13); b(SKIP - STATE); b(1);
    b(0x19); b(SKIP - STATE); b(1); b(0x1B); b(SKIP - STATE); b(0xFF); b(0x1F); b(POS - STATE); b(2); b(0);
    L("couleurs"); b(7); b(3); b(5); b(1); b(6); b(2); b(4); b(0);
    L("touches");                                            /* celles de SQTEL, d'après sa page d'aide ; $B2-$B9 : Échap 2 à 9 */
    static const uint8_t keys[] = {13, 'A', 11, 'B', 10, 'H', 8, 'G', 127, 'E', 0xB2, 'E', 0xB3, 'G', 0xB4, 'C', 0xB6, 'F', 0xB7, 'D', 0xB8, 'B', 0xB9, 'H', 0};
    for (size_t i = 0; i < sizeof keys; i++) b(keys[i]);
    text("titre", "TERMINAL\r\n\nEchap 1 raccroche\r\nMinitel (O/N) ? ");
    text("appel", "\r\nAppel...\r\n");
    text("coupure", "\r\nLigne coupee. Une touche...");
    text("adieu", "\r\nRaccroche. Une touche...");
}

int main(int argc, char **argv)
{
    memset(rom, 0xFF, sizeof rom);
    program();
    for (int i = 0; i < nrefs; i++) {
        int k = 0;
        while (k < nlabels && strcmp(labels[k].name, refs[i].name)) k++;
        int at = refs[i].at - ORG, d = k < nlabels ? labels[k].at - refs[i].at - 1 : 999;
        if (k == nlabels || (!refs[i].wide && (d < -128 || d > 127))) { fprintf(stderr, "Étiquette %s : hors de portée\n", refs[i].name); errors++; continue; }
        if (refs[i].wide) { rom[at] = (uint8_t)(labels[k].at >> 8); rom[at + 1] = (uint8_t)labels[k].at; } else rom[at] = (uint8_t)d;
    }
    FILE *f = !errors && argc > 1 ? fopen(argv[1], "wb") : NULL;
    bool ok = f && fwrite(rom, 1, sizeof rom, f) == sizeof rom;
    if (f && fclose(f)) ok = false;
    if (!ok) fprintf(stderr, "Terminal non écrit (%d erreurs, %d octets)\n", errors, pc - ORG);
    return !ok;
}
