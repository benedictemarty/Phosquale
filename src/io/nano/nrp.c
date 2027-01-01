/* SPDX-License-Identifier: EUPL-1.2 */
#include "nrp.h"
#include <string.h>

uint8_t nrp_controle(uint8_t ctr, int differe)
{
    return (uint8_t)((ctr & NRP_CTR_MASQUE) | (differe ? NRP_DIFFERE : 0u));
}

size_t nrp_service(uint8_t *buf, size_t cap, uint8_t dst, uint8_t mc, uint8_t exp)
{
    if (cap < NRP_ENTETE) return 0;
    buf[0] = dst;
    buf[1] = mc;
    buf[2] = exp;
    return NRP_ENTETE;
}

size_t nrp_info(uint8_t *buf, size_t cap, uint8_t dst, uint8_t mc, uint8_t exp,
                const uint8_t *info, size_t n)
{
    if (n > NRP_INFO_MAX || cap < NRP_ENTETE + n) return 0;
    buf[0] = dst;
    buf[1] = mc;
    buf[2] = exp;
    if (n) memcpy(buf + NRP_ENTETE, info, n);
    return NRP_ENTETE + n;
}

uint8_t nrp_dst(const uint8_t *t) { return t[0]; }
uint8_t nrp_mc(const uint8_t *t) { return t[1]; }
uint8_t nrp_ctr(const uint8_t *t) { return (uint8_t)(t[1] & NRP_CTR_MASQUE); }
int nrp_differe(const uint8_t *t) { return (t[1] & NRP_DIFFERE) != 0; }
uint8_t nrp_exp(const uint8_t *t) { return t[2]; }
const uint8_t *nrp_charge(const uint8_t *t) { return t + NRP_ENTETE; }
int nrp_a_info(size_t len) { return len > NRP_ENTETE; }

nrp_primitive_t nrp_classe(int avec_info, int exp_connu, int mc_connu)
{
    if (avec_info)
        return (exp_connu && mc_connu) ? NRP_RDMEN : NRP_AUTRE;
    if (exp_connu && mc_connu) return NRP_RDME;
    if (exp_connu && !mc_connu) return NRP_RDXE;
    if (!exp_connu && mc_connu) return NRP_RDMX;
    return NRP_AUTRE;
}
