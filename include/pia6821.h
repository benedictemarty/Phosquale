/* SPDX-License-Identifier: EUPL-1.2 */
/* PIA 6821 : ports, directions, sorties CA2 et CB2. Les entrées CA1 et CB1 ne servent pas encore. */
#ifndef PHOSQUALE_PIA6821_H
#define PHOSQUALE_PIA6821_H
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t out, ddr, ctl, in;             /* in : niveau des broches vues de l'extérieur */
    bool c2;                               /* niveau de CA2 ou CB2 */
} pia_port_t;

typedef struct {
    pia_port_t p[2];
    void (*c2)(void *ud, int port, bool level);          /* appelé à chaque front */
    void *ud;
} pia6821_t;

void pia_reset(pia6821_t *p);
uint8_t pia_peek(const pia6821_t *p, int r);
uint8_t pia_read(pia6821_t *p, int r);
void pia_write(pia6821_t *p, int r, uint8_t v);
static inline uint8_t pia_pins(const pia_port_t *p) { return (uint8_t)((p->out & p->ddr) | (p->in & ~p->ddr)); }
#endif
