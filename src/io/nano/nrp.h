/* SPDX-License-Identifier: EUPL-1.2 */
/* Protocole Nanoréseau — « mode fidèle » (voir docs/mode-fidele.md, incrément F4).
 *
 * Couche applicative au-dessus du contrôleur MC6854 et du bus : c'est le contenu
 * encadré par HDLC. D'après la thèse P. Loosfelt (1986) :
 *   - en-tête systématique de 3 octets : Destinataire | Mot de contrôle | Expéditeur ;
 *   - deux types de trames : « service » (en-tête seul) et « information » (en-tête +
 *     N octets), enchaînées en « trains de trames » (une trame de service — la
 *     « locomotive » — décrit la trame d'information qui suit — le « wagon ») ;
 *   - le mot de contrôle porte un code tâche réseau (CTR) sur les bits 0-6, le bit 7
 *     valant drapeau d'exécution différée.
 *
 * Les champs destinataire/expéditeur sont des numéros de station (0 = maître). */
#ifndef NANORESEAU_NRP_H
#define NANORESEAU_NRP_H

#include <stddef.h>
#include <stdint.h>

#define NRP_ENTETE 3u                 /* dst + mot de contrôle + exp */
#define NRP_INFO_MAX 4096u
#define NRP_TRAME_MAX (NRP_ENTETE + NRP_INFO_MAX)

#define NRP_DIFFERE 0x80u             /* bit 7 du mot de contrôle : exécution différée */
#define NRP_CTR_MASQUE 0x7Fu          /* bits 0-6 : code tâche réseau */

/* Codes tâche réseau (CTR), d'après la table des codes tâche de la thèse. */
enum {
    NRP_CTR_INIT    = 0,   /* demande d'initialisation (vers le serveur) */
    NRP_CTR_ATTENTE = 1,   /* mise en attente (le demandeur garde l'initiative) */
    NRP_CTR_ECRAN   = 4,   /* envoyer l'écran */
    NRP_CTR_PLAGE   = 5,   /* envoyer la plage transférable */
    NRP_CTR_COMPTE  = 6,   /* recopier le compte rendu */
    NRP_CTR_ECHANGE = 7    /* échanges entre postes */
};

/* Primitives de réception (selon que expéditeur / mot de contrôle sont connus). */
typedef enum {
    NRP_AUTRE = 0,
    NRP_RDMX,    /* 3 octets, expéditeur inconnu, MC connu : requête initiale */
    NRP_RDXE,    /* 3 octets, expéditeur connu, MC inconnu : appel sous attente */
    NRP_RDME,    /* 3 octets, expéditeur connu, MC connu : acquit, PCH, AMA */
    NRP_RDMEN    /* 3+N octets, expéditeur connu, MC connu : numéro de courrier */
} nrp_primitive_t;

/* Fabrique un mot de contrôle à partir d'un CTR et du drapeau différé. */
uint8_t nrp_controle(uint8_t ctr, int differe);

/* Construit une trame de service (en-tête seul). Renvoie 3, ou 0 si cap < 3. */
size_t nrp_service(uint8_t *buf, size_t cap, uint8_t dst, uint8_t mc, uint8_t exp);

/* Construit une trame d'information (en-tête + n octets). Renvoie la longueur, ou 0
 * si le tampon est trop petit ou n > NRP_INFO_MAX. */
size_t nrp_info(uint8_t *buf, size_t cap, uint8_t dst, uint8_t mc, uint8_t exp,
                const uint8_t *info, size_t n);

/* Accesseurs (la trame doit faire au moins NRP_ENTETE octets). */
uint8_t nrp_dst(const uint8_t *t);
uint8_t nrp_mc(const uint8_t *t);
uint8_t nrp_ctr(const uint8_t *t);       /* mot de contrôle & 0x7F */
int     nrp_differe(const uint8_t *t);   /* bit 7 du mot de contrôle */
uint8_t nrp_exp(const uint8_t *t);
const uint8_t *nrp_charge(const uint8_t *t);   /* t + NRP_ENTETE */
int nrp_a_info(size_t len);              /* la trame porte-t-elle de l'information ? */

/* Classe une réception selon le tableau des primitives de la thèse. */
nrp_primitive_t nrp_classe(int avec_info, int exp_connu, int mc_connu);

#endif
