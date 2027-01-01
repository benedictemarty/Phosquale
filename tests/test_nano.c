/* SPDX-License-Identifier: EUPL-1.2 */
/* Coupleur Nano-Réseau : la carte vue du bus du Squale (F0B0-F0BF), sans transport réseau.
 * On tient ici le rôle du maître avec nano_deliver (vers le poste) et nano_take (du poste). */
#include "check.h"
#include "state.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

enum { ETAT = 0xF0B0, DONNEE = 0xF0B1, SIGN = 0xF0B2, VERS = 0xF0B3 };
static bool cartouche_ok;                                    /* la cartouche poste a bien démarré */
static squale_t *m;
static config_t c;
static nano_t *card;

static void w(uint16_t a, uint8_t v) { m->cpu.wr(m, a, v); }
static uint8_t r(uint16_t a) { return m->cpu.rd(m, a); }

static void test_absente(void)                               /* sans carte : tout le bloc répond $FF */
{
    for (int a = 0xF0B0; a < 0xF0C0; a++) { CHECK_EQ(r((uint16_t)a), 0xFF); w((uint16_t)a, 0x55); CHECK_EQ(r((uint16_t)a), 0xFF); }
}

static void test_registres(void)
{
    /* signature, version et état recopiés sur tout le bloc (indice a & 3) */
    for (int a = 0xF0B0; a < 0xF0C0; a += 4) {
        CHECK_EQ(r((uint16_t)(a + NR_SIGNATURE)), NR_SIGNATURE_VAL);
        CHECK_EQ(r((uint16_t)(a + NR_VERSION)), NR_VERSION_VAL);
        CHECK_EQ(r((uint16_t)a), N_LIBRE);                   /* files vides, hors ligne */
    }
    CHECK_EQ(r(0xF0A0), 0xFF);                               /* la carte Wi-Fi n'est pas là */
    w(SIGN, 0); w(VERS, 0);                                  /* signature et version : lecture seule */
    CHECK_EQ(r(SIGN), NR_SIGNATURE_VAL); CHECK_EQ(r(VERS), NR_VERSION_VAL);
}

static void test_liaison(void)
{
    nano_set_station(card, 7); CHECK_EQ(nano_station(card), 7);
    nano_set_link(card, true); CHECK_EQ(r(ETAT), N_LIBRE | N_CONNECTE);
    nano_set_master(card, true); CHECK_EQ(r(ETAT), N_LIBRE | N_CONNECTE | N_MAITRE);
    nano_set_master(card, false); nano_set_link(card, false); CHECK_EQ(r(ETAT), N_LIBRE);
}

static void test_recu(void)                                  /* maître -> poste */
{
    const uint8_t msg[] = {1, 2, 3, 0x4E, 0xFF, 0};
    CHECK(!(r(ETAT) & N_RECU));
    CHECK_EQ(nano_deliver(card, msg, sizeof msg), sizeof msg);
    CHECK(r(ETAT) & N_RECU);
    CHECK_EQ(squale_peek(m, DONNEE), msg[0]);                /* regarder ne consomme pas */
    CHECK_EQ(squale_peek(m, DONNEE), msg[0]);
    for (size_t i = 0; i < sizeof msg; i++) { CHECK(r(ETAT) & N_RECU); CHECK_EQ(r(DONNEE), msg[i]); }
    CHECK(!(r(ETAT) & N_RECU));
    CHECK_EQ(r(DONNEE), 0xFF);                               /* file vide */
}

static void test_emis(void)                                  /* poste -> maître */
{
    uint8_t got[8];
    CHECK(r(ETAT) & N_LIBRE);
    for (uint8_t i = 0; i < 5; i++) w(DONNEE, (uint8_t)(0x10 + i));
    CHECK_EQ(nano_take(card, got, sizeof got), 5);
    for (uint8_t i = 0; i < 5; i++) CHECK_EQ(got[i], 0x10 + i);
    CHECK_EQ(nano_take(card, got, sizeof got), 0);           /* plus rien à prendre */
}

static void test_raz(void)                                   /* commande N_CMD_RAZ : vide les deux files */
{
    const uint8_t msg[] = {9, 9, 9};
    uint8_t got[4];
    nano_deliver(card, msg, sizeof msg); w(DONNEE, 42);
    CHECK(r(ETAT) & N_RECU);
    w(ETAT, N_CMD_RAZ);
    CHECK(!(r(ETAT) & N_RECU));
    CHECK_EQ(nano_take(card, got, sizeof got), 0);
}

static void test_reset(void)                                 /* la remise à zéro du Squale vide les files */
{
    const uint8_t msg[] = {5, 6, 7};
    nano_deliver(card, msg, sizeof msg);
    CHECK(r(ETAT) & N_RECU);
    squale_reset(m);
    CHECK(!(r(ETAT) & N_RECU));
}

static void test_plein(void)                                 /* la file d'émission refuse le trop-plein (1024 octets) */
{
    uint8_t got[2048];
    for (int i = 0; i < 2000; i++) w(DONNEE, (uint8_t)i);
    CHECK_EQ(nano_take(card, got, sizeof got), 1024);
}

static void frames(int n) { while (n--) squale_frame(m); }

/* Pilote station 6809 (E21.3) : la cartouche « poste écho » renvoie à l'expéditeur la trame reçue.
 * Le test joue le maître : il livre une trame au coupleur (nano_deliver), laisse tourner l'émulateur,
 * puis reprend ce que le poste a émis (nano_take). Trame = [dst][src][type][long_h][long_b] + charge. */
static void test_cartouche(void)
{
    if (!squale_load_rom(m, "rom/moniteur.bin")) { printf("poste : moniteur libre absent, cartouche non essayée\n"); return; }
    if (!squale_load_cart(m, "cartouches/nanopost.rom")) { printf("poste : cartouche absente\n"); return; }
    squale_reset(m);                                         /* réinitialise aussi le coupleur */
    frames(120);                                             /* démarrage : le poste attend une trame */
    const uint8_t trame[] = {1, 5, 2, 0, 4, 'P', 'I', 'N', 'G'};   /* dst=1 src=5 type=DONNEES long=4 */
    CHECK_EQ(nano_deliver(card, trame, sizeof trame), sizeof trame);
    frames(60);                                              /* le poste lit et renvoie */
    uint8_t out[16];
    CHECK_EQ(nano_take(card, out, sizeof out), sizeof trame);
    CHECK_EQ(out[0], 5);                                     /* dst = expéditeur reçu */
    CHECK_EQ(out[1], 0);                                     /* src = 0 (le maître le réécrira) */
    CHECK_EQ(out[2], 2);                                     /* type DONNEES recopié */
    CHECK_EQ(out[3], 0); CHECK_EQ(out[4], 4);                /* longueur 4 */
    CHECK(!memcmp(out + 5, "PING", 4));
    cartouche_ok = true;
}

/* Bout à bout (glue Phosquale, E21 étape 3b) : l'émulateur (poste écho, station 1) relié à un maître en
 * mémoire, et un second poste d'essai (station 2). Le poste 2 envoie « PING » au poste 1, qui le renvoie.
 * Le transport du poste 1 est pompé par squale_frame (squale_step -> poste_tourne). */
static void test_bout(void)
{
    if (!cartouche_ok) { printf("poste : bout à bout non essayé (cartouche absente)\n"); return; }
    maitre_t *ma = maitre_ouvre(0);
    CHECK(ma != NULL);
    if (!ma) return;
    uint16_t port = maitre_port(ma);
    poste_t *p1 = poste_ouvre(card, "127.0.0.1", port, 1);   /* l'émulateur, station 1 */
    nano_t *n2 = nano_open();
    poste_t *p2 = poste_ouvre(n2, "127.0.0.1", port, 2);     /* poste d'essai, station 2 */
    CHECK(p1 && p2);
    squale_plug_nano_poste(m, p1);
    for (int i = 0; i < 20; i++) { maitre_tourne(ma); squale_frame(m); poste_tourne(p2); usleep(1000); }
    uint8_t tr[TRAME_MAX];
    size_t t = trame_ecrit(tr, sizeof tr, 1, 2, 2, (const uint8_t *)"PING", 4);   /* dst=1 type=DONNEES */
    for (size_t i = 0; i < t; i++) nano_write(n2, NR_DONNEE, tr[i]);
    uint8_t out[TRAME_MAX];
    size_t got = 0, total;
    for (int i = 0; i < 300 && got < TRAME_ENTETE; i++) {
        maitre_tourne(ma); squale_frame(m); poste_tourne(p2);
        while ((nano_read(n2, NR_ETAT) & N_RECU) && got < sizeof out) out[got++] = nano_read(n2, NR_DONNEE);
        if (got < TRAME_ENTETE) usleep(1000);
    }
    CHECK_EQ(trame_complete(out, got, &total), 1);
    CHECK_EQ(trame_dst(out), 2);                             /* revenu à l'expéditeur */
    CHECK_EQ(trame_src(out), 1);                             /* du poste 1, réécrit par le maître */
    CHECK_EQ(trame_long(out), 4);
    CHECK(total >= TRAME_ENTETE && !memcmp(trame_charge(out), "PING", 4));
    squale_plug_nano_poste(m, NULL);                         /* ferme p1 */
    poste_ferme(p2); nano_close(n2); maitre_ferme(ma);
}

int main(void)
{
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m); config_init(&c); CHECK(!c.nano);
    test_absente();
    card = nano_open();
    squale_plug_nano(m, card);
    test_registres();
    test_liaison();
    test_recu();
    test_emis();
    test_raz();
    test_reset();
    test_plein();
    test_cartouche();
    test_bout();
    squale_free(m); free(m);
    return done("coupleur Nano-Réseau");
}
