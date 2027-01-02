/* SPDX-License-Identifier: EUPL-1.2 */
/* Remplace src/io/nano/busnet.c dans la version Windows : ce transport de NanoReseau est écrit pour POSIX.
 * La liaison à un bus distant (--nano-hote) y est refusée ; le coupleur et sa tête locale marchent. */
#include "busnet.h"
busmaitre_t *busmaitre_ouvre(uint16_t port) { (void)port; return 0; }
uint16_t busmaitre_port(const busmaitre_t *m) { (void)m; return 0; }
void busmaitre_tourne(busmaitre_t *m) { (void)m; }
void busmaitre_ferme(busmaitre_t *m) { (void)m; }
busposte_t *busposte_ouvre(mc6854_t *a, const char *h, uint16_t p) { (void)a; (void)h; (void)p; return 0; }
void busposte_tourne(busposte_t *p) { (void)p; }
void busposte_ferme(busposte_t *p) { (void)p; }
