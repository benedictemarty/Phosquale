/* SPDX-License-Identifier: EUPL-1.2 */
#include "pia6821.h"

static void level(pia6821_t *p, int n, bool v)
{
    if (p->p[n].c2 == v) return;
    p->p[n].c2 = v;
    if (p->c2) p->c2(p->ud, n, v);
}

void pia_reset(pia6821_t *p)
{
    for (int n = 0; n < 2; n++) {
        p->p[n].out = p->p[n].ddr = p->p[n].ctl = 0;
        level(p, n, true);                 /* entrée : tirée au niveau haut */
    }
}

uint8_t pia_peek(const pia6821_t *p, int r)
{
    const pia_port_t *q = &p->p[r >> 1 & 1];
    if (r & 1) return q->ctl;
    return q->ctl & 4 ? pia_pins(q) : q->ddr;
}

/* Accès qui déclenche C2 : lecture du port A, écriture du port B. Les modes 100 (attente de C1) et 101 (impulsion)
 * sont rendus de même, par une impulsion : le niveau de C2 entre les deux ne se voit pas sur le Squale. */
static void strobe(pia6821_t *p, int n)
{
    if ((p->p[n].ctl & 0x30) != 0x20) return;
    level(p, n, false);
    level(p, n, true);
}

uint8_t pia_read(pia6821_t *p, int r)
{
    uint8_t v = pia_peek(p, r);
    if (!(r & 1) && (p->p[r >> 1 & 1].ctl & 4)) {
        p->p[r >> 1 & 1].ctl &= 0x7F;      /* lire le port efface l'indicateur */
        if (!(r & 2)) strobe(p, 0);
    }
    return v;
}

void pia_c1(pia6821_t *p, int n) { p->p[n].ctl |= 0x80; }

void pia_write(pia6821_t *p, int r, uint8_t v)
{
    int n = r >> 1 & 1;
    pia_port_t *q = &p->p[n];
    if (r & 1) {
        q->ctl = (uint8_t)((q->ctl & 0x80) | (v & 0x3F));
        level(p, n, (v & 0x30) == 0x30 ? v & 8 : true);
    } else if (q->ctl & 4) {
        q->out = v;
        if (n) strobe(p, 1);
    } else q->ddr = v;
}
