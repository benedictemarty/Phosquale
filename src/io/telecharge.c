/* SPDX-License-Identifier: EUPL-1.2 */
/* Un GET en HTTP, sans chiffrement ; attend la fin, dix secondes au plus sans rien recevoir. */
#include "net.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

enum { PAS_MS = 10, SILENCE_MS = 10000, TETES = 8192 };

long net_fetch(const char *host, const char *port, const char *path, uint8_t *d, size_t cap)
{
    char q[512];
    const int k = snprintf(q, sizeof q, "GET %s HTTP/1.1\r\nHost: %s:%s\r\nUser-Agent: phosquale\r\nConnection: close\r\n\r\n", path, host, port);
    uint8_t *b = k < (int)sizeof q ? malloc(TETES + cap) : NULL;
    const int fd = b && net_ready() ? net_connect(host, port, NULL) : -1;
    long rend = -1;
    size_t n = 0, corps = 0, attendu = 0;
    int silence = 0;
    if (fd < 0) { free(b); return -1; }
    if (net_send(fd, q, (size_t)k) == k)
        while (silence < SILENCE_MS && n < TETES + cap - 1) {
            const int r = net_recv(fd, b + n, TETES + cap - 1 - n);
            if (r == NET_WAIT) { usleep(PAS_MS * 1000); silence += PAS_MS; continue; }
            if (r <= 0) break;                               /* raccroché avant la fin : refusé */
            silence = 0;
            n += (size_t)r;
            if (!corps) {                                    /* en-têtes : il faut 200 et une longueur */
                b[n] = 0;
                char *fin = strstr((char *)b, "\r\n\r\n");
                if (!fin) { if (n >= TETES) break; continue; }
                corps = (size_t)(fin + 4 - (char *)b);
                *fin = 0;
                if (strncmp((char *)b, "HTTP/1.", 7) || strncmp((char *)b + 8, " 200", 4)) break;
                for (char *l = (char *)b; (l = strstr(l, "\r\n"));) { l += 2; if (!strncasecmp(l, "Content-Length:", 15)) attendu = strtoul(l + 15, NULL, 10); }
                if (!attendu || attendu > cap) break;
            }
            if (n - corps >= attendu) { memcpy(d, b + corps, attendu); rend = (long)attendu; break; }
        }
    net_close(fd);
    free(b);
    return rend;
}
