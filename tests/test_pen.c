/* SPDX-License-Identifier: EUPL-1.2 */
/* Crayon lumineux : séquence de l'EF9365 (notice, p. 18 et 19), points vus, interrupteur, instantané. */
#include "check.h"
#include "state.h"
#include <stdlib.h>
#include <string.h>

static squale_t *m;
static ef9365_t *e;
static void until(uint32_t tick) { while (e->tick != tick) ef_run(e, 1); }
static void fire(int cmd) { until(0); ef_write(e, 0, (uint8_t)cmd); ef_run(e, 1); }
static void field(void) { ef_run(e, EF_LINE * EF_LINES); }

int main(void)
{
    char msg[MSG_CAP];
    config_t c;
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    config_init(&c);
    e = &m->gdp;
    CHECK_EQ(ef_peek(e, 0) & 1, 1);
    /* écran noir, commande $09 : rien, la séquence finit avec l'affichage */
    squale_pen(m, 101, 30);
    CHECK_EQ(m->ay.in[0], 0xDF);                             /* interrupteur : bit 5 du port A, à la masse */
    fire(9); CHECK_EQ(ef_peek(e, 0) & 5, 4);                 /* crayon en route, prêt pour une autre commande */
    until(EF_LINE * (EF_FIRST + EF_VISIBLE) - 1); CHECK_EQ(ef_peek(e, 0) & 1, 0); ef_run(e, 1); CHECK_EQ(ef_peek(e, 0) & 1, 1);
    CHECK_EQ(ef_peek(e, 12), 0);
    /* $08 : écran blanc, le crayon voit partout ; X par quatre points avec un cycle de retard, Y depuis le bas */
    fire(8); until(EF_LINE * (EF_FIRST + 30) + 32 + 25); CHECK_EQ(ef_peek(e, 0) & 1, 0); ef_run(e, 1); CHECK_EQ(ef_peek(e, 0) & 1, 1);
    CHECK_EQ(ef_peek(e, 12), (25 + 1) << 2 | 1); CHECK_EQ(ef_read(e, 13), 225); CHECK_EQ(ef_read(e, 12), (25 + 1) << 2);       /* la lecture efface le bit 0 */
    squale_pen(m, 255, 255); fire(8); field(); CHECK_EQ(ef_read(e, 12), 1); CHECK_EQ(ef_read(e, 13), 0);          /* XLP repasse par 0 */
    /* commande donnée pendant l'affichage : attend l'image suivante */
    until(EF_LINE * EF_FIRST + 1); ef_write(e, 0, 8); until(0); CHECK_EQ(ef_peek(e, 0) & 1, 0); field(); CHECK_EQ(ef_peek(e, 0) & 1, 1);
    /* luminosité et tache de deux points */
    static const struct { uint8_t color, seen; } t[] = {{0, 1}, {1, 1}, {2, 1}, {3, 1}, {4, 1}, {5, 1}, {6, 0}, {7, 0}, {8, 1}, {10, 0}, {13, 1}, {14, 0}, {15, 0}};
    for (size_t i = 0; i < sizeof t / sizeof *t; i++) {
        e->vram[30 << 8 | 101] = t[i].color; squale_pen(m, 101, 30); fire(9); field(); CHECK_EQ(ef_read(e, 12) & 1, t[i].seen);
    }
    e->vram[30 << 8 | 101] = 0;
    squale_pen(m, 99, 32); fire(9); field(); CHECK(ef_peek(e, 12) & 1); CHECK_EQ(ef_read(e, 13), 225);
    squale_pen(m, 98, 30); fire(9); field(); CHECK(!(ef_read(e, 12) & 1));
    /* écriture rapide : pas d'affichage, rien à voir ; interruption par le bit 4 de CTRL1 */
    squale_pen(m, 101, 30); ef_write(e, 1, 4); fire(8); field(); CHECK(!(ef_read(e, 12) & 1));
    ef_write(e, 1, 0x10); ef_read(e, 0); fire(9); field(); CHECK_EQ(ef_read(e, 0) & 0xF0, 0x90); CHECK_EQ(ef_peek(e, 0) & 0xF0, 0);
    /* la commande $07 garde XLP et YLP */
    ef_write(e, 0, 7); CHECK_EQ(ef_peek(e, 13), 225); CHECK_EQ(ef_peek(e, 1), 0); field(); field();
    /* instantané au milieu de la séquence ; la position du crayon reste celle de l'utilisateur */
    fire(8); until(EF_LINE * (EF_FIRST + 10));
    CHECK(state_save(m, &c, "build/crayon.sqs", msg)); field(); CHECK_EQ(ef_read(e, 13), 225);
    squale_pen(m, -1, 0); CHECK_EQ(m->ay.in[0], 0xFF);
    CHECK_EQ(state_load(m, &c, "build/crayon.sqs", msg), STATE_OK); CHECK_EQ(e->pen, 0); CHECK_EQ(m->ay.in[0], 0xFF); CHECK_EQ(ef_peek(e, 0) & 1, 0);
    field(); CHECK_EQ(ef_peek(e, 0) & 1, 1); CHECK_EQ(ef_read(e, 13), 225);
    fire(8); field(); CHECK_EQ(ef_peek(e, 0) & 1, 1); CHECK(!(ef_peek(e, 12) & 1));                                 /* crayon écarté */
    squale_pen(m, 0, 256); CHECK_EQ(e->pen, 0); squale_pen(m, 256, 0); CHECK_EQ(e->pen, 0);
    squale_free(m);
    free(m);
    return done("crayon");
}
