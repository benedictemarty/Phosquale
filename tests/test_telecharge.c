/* SPDX-License-Identifier: EUPL-1.2 */
/* Disquette du réseau prise dans le menu F1 ; le serveur est ici même, rien ne sort de l'ordinateur. */
#include "check.h"
#include "menu.h"
#include "net.h"
#include <arpa/inet.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>
#include <sys/prctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>

enum { BON, MORCEAUX, ABSENT, COUPE, TROP, SANS_LONGUEUR, PAS_DISQUETTE, VIDE, GENRES };
enum { TAILLE = 40 * 32 * 256 };
static uint8_t image[TAILLE];
static squale_t *m;
static config_t c;
static menu_t n;

static void tout(int s, const void *d, size_t k) { for (const char *p = d; k;) { ssize_t i = send(s, p, k, MSG_NOSIGNAL); if (i <= 0) return; p += i; k -= (size_t)i; } }

static pid_t sert(int genre, uint8_t marque)
{
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t l = sizeof a;
    const int e = socket(AF_INET, SOCK_STREAM, 0);
    if (e < 0 || bind(e, (struct sockaddr *)&a, sizeof a) || listen(e, 4) || getsockname(e, (struct sockaddr *)&a, &l)) { perror("serveur"); exit(2); }
    snprintf(media_prophet, sizeof media_prophet, "127.0.0.1:%d", ntohs(a.sin_port));
    fflush(stdout);
    const pid_t fils = fork();
    if (fils) { close(e); return fils; }
    prctl(PR_SET_PDEATHSIG, SIGKILL);
    image[5] = marque;
    for (;;) {
        char q[1024], r[200]; size_t k = 0;
        const int s = accept(e, NULL, NULL);
        for (ssize_t i; (i = recv(s, q + k, sizeof q - 1 - k, 0)) > 0;) { q[k += (size_t)i] = 0; if (strstr(q, "\r\n\r\n")) break; }
        const bool juste = !strncmp(q, "GET /files/n-squale/2 HTTP/1.1\r\n", 32);
        const long dit = genre == TROP ? 5 << 20 : genre == VIDE ? 0 : genre == PAS_DISQUETTE ? 100 : TAILLE;
        const int t = genre == SANS_LONGUEUR ? snprintf(r, sizeof r, "HTTP/1.1 200 OK\r\n\r\n") : snprintf(r, sizeof r, "HTTP/1.1 %s\r\nX: y\r\ncontent-length: %ld\r\n\r\n", juste && genre != ABSENT ? "200 OK" : "404 Not Found", dit);
        if (genre == MORCEAUX) { for (int i = 0; i < t; i++) { tout(s, r + i, 1); usleep(200); } }
        else tout(s, r, (size_t)t);
        tout(s, image, (size_t)(genre == COUPE ? TAILLE / 2 : genre == PAS_DISQUETTE ? 100 : genre == VIDE ? 0 : TAILLE));
        shutdown(s, SHUT_WR); close(s);
    }
}
static void arrete(pid_t p) { kill(p, SIGKILL); waitpid(p, NULL, 0); }
static void prend(int item) { menu_open(&n, m, &c, NULL); n.cursor = item; menu_key(&n, K_ENTER); n.file = 2; menu_key(&n, K_ENTER); }
static int marque(int l) { const disk_t *d = m->fdc.disk[l]; return d && d->t[0][0] ? d->t[0][0]->s[0].data[5] : -1; }

int main(void)
{
    static uint8_t recu[TAILLE], rgb[MENU_W * MENU_H * 3];
    if (system("rm -rf build/telecharge-test && mkdir -p build/telecharge-test") || chdir("build/telecharge-test")) return 1;
    for (int i = 0; i < TAILLE; i++) image[i] = (uint8_t)(i * 7 + i / 256);
    memset(image + 20 * 256, 0, 12 * 256);                                   /* piste 0 : vingt secteurs utiles */
    image[2 * 256 + 38] = 39; image[2 * 256 + 39] = 32;                      /* SIR : 40 pistes de 32 secteurs */
    if (!(m = calloc(1, sizeof *m))) return 1;
    squale_init(m); config_init(&c);

    /* sans réseau ni copie : rien ne change */
    strcpy(media_prophet, "127.0.0.1:1"); prend(I_DISK2);
    CHECK(n.error && n.browsing && !m->fdc.disk[1] && !*c.disk[1]); menu_draw(&n, rgb);
    /* mauvaises réponses : refusées, et aucun fichier ne reste */
    for (int g = ABSENT; g < GENRES; g++) { pid_t p = sert(g, 1); prend(I_DISK2); CHECK(n.error && !m->fdc.disk[1]); CHECK(access(NET_DISK, F_OK) && access(NET_DISK ".tmp", F_OK)); arrete(p); }
    /* bonne disquette, d'un coup puis en morceaux */
    pid_t p = sert(BON, 0x11); prend(I_DISK2);
    CHECK(!n.error && !n.browsing && marque(1) == 0x11 && m->fdc.disk[1]->protect && !strcmp(c.disk[1], NET_DISK));
    CHECK(net_fetch("127.0.0.1", strrchr(media_prophet, ':') + 1, "/files/n-squale/2", recu, sizeof recu) == TAILLE); image[5] = 0x11; CHECK(!memcmp(recu, image, TAILLE));
    CHECK(net_fetch("127.0.0.1", strrchr(media_prophet, ':') + 1, "/files/n-squale/2", recu, TAILLE - 1) == -1);
    /* piste 0 en simple densité, et chaque secteur avec son contenu */
    const disk_t *d = m->fdc.disk[1]; int bons = 0;
    for (int t = 0; t < 40; t++) for (int h = 0; h < 2; h++) { const track_t *k = d->t[t][h]; CHECK(k && k->count == (t ? 16 : 10) && k->dd == (t > 0)); for (int i = 0; k && i < k->count; i++) bons += k->s[i].n == 1 && k->s[i].c == t && (k->s[i].r > (t ? 16 : 10)) == h && !memcmp(k->s[i].data, image + (t * 32 + k->s[i].r - 1) * 256, 256); }
    CHECK_EQ(bons, 20 + 39 * 32);
    prend(I_DISK1); CHECK(n.error && !m->fdc.disk[0]); arrete(p);                /* pas dans les deux lecteurs */
    p = sert(MORCEAUX, 0x22); prend(I_DISK2); CHECK(!n.error && marque(1) == 0x22); arrete(p);         /* la copie protégée est remplacée */
    /* « Protéger les disquettes : non » ne la rend pas modifiable */
    c.protect = false; media_protect(m, &c); CHECK(m->fdc.disk[1]->protect);
    /* réseau perdu, ou réponse fausse : la copie sert */
    menu_open(&n, m, &c, NULL); n.cursor = I_DISK2; menu_key(&n, K_DEL); CHECK(!m->fdc.disk[1]);
    prend(I_DISK2); CHECK(!n.error && marque(1) == 0x22 && strstr(n.msg, "copie"));
    p = sert(PAS_DISQUETTE, 0x33); prend(I_DISK2); CHECK(!n.error && marque(1) == 0x22 && strstr(n.msg, "copie")); arrete(p);
    /* réglages : reprise au lancement suivant, sans réseau */
    config_t r; config_init(&r); CHECK(config_save(&c, "x.cfg") && config_load(&r, "x.cfg") && !strcmp(r.disk[1], NET_DISK));
    squale_free(m); free(m);
    return done("telecharge");
}
