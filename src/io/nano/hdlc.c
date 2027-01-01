/* SPDX-License-Identifier: EUPL-1.2 */
#include "hdlc.h"

uint16_t hdlc_fcs(const uint8_t *donnees, size_t n)
{
    uint16_t fcs = 0xFFFFu;
    for (size_t i = 0; i < n; i++) {
        fcs ^= donnees[i];
        for (int b = 0; b < 8; b++)
            fcs = (fcs & 1u) ? (uint16_t)((fcs >> 1) ^ 0x8408u) : (uint16_t)(fcs >> 1);
    }
    return (uint16_t)~fcs;
}

size_t hdlc_ferme(uint8_t *out, size_t cap, const uint8_t *charge, size_t n)
{
    if (cap < n + 2) return 0;
    for (size_t i = 0; i < n; i++) out[i] = charge[i];
    uint16_t fcs = hdlc_fcs(charge, n);
    out[n]     = (uint8_t)(fcs & 0xFFu);        /* poids faible d'abord */
    out[n + 1] = (uint8_t)(fcs >> 8);
    return n + 2;
}

int hdlc_verifie(const uint8_t *trame, size_t total)
{
    if (total < 2) return 0;
    uint16_t fcs = hdlc_fcs(trame, total - 2);
    return trame[total - 2] == (uint8_t)(fcs & 0xFFu)
        && trame[total - 1] == (uint8_t)(fcs >> 8);
}
