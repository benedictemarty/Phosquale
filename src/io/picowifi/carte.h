/* SPDX-License-Identifier: EUPL-1.2 */
/* Les quatre registres vus par le Squale (docs/SPECIFICATION.md). Aucun matériel ici : sert aussi aux essais et à un émulateur.
 * Deux côtés, sans verrou : le bus (cœur 1) appelle carte_prepare, carte_lue et carte_ecrit ; le modem (cœur 0) appelle le reste.
 * Chaque indice n'a qu'un seul auteur. Tout est en ligne : le côté du bus doit tenir en mémoire vive. */
#ifndef CARTE_H
#define CARTE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { R_ETAT, R_DONNEE, R_SIGNATURE, R_VERSION };          /* R_ETAT en écriture : commande */
enum { E_RECU = 1, E_LIBRE = 2, E_SEULE = 4, E_SANS_WIFI = 8 };
enum { SIGNATURE = 0x50, INTERFACE = 1 };
enum { D_VIDE = 1, D_RACCROCHE = 2 };
enum { VERS_SQUALE = 4096, DU_SQUALE = 1024 };              /* puissances de deux */

#if defined(__arm__)
#define BARRIERE() __asm volatile ("dmb" ::: "memory")
#define BARRIERE_LEGERE() __asm volatile ("" ::: "memory")   /* le Cortex-M0+ ne change pas l'ordre des lectures */
#else
#define BARRIERE() __sync_synchronize()
#define BARRIERE_LEGERE() __sync_synchronize()
#endif

struct carte {
    volatile uint32_t rx_h, tx_t, faites;                    /* écrits par le modem */
    volatile uint32_t ligne;                                 /* E_SEULE, E_SANS_WIFI */
    volatile uint32_t rx_t, tx_h, demandes, demande;         /* écrits par le bus */
    volatile bool vue;                                       /* le Squale s'est servi de la carte */
    uint8_t rx[VERS_SQUALE], tx[DU_SQUALE];
};

/* ---------- côté bus ---------- */
/* les quatre réponses, calculées avant la lecture : le Squale n'attend pas (docs/MATERIEL.md). L'état d'abord : s'il annonce
 * un octet, la donnée lue ensuite est bien cet octet. */
static inline __attribute__((always_inline)) void carte_prepare(const struct carte *c, uint32_t pret[4])
{
    uint32_t e = c->ligne, t = c->rx_t;
    if (c->demandes == c->faites) {                          /* sinon occupée : ni reçu, ni libre */
        if (c->rx_h != t) e |= E_RECU;
        if (c->tx_h - c->tx_t < DU_SQUALE) e |= E_LIBRE;
    }
    BARRIERE_LEGERE();
    pret[R_DONNEE] = c->rx[t % VERS_SQUALE];
    pret[R_ETAT] = e;
}

/* après la lecture : passe à l'octet suivant, s'il avait été annoncé */
static inline __attribute__((always_inline)) void carte_lue(struct carte *c, unsigned a, const uint32_t pret[4])
{
    if (a == R_DONNEE && pret[R_ETAT] & E_RECU) c->rx_t = c->rx_t + 1;
    c->vue = true;
}

static inline __attribute__((always_inline)) void carte_ecrit(struct carte *c, unsigned a, uint8_t v)
{
    c->vue = true;
    if (a == R_DONNEE) {
        if (c->demandes != c->faites || c->tx_h - c->tx_t >= DU_SQUALE) return;
        c->tx[c->tx_h % DU_SQUALE] = v;
        BARRIERE();
        c->tx_h = c->tx_h + 1;
    } else if (a == R_ETAT) {
        uint32_t d = ((v & 3) == 3 ? D_VIDE : 0) | ((v & 0x60) == 0x40 ? D_RACCROCHE : 0);
        if (!d) return;
        c->demande = (c->demandes != c->faites ? c->demande : 0) | d;
        BARRIERE();
        c->demandes = c->demandes + 1;
    }
}

/* ---------- côté modem ---------- */
static inline size_t carte_place(const struct carte *c) { return VERS_SQUALE - (c->rx_h - c->rx_t); }

static inline size_t carte_envoie(struct carte *c, const uint8_t *d, size_t n)
{
    size_t p = carte_place(c);
    if (n > p) n = p;
    for (size_t i = 0; i < n; i++) c->rx[(c->rx_h + i) % VERS_SQUALE] = d[i];
    BARRIERE();
    c->rx_h = c->rx_h + (uint32_t)n;
    return n;
}

static inline size_t carte_recoit(struct carte *c, uint8_t *d, size_t max)
{
    size_t n = 0;
    uint32_t t = c->tx_t, h = c->tx_h;
    BARRIERE();
    while (n < max && t != h) d[n++] = c->tx[t++ % DU_SQUALE];
    BARRIERE();
    c->tx_t = t;
    return n;
}

/* pendant une demande, le bus ne touche plus à rx_t ni à tx_h */
static inline void carte_vide(struct carte *c) { c->rx_h = c->rx_t; c->tx_t = c->tx_h; }
#endif
