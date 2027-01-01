/* SPDX-License-Identifier: EUPL-1.2 */
/* Voir trame.h. Code pur, sans dépendance. */
#include "trame.h"
#include <string.h>

size_t trame_ecrit(uint8_t *buf, size_t cap, uint8_t dst, uint8_t src, uint8_t type, const uint8_t *charge, size_t n)
{
    if (n > TRAME_CHARGE_MAX || cap < TRAME_ENTETE + n) return 0;
    buf[0] = dst;
    buf[1] = src;
    buf[2] = type;
    buf[3] = (uint8_t)(n >> 8);
    buf[4] = (uint8_t)(n & 0xFF);
    if (n) memcpy(buf + TRAME_ENTETE, charge, n);
    return TRAME_ENTETE + n;
}

int trame_complete(const uint8_t *buf, size_t avail, size_t *total)
{
    if (avail < TRAME_ENTETE) return 0;
    size_t n = (size_t)buf[3] << 8 | buf[4];
    if (n > TRAME_CHARGE_MAX) return -1;
    size_t t = TRAME_ENTETE + n;
    if (avail < t) return 0;
    *total = t;
    return 1;
}
