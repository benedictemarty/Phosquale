/* SPDX-License-Identifier: EUPL-1.2 */
/* Coupleur Nano-Réseau : la carte vue du bus du Squale (F0B0-F0BF), sans transport réseau.
 * On tient ici le rôle du maître avec nano_deliver (vers le poste) et nano_take (du poste). */
#include "check.h"
#include "state.h"
#include <stdlib.h>
#include <string.h>

enum { ETAT = 0xF0B0, DONNEE = 0xF0B1, SIGN = 0xF0B2, VERS = 0xF0B3 };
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
    squale_free(m); free(m);
    return done("coupleur Nano-Réseau");
}
