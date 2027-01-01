/* SPDX-License-Identifier: EUPL-1.2 */
/* Carte Wi-Fi : appels vers un serveur ouvert ici même, sur 127.0.0.1. Rien ne sort de l'ordinateur. */
#include "check.h"
#include "state.h"
#include <arpa/inet.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

enum { ETAT = 0xF0A0, DONNEE = 0xF0A1, RECU = 1, LIBRE = 2, SEULE = 4, SANS_WIFI = 8 };
static squale_t *m;
static config_t c;
static char msg[MSG_CAP], appel[60];
static int server, peer = -1;

static void w(uint16_t a, uint8_t v) { m->cpu.wr(m, a, v); }
static uint8_t r(uint16_t a) { return m->cpu.rd(m, a); }
static void run(int cycles) { m->ram[0x1000] = 0x20; m->ram[0x1001] = 0xFE; m->cpu.pc = 0x1000; while (cycles > 0) cycles -= squale_step(m); m->audio_len = 0; }
static bool called(int ms) { struct pollfd p = {server, POLLIN, 0}; return poll(&p, 1, ms) > 0; }
static void answer(void) { if (peer >= 0) close(peer); CHECK(called(2000)); peer = accept(server, NULL, NULL); CHECK(peer >= 0); }
static void tape(const char *s) { for (; *s; s++) { for (int i = 0; i < 100 && !(r(ETAT) & LIBRE); i++) run(900); w(DONNEE, (uint8_t)*s); } }
/* tout ce que dit la carte, jusqu'à « fin » ou deux secondes */
static const char *lit(const char *fin)
{
    static char b[1024];
    size_t n = 0;
    b[0] = 0;
    for (int i = 0; i < 2000 && !strstr(b, fin); i++) {
        while (r(ETAT) & RECU && n < sizeof b - 1 && !strstr(b, fin)) { b[n++] = (char)r(DONNEE); b[n] = 0; }
        if (!strstr(b, fin)) { run(900); usleep(200); }
    }
    return b;
}
static void compose(void) { tape(appel); CHECK(!strcmp(lit("CONNECT\r\n"), "\r\nCONNECT\r\n")); answer(); CHECK_EQ(r(ETAT) & SEULE, 0); }
static int recu(void *b, size_t n) { size_t k = 0; for (int i = 0; i < 300 && k < n; i++) { ssize_t j = recv(peer, (char *)b + k, n - k, MSG_DONTWAIT); if (j > 0) k += (size_t)j; else { run(900); usleep(200); } } return (int)k; }

/* ---- serveur : le PC appelle la carte (AT+CIPSERVER) ---- */
static int port_libre(void)
{
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t n = sizeof a;
    int s = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(s >= 0 && !bind(s, (struct sockaddr *)&a, n) && !getsockname(s, (struct sockaddr *)&a, &n));
    int p = ntohs(a.sin_port);
    close(s);
    return p;
}
static int appelle(int port)
{
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK), .sin_port = htons((unsigned short)port)};
    int s = socket(AF_INET, SOCK_STREAM, 0);
    CHECK(s >= 0 && !connect(s, (struct sockaddr *)&a, sizeof a));
    return s;
}
static int recu_de(int fd, void *b, size_t n)
{
    size_t k = 0;
    for (int i = 0; i < 300 && k < n; i++) { ssize_t j = recv(fd, (char *)b + k, n - k, MSG_DONTWAIT); if (j > 0) k += (size_t)j; else { run(900); usleep(200); } }
    return (int)k;
}

static void test_serveur(void)
{
    char b[64], cmd[40];
    int port = port_libre();
    snprintf(cmd, sizeof cmd, "AT+CIPSERVER=1,%d\r", port);
    tape("ATS0=1\r"); CHECK(strstr(lit("OK\r\n"), "OK"));
    tape(cmd); CHECK(strstr(lit("OK\r\n"), "OK"));
    /* l'appelant se présente : la carte sonne puis décroche toute seule (S0=1) */
    int cli = appelle(port);
    const char *rep = lit("CONNECT\r\n");
    CHECK(strstr(rep, "RING") && strstr(rep, "CONNECT")); CHECK_EQ(r(ETAT) & SEULE, 0);
    /* l'appelant parle, le Squale reçoit ; le Squale répond, l'appelant reçoit */
    CHECK(send(cli, "Bonjour", 7, MSG_NOSIGNAL) == 7); CHECK(strstr(lit("Bonjour"), "Bonjour"));
    tape("Salut"); CHECK(recu_de(cli, b, 5) == 5 && !memcmp(b, "Salut", 5));
    /* l'appelant raccroche : ses derniers octets d'abord, puis la ligne tombe */
    CHECK(send(cli, "FIN", 3, MSG_NOSIGNAL) == 3); close(cli);
    CHECK(strstr(lit("CARRIER\r\n"), "FIN\r\nNO CARRIER\r\n")); run(3000); CHECK_EQ(r(ETAT), LIBRE | SEULE);
    /* le serveur écoute encore : un second appel passe */
    cli = appelle(port); rep = lit("CONNECT\r\n"); CHECK(strstr(rep, "RING") && strstr(rep, "CONNECT"));
    tape("Re"); CHECK(recu_de(cli, b, 2) == 2 && !memcmp(b, "Re", 2));
    close(cli); CHECK(strstr(lit("CARRIER\r\n"), "NO CARRIER")); run(3000); CHECK_EQ(r(ETAT), LIBRE | SEULE);
    /* arrêt du serveur, puis plus personne ne peut appeler */
    tape("AT+CIPSERVER=0\r"); CHECK(strstr(lit("OK\r\n"), "OK"));
}

/* ---- serveur en cartouche (E20.2) : images entières exécutées ---- */
static void frames(int n) { while (n--) squale_frame(m); }
static int recu_cart(int fd, void *b, size_t n)
{
    size_t k = 0;
    for (int i = 0; i < 600 && k < n; i++) { ssize_t j = recv(fd, (char *)b + k, n - k, MSG_DONTWAIT); if (j > 0) k += (size_t)j; else squale_frame(m); }
    return (int)k;
}
static void envoie_cart(int fd, const char *s, size_t n) { CHECK(send(fd, s, n, MSG_NOSIGNAL) == (ssize_t)n); }

static void test_cartouche(void)
{
    char b[128];
    if (!squale_load_rom(m, "rom/moniteur.bin")) { printf("serveur : moniteur libre absent, cartouche non essayée\n"); return; }
    if (!squale_load_cart(m, "cartouches/serveur.rom")) { printf("serveur : cartouche absente\n"); return; }
    CHECK(media_wifi(m, &c, true, msg));
    squale_reset(m);
    frames(150);                                             /* la cartouche met la carte en serveur (AT+CIPSERVER) */
    /* le PC appelle : la cartouche décroche (S0) et sert le sommaire (page 0) */
    int cli = appelle(3615);
    CHECK_EQ(recu_cart(cli, b, 57), 57); b[57] = 0;
    CHECK((uint8_t)b[0] == 0x0C && strstr(b, "SERVEUR SQUALE") && strstr(b, "1 INFOS") && strstr(b, "2 JEUX"));
    /* choix de menu par numéro : « 1 » (écho) puis Envoi (SEP 'A') -> page INFOS */
    envoie_cart(cli, "1", 1); CHECK(recu_cart(cli, b, 1) == 1 && b[0] == '1');
    envoie_cart(cli, "\x13\x41", 2);
    CHECK_EQ(recu_cart(cli, b, 47), 47); b[47] = 0;
    CHECK((uint8_t)b[0] == 0x0C && strstr(b, "INFOS (1/2)"));
    /* Suite (SEP 'H') -> page INFOS 2/2 */
    envoie_cart(cli, "\x13\x48", 2);
    CHECK_EQ(recu_cart(cli, b, 29), 29); b[29] = 0;
    CHECK((uint8_t)b[0] == 0x0C && strstr(b, "INFOS (2/2)") && strstr(b, "RETOUR"));
    /* Retour (SEP 'B') -> page INFOS 1/2 */
    envoie_cart(cli, "\x13\x42", 2);
    CHECK_EQ(recu_cart(cli, b, 47), 47); b[47] = 0; CHECK(strstr(b, "INFOS (1/2)"));
    /* Sommaire (SEP 'F') -> retour au sommaire */
    envoie_cart(cli, "\x13\x46", 2);
    CHECK_EQ(recu_cart(cli, b, 57), 57); b[57] = 0; CHECK(strstr(b, "SERVEUR SQUALE"));
    /* accès direct par mot-clef : « JEUX » (écho) puis Envoi -> page JEUX */
    envoie_cart(cli, "JEUX", 4);
    CHECK_EQ(recu_cart(cli, b, 4), 4); b[4] = 0; CHECK(!strcmp(b, "JEUX"));
    envoie_cart(cli, "\x13\x41", 2);
    CHECK_EQ(recu_cart(cli, b, 25), 25); b[25] = 0; CHECK(strstr(b, "JEUX"));
    close(cli); frames(60);
    /* le serveur écoute encore : un second appelant retrouve le sommaire */
    cli = appelle(3615);
    CHECK_EQ(recu_cart(cli, b, 57), 57); b[57] = 0; CHECK(strstr(b, "SERVEUR SQUALE"));
    close(cli); frames(60);
}

static void test_absente(void)
{
    for (int a = 0xF0A0; a < 0xF0B0; a++) { CHECK_EQ(r((uint16_t)a), 0xFF); w((uint16_t)a, 0x43); CHECK_EQ(r((uint16_t)a), 0xFF); }
}

static void test_registres(void)
{
    for (int a = 0xF0A0; a < 0xF0B0; a += 4) { CHECK_EQ(r((uint16_t)(a + 2)), 0x50); CHECK_EQ(r((uint16_t)(a + 3)), 1); CHECK_EQ(r((uint16_t)a), LIBRE | SEULE); }
    CHECK_EQ(r(0xF090), 0xFF); CHECK_EQ(r(0xF0B2), 0xFF);
    w(0xF0A2, 0); w(0xF0A3, 0); CHECK_EQ(r(0xF0A2), 0x50); CHECK_EQ(r(0xF0A3), 1);
    w(ETAT, 3); CHECK_EQ(r(ETAT), SEULE); run(2000); CHECK_EQ(r(ETAT), LIBRE | SEULE);      /* occupée une milliseconde */
    w(ETAT, 9); CHECK_EQ(r(ETAT), LIBRE | SEULE);
    tape("ATE0\r"); CHECK(strstr(lit("OK\r\n"), "OK"));
    tape("AT\r"); run(3000); CHECK_EQ(squale_peek(m, DONNEE), '\r'); CHECK_EQ(squale_peek(m, DONNEE), '\r'); CHECK(!strcmp(lit("OK\r\n"), "\r\nOK\r\n"));     /* regarder ne lit pas */
    tape("AT+CWLAP\r"); CHECK(strstr(lit("OK\r\n"), "Phosquale"));
    tape("ATI\r"); CHECK(strstr(lit("OK\r\n"), "picowifi2ext 0.1.0"));
    CHECK(!called(20));                                      /* rien n'est parti jusqu'ici */
    tape("ATDT 127.0.0.1:70000\r"); CHECK(strstr(lit("ERROR\r\n"), "ERROR"));
    tape("AT+CWQAP\r"); lit("DISCONNECT\r\n"); run(2000); CHECK_EQ(r(ETAT), LIBRE | SEULE | SANS_WIFI);
    tape(appel); CHECK(strstr(lit("CARRIER\r\n"), "NO CARRIER")); CHECK(!called(20));
    tape("AT+CWJAP_DEF=\"Maison\",\"secret\"\r"); CHECK(strstr(lit("OK\r\n"), "GOT IP")); run(2000); CHECK_EQ(r(ETAT), LIBRE | SEULE);
    tape("AT+TLSPORT=1\r"); lit("OK\r\n"); tape("ATDT 127.0.0.1:1\r"); CHECK(strstr(lit("CARRIER\r\n"), "NO CARRIER")); tape("AT+TLSPORT=0\r"); lit("OK\r\n");
    tape("AT+RST\r"); lit("OK\r\n"); run(3000); CHECK_EQ(r(ETAT), LIBRE | SEULE); tape("AT\r"); CHECK(!strcmp(lit("OK\r\n"), "\r\nOK\r\n"));      /* sans écho : réglage gardé */
}

static void test_appel(void)
{
    static uint8_t page[20000], b[20000];
    for (size_t i = 0; i < sizeof page; i++) page[i] = (uint8_t)(i * 7 + i / 256);
    compose();
    tape("\x13\x41" "Az"); CHECK(recu(b, 4) == 4 && !memcmp(b, "\x13\x41" "Az", 4));
    /* huit bits, plus que toutes les files de la carte : le serveur attend, rien ne se perd */
    size_t parti = 0, lus = 0, faux = 0;
    for (int i = 0; i < 20000 && lus < sizeof page; i++) {
        if (parti < sizeof page) { ssize_t k = send(peer, page + parti, sizeof page - parti, MSG_NOSIGNAL | MSG_DONTWAIT); if (k > 0) parti += (size_t)k; }
        run(900);
        if (i < 100) { if (i > 50) CHECK_EQ(r(ETAT) & RECU, RECU); continue; }
        while (r(ETAT) & RECU) { faux += r(DONNEE) != page[lus % sizeof page]; lus++; }
    }
    CHECK_EQ(lus, sizeof page); CHECK_EQ(faux, 0);
    /* dans l'autre sens, le serveur ne lisant pas tout de suite */
    for (size_t i = 0; i < 6000; i++) { while (!(r(ETAT) & LIBRE)) run(900); w(DONNEE, page[i] == '+' ? 'p' : page[i]); }
    CHECK_EQ(recu(b, 6000), 6000); faux = 0; for (size_t i = 0; i < 6000; i++) faux += b[i] != (page[i] == '+' ? 'p' : page[i]); CHECK_EQ(faux, 0);
    /* +++ entre deux silences d'une seconde du Squale : commandes, puis ATO reprend */
    run(900000); tape("+++"); run(700000); CHECK_EQ(r(ETAT) & SEULE, 0); run(300000); CHECK_EQ(r(ETAT) & SEULE, SEULE); lit("OK\r\n");
    tape("ATO\r"); lit("CONNECT\r\n"); run(2000); CHECK_EQ(r(ETAT) & SEULE, 0); tape("R"); CHECK(recu(b, 1) == 1 && *b == 'R');
    /* le serveur raccroche : ses derniers octets d'abord */
    CHECK(send(peer, "FIN", 3, MSG_NOSIGNAL) == 3); close(peer); peer = -1;
    CHECK(!strcmp(lit("CARRIER\r\n"), "FIN\r\nNO CARRIER\r\n")); run(2000); CHECK_EQ(r(ETAT), LIBRE | SEULE);
    /* $43 raccroche et vide ; le serveur est prévenu */
    compose(); send(peer, "reste", 5, MSG_NOSIGNAL); usleep(2000); run(3000); w(ETAT, 0x43); run(2000); CHECK_EQ(r(ETAT), LIBRE | SEULE); usleep(2000); CHECK_EQ(recv(peer, b, 1, MSG_DONTWAIT), 0);
    /* de même par la remise à zéro du Squale, et par la reprise d'un instantané */
    compose(); squale_reset(m); CHECK_EQ(r(ETAT), LIBRE | SEULE); usleep(2000); CHECK_EQ(recv(peer, b, 1, MSG_DONTWAIT), 0);
    compose(); m->frame_pos = 0; CHECK(state_save(m, &c, "build/wifi.sqs", msg)); CHECK_EQ(state_load(m, &c, "build/wifi.sqs", msg), STATE_OK);
    CHECK(m->wifi != NULL); CHECK_EQ(r(ETAT), LIBRE | SEULE); usleep(2000); CHECK_EQ(recv(peer, b, 1, MSG_DONTWAIT), 0); CHECK(!called(20));
    /* retirée puis rebranchée par le menu */
    compose(); CHECK(media_wifi(m, &c, false, msg) && !c.wifi); CHECK_EQ(r(ETAT), 0xFF); usleep(2000); CHECK_EQ(recv(peer, b, 1, MSG_DONTWAIT), 0);
    CHECK(media_wifi(m, &c, true, msg) && c.wifi); CHECK_EQ(r(ETAT), LIBRE | SEULE); tape("ATE0\r"); lit("OK\r\n"); compose(); w(ETAT, 0x43); run(2000);
}

/* un appel sans réponse n'arrête pas le Squale ; pendant ce temps la carte est occupée si on lui demande de raccrocher */
static void test_attente(void)
{
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t n = sizeof a;
    int sourd = socket(AF_INET, SOCK_STREAM, 0), plein[8];
    char t[60];
    CHECK(!bind(sourd, (struct sockaddr *)&a, n) && !listen(sourd, 0) && !getsockname(sourd, (struct sockaddr *)&a, &n));
    for (int i = 0; i < 8; i++) { plein[i] = socket(AF_INET, SOCK_STREAM | SOCK_NONBLOCK, 0); (void)!connect(plein[i], (struct sockaddr *)&a, n); }
    usleep(5000);
    snprintf(t, sizeof t, "ATDT 127.0.0.1:%d\r", ntohs(a.sin_port));
    tape(t); uint64_t debut = m->cycles; run(900000);        /* une seconde du Squale */
    CHECK(m->cycles - debut >= 900000); CHECK_EQ(r(ETAT) & (RECU | SEULE), SEULE);
    w(ETAT, 0x43); run(5000); CHECK_EQ(r(ETAT), SEULE);      /* occupée jusqu'à la fin de l'appel */
    squale_reset(m); run(2000); CHECK_EQ(r(0xF0A2), 0x50);
    squale_plug_wifi(m, NULL); CHECK_EQ(r(ETAT), 0xFF);      /* retirée pendant l'appel : le fil range derrière lui */
    for (int i = 0; i < 8; i++) close(plein[i]);
    close(sourd); usleep(20000);
    squale_plug_wifi(m, wifi_open());
    tape("ATE0\r"); lit("OK\r\n");
    snprintf(t, sizeof t, "ATDT 127.0.0.1:%d\r", ntohs(a.sin_port)); tape(t); CHECK(strstr(lit("CARRIER\r\n"), "NO CARRIER"));       /* personne au bout */
}

int main(void)
{
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t n = sizeof a;
    server = socket(AF_INET, SOCK_STREAM, 0);
    if (bind(server, (struct sockaddr *)&a, n) || listen(server, 4) || getsockname(server, (struct sockaddr *)&a, &n)) { perror("serveur"); return 1; }
    snprintf(appel, sizeof appel, "ATDT 127.0.0.1:%d\r", ntohs(a.sin_port));
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m); config_init(&c); CHECK(!c.wifi);
    test_absente();
    squale_plug_wifi(m, wifi_open());
    test_registres();
    test_appel();
    test_attente();
    test_serveur();
    test_cartouche();
    squale_free(m); free(m); close(server); if (peer >= 0) close(peer);
    return done("carte Wi-Fi");
}
