/* SPDX-License-Identifier: EUPL-1.2 */
/* Connexions TCP sortantes, communes au modem et à la carte Wi-Fi, sous Linux et Windows. */
#ifndef PHOSQUALE_NET_H
#define PHOSQUALE_NET_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { NET_CLOSED = 0, NET_WAIT = -1, NET_ERROR = -2 };

bool net_ready(void);                      /* à appeler avant net_connect, hors de tout fil */
int net_connect(const char *host, const char *port, bool *resolved);       /* attend la réponse, quinze secondes au plus par adresse sous Linux ; -1 : échec */
void net_close(int fd);
int net_recv(int fd, void *d, size_t n);   /* ces deux-là n'attendent jamais : nombre d'octets, ou NET_... */
int net_send(int fd, const void *d, size_t n);
int net_listen(const char *port);          /* écoute sur la boucle locale (127.0.0.1) : descripteur, ou -1 ; rien n'est exposé au réseau */
int net_accept(int fd);                    /* appel entrant, sans attendre : descripteur accepté, ou NET_WAIT / NET_ERROR */
long net_fetch(const char *host, const char *port, const char *path, uint8_t *d, size_t cap);     /* GET ; taille reçue, -1 : échec, ou plus de cap octets */
#endif
