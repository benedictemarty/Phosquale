/* SPDX-License-Identifier: EUPL-1.2 */
/* Coupleur fidèle relié à un bus distant (mode fidèle, F7) : le Squale, via son
 * coupleur nanofid relié par TCP à un répéteur (busmaitre), émet une trame qui
 * atteint une autre station sur le même bus. E/S du Squale par le décodage $F0B0. */
#include "squale.h"
#include "check.h"
#include "busnet.h"
#include "mc6854.h"
#include "nrp.h"
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static squale_t *m;
static void ecrit(uint16_t a, uint8_t v) { m->cpu.wr(m, a, v); }

int main(void)
{
    busmaitre_t *bus = busmaitre_ouvre(0);
    CHECK(bus != NULL);
    if (!bus) { printf("coupleur fidèle sur bus TCP : ÉCHEC\n"); return 1; }
    uint16_t port = busmaitre_port(bus);

    /* Le Squale : coupleur fidèle station 3, relié au répéteur distant. */
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    squale_plug_nanofid(m, nanofid_open(3));
    CHECK(m->nanofid != NULL);
    CHECK(nanofid_relie(m->nanofid, "127.0.0.1", port));

    /* Une autre station (poste 5) sur le même bus. */
    mc6854_t *B = mc6854_cree();
    mc6854_adresse(B, 5);
    busposte_t *pb = busposte_ouvre(B, "127.0.0.1", port);
    CHECK(pb != NULL);

    for (int i = 0; i < 20; i++) { busmaitre_tourne(bus); nanofid_run(m->nanofid, 0); busposte_tourne(pb); usleep(1000); }

    /* Le 6809 (simulé) écrit une trame dst=5 dans les registres Tx du coupleur. */
    uint8_t buf[NRP_TRAME_MAX];
    size_t f = nrp_info(buf, sizeof buf, 5, nrp_controle(NRP_CTR_ECHANGE, 0), 3,
                        (const uint8_t *)"PING", 4);
    for (size_t i = 0; i + 1 < f; i++) ecrit(0xF0B2, buf[i]);
    ecrit(0xF0B3, buf[f - 1]);

    for (int i = 0; i < 2000 && !(mc6854_lit(B, 0) & SR1_RDA); i++) {
        busmaitre_tourne(bus); nanofid_run(m->nanofid, 0); busposte_tourne(pb); usleep(1000);
    }

    CHECK(mc6854_lit(B, 0) & SR1_RDA);
    uint8_t rep[NRP_TRAME_MAX]; size_t r = 0;
    while ((mc6854_lit(B, 0) & SR1_RDA) && r < sizeof rep) rep[r++] = mc6854_lit(B, 2);
    CHECK_EQ(r, f);
    CHECK_EQ(nrp_dst(rep), 5);
    CHECK_EQ(nrp_exp(rep), 3);
    CHECK(!memcmp(nrp_charge(rep), "PING", 4));

    busposte_ferme(pb);
    mc6854_libere(B);
    squale_free(m); free(m);         /* squale_free ferme le coupleur (et sa liaison) */
    busmaitre_ferme(bus);
    return done("coupleur Nano-Réseau fidèle sur bus TCP");
}
