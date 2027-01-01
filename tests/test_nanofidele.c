/* SPDX-License-Identifier: EUPL-1.2 */
/* Coupleur Nano-Réseau fidèle intégré au Squale (mode fidèle, F6) : les E/S passent
 * par le décodage du bus en $F0B0 (registres du MC6854 + n° de station), une tête de
 * réseau locale sert un chargement de logiciel. Le « 6809 » est ici simulé par des
 * accès bus directs ; le temps du bus interne est avancé par nanofid_run. */
#include "squale.h"
#include "check.h"
#include "mc6854.h"
#include "nrp.h"
#include <stdlib.h>
#include <string.h>

static squale_t *m;
static void ecrit(uint16_t a, uint8_t v) { m->cpu.wr(m, a, v); }
static uint8_t lit(uint16_t a) { return m->cpu.rd(m, a); }

int main(void)
{
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);

    /* Coupleur fidèle, station 3, avec une tête locale détenant le logiciel « JEU ». */
    const uint8_t jeu[] = {0x20, 'J', 'E', 'U', 0x00, 0x42};
    squale_plug_nanofid(m, nanofid_open(3));
    CHECK(m->nanofid != NULL);
    CHECK(nanofid_tete(m->nanofid, "JEU", jeu, sizeof jeu));

    /* Décodage du bus : n° de station lisible en $F0B4, SR1 (émission prête) en $F0B0. */
    CHECK_EQ(lit(0xF0B4), 3);
    CHECK_EQ(lit(0xF0B0) & SR1_TDRA, SR1_TDRA);
    CHECK_EQ(lit(0xF0B0) & SR1_RDA, 0);

    /* Le 6809 (simulé) écrit une requête de chargement : dst=0 (maître), CTR=INIT,
     * exp=3, information = « JEU ». Octets en $F0B2 (suite), dernier en $F0B3 (fin). */
    uint8_t req[NRP_TRAME_MAX];
    size_t n = nrp_info(req, sizeof req, 0, nrp_controle(NRP_CTR_INIT, 0), 3,
                        (const uint8_t *)"JEU", 3);
    for (size_t i = 0; i + 1 < n; i++) ecrit(0xF0B2, req[i]);
    ecrit(0xF0B3, req[n - 1]);

    /* Laisse le coupleur, le bus partagé et la tête échanger. */
    nanofid_run(m->nanofid, 0);

    /* Réponse lue par la FIFO Rx en $F0B2. */
    CHECK(lit(0xF0B0) & SR1_RDA);
    uint8_t rep[NRP_TRAME_MAX];
    size_t r = 0;
    while ((lit(0xF0B0) & SR1_RDA) && r < sizeof rep) rep[r++] = lit(0xF0B2);
    CHECK_EQ(nrp_dst(rep), 3);          /* renvoyé au poste demandeur */
    CHECK_EQ(nrp_exp(rep), 0);          /* par le maître (station 0) */
    CHECK_EQ(nrp_a_info(r), 1);
    CHECK_EQ(r - NRP_ENTETE, sizeof jeu);
    CHECK(!memcmp(nrp_charge(rep), jeu, sizeof jeu));

    squale_free(m); free(m);
    return done("coupleur Nano-Réseau fidèle");
}
