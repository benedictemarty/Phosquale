/* SPDX-License-Identifier: EUPL-1.2 */
/* Modem : appels vers un serveur ouvert ici même, sur 127.0.0.1. Rien ne sort de l'ordinateur. */
#include "check.h"
#include "state.h"
#include <arpa/inet.h>
#include <poll.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

static squale_t *m;
static config_t c;
static char msg[MSG_CAP], address[40];
static int server, peer = -1;

static void w(uint16_t a, uint8_t v) { m->cpu.wr(m, a, v); }
static uint8_t r(uint16_t a) { return m->cpu.rd(m, a); }
static void run(int cycles) { while (cycles > 0) cycles -= squale_step(m); }
static bool until(line_t s) { for (int i = 0; i < 2000 && modem_state(m->modem) != s; i++) { run(900); usleep(500); } return modem_state(m->modem) == s; }
static void answer(void) { if (peer >= 0) close(peer); peer = accept(server, NULL, NULL); CHECK(peer >= 0); }
static bool called(void) { struct pollfd p = {server, POLLIN, 0}; return poll(&p, 1, 50) > 0; }
static void say(const char *s, size_t n) { CHECK(send(peer, s, n, MSG_NOSIGNAL) == (ssize_t)n); usleep(2000); }
#define SAY(s) say(s, sizeof(s) - 1)
static int heard(char *b, size_t n) { usleep(2000); ssize_t k = recv(peer, b, n, MSG_DONTWAIT); return (int)k; }
static uint8_t receive(void) { for (int i = 0; i < 40000 && !(r(0xF050) & 1); i++) run(20); return r(0xF051); }

/* accès directs à l'ACIA et à REG1, processeur sur place */
static void test_line(void)
{
    char b[16];
    m->ram[0x1000] = 0x20; m->ram[0x1001] = 0xFE; m->cpu.pc = 0x1000;
    w(0xF050, 3); w(0xF050, 9);                              /* 7 bits, parité paire, 1 arrêt, /16 */
    run(20000); CHECK_EQ(r(0xF050) & 4, 4); CHECK(!called());                  /* rien avant que la ligne soit prise */
    w(0xF010, 0x20); CHECK(until(LINE_OPEN)); answer(); run(20); r(0xF050); r(0xF051); CHECK_EQ(r(0xF050) & 4, 0);     /* porteuse */
    SAY("Az\xE1"); uint64_t t = m->cycles;
    CHECK_EQ(receive(), 'A'); CHECK(m->cycles - t > 430000);                    /* une demi-seconde de porteuse d'abord */
    t = m->cycles; CHECK_EQ(receive(), 'z'); CHECK(m->cycles - t > 7100 && m->cycles - t < 7500);      /* 120 caractères par seconde */
    CHECK_EQ(receive(), 'a'); CHECK_EQ(r(0xF050) & 0x70, 0);                    /* parité du serveur écartée, parité de la ligne juste */
    SAY("\xFF\xFB\x01\xFF\xFD\x03\xFF\xF1Q\xFFR"); CHECK_EQ(receive(), 'Q'); CHECK_EQ(receive(), 'R');       /* Telnet */
    t = m->cycles; w(0xF051, 'S'); run(1000); w(0xF051, 0x7F); while (heard(b, 1) != 1) { run(2000); if (m->cycles - t > 400000) break; }
    CHECK(*b == 'S' && m->cycles - t > 95000 && m->cycles - t < 130000);        /* 75 bauds */
    run(130000); CHECK(heard(b, 9) == 1 && *b == 0x7F);
    w(0xF050, 0x49); w(0xF051, 'X'); run(200000); CHECK(heard(b, 9) < 0);       /* RTS au repos : pas de porteuse, rien ne part */
    w(0xF050, 9); w(0xF010, 0x30); w(0xF051, 'Y'); run(20000); CHECK(heard(b, 9) < 0); w(0xF010, 0x20);               /* voie à 1 200 bauds : non comprise */
    /* le serveur raccroche : le dernier caractère arrive, puis la porteuse tombe et reste tombée */
    SAY("!"); close(peer); peer = -1; CHECK_EQ(receive(), '!'); CHECK(until(LINE_LOST)); run(20); CHECK_EQ(r(0xF050) & 4, 4); CHECK(!called());
    w(0xF010, 0); run(20); CHECK_EQ(modem_state(m->modem), LINE_IDLE);
    /* raccrocher prévient le serveur */
    w(0xF010, 0x20); CHECK(until(LINE_OPEN)); answer(); w(0xF010, 0); run(20); usleep(2000); CHECK_EQ(recv(peer, b, 1, 0), 0);
    /* un instantané ne rappelle personne */
    w(0xF010, 0x20); CHECK(until(LINE_OPEN)); answer(); m->frame_pos = 0; CHECK(state_save(m, &c, "build/modem.sqs", msg));
    CHECK_EQ(state_load(m, &c, "build/modem.sqs", msg), STATE_OK); run(2000); CHECK_EQ(modem_state(m->modem), LINE_LOST); CHECK(!called());
    squale_reset(m); run(20); CHECK_EQ(modem_state(m->modem), LINE_IDLE);
}

static void test_addresses(void)
{
    static const char *const good[] = {"localhost:23", "a.b:1", "[::1]:65535"}, *const bad[] = {"", "a", "a:", ":5", "a:0", "a:65536", "a:12x", "a b:5", "::1:5", "[]:5", "a:-1"};
    for (size_t i = 0; i < sizeof good / sizeof *good; i++) CHECK(modem_address(good[i]));
    for (size_t i = 0; i < sizeof bad / sizeof *bad; i++) CHECK(!modem_address(bad[i]));
    CHECK(!media_modem(m, &c, "a", msg) && *c.modem && m->modem);              /* refusée : l'ancienne reste */
    CHECK(media_modem(m, &c, "127.0.0.1:1", msg));
    m->ram[0x1000] = 0x20; m->ram[0x1001] = 0xFE; m->cpu.pc = 0x1000;
    w(0xF010, 0x20); CHECK(until(LINE_FAILED)); run(20); CHECK_EQ(r(0xF050) & 4, 4);                    /* personne au bout */
    CHECK(media_modem(m, &c, address, msg)); run(20); CHECK_EQ(modem_state(m->modem), LINE_LOST);      /* changée ligne prise : n'appelle pas */
    CHECK(media_modem(m, &c, "", msg) && !m->modem && !*c.modem);
}

/* terminal en cartouche, avec le moniteur d'origine et avec SQLMON */
static void frames(int n) { while (n--) squale_frame(m); }
static void type(const char *s) { CHECK(squale_type(m, s)); frames(20 + 12 * (int)strlen(s)); }
static int ink(int row, int col, int color)                  /* points d'une couleur dans une case de 6 x 9, ligne et colonne depuis 1 */
{
    int n = 0;
    for (int y = 0; y < 9; y++) for (int x = 0; x < 6; x++) n += m->gdp.vram[(row * 9 - 2 + y) << 8 | (col * 6 + 2 + x)] == color;
    return n;
}

static int lost;                           /* images où l'ACIA signale un caractère perdu */
static void watch(int n) { while (n--) { squale_frame(m); lost += m->acia.ovrn; } }

/* le texte tapé arrive en entier au serveur, par morceaux */
static void typed(const char *s, const char *want)
{
    char b[128]; int n = 0, k;
    CHECK(squale_type(m, s));
    for (int i = 0; i < 40 + 10 * (int)strlen(s) && n < 100; i++) { watch(1); if (i % 8 == 0 && (k = heard(b + n, sizeof b - (size_t)n)) > 0) n += k; }
    CHECK_EQ(n, (int)strlen(want)); CHECK(!memcmp(b, want, strlen(want)));
}

static void test_terminal(const char *rom)
{
    lost = 0;
    char b[16], page[1200];
    if (!squale_load_rom(m, rom)) { printf("modem : %s absent, terminal non essayé avec lui\n", rom); return; }
    CHECK(squale_load_cart(m, "cartouches/terminal.rom")); CHECK(media_modem(m, &c, address, msg));
    squale_load_charset(m, "roms/charset_ef9365.rom");
    squale_reset(m); frames(300); type("o"); CHECK(until(LINE_OPEN)); answer(); frames(60);
    /* page Minitel : efface, position, couleur, accent, répétition, mosaïques, protocole */
    SAY("\x0C\x1F\x45\x4A\x1B\x41H\x1F\x46\x41\x1B\x42\x19\x42""e\x12\x43\x0E\x7F\x0F" "H\x1B\x39\x7BH\x1F\x40\x41\x1B\x47H"); frames(60);
    squale_screenshot(m, "build/terminal.ppm");
    CHECK(ink(5, 10, 3) > 8); CHECK(ink(6, 1, 5) > 5 && ink(6, 4, 5) == ink(6, 1, 5)); CHECK(!ink(6, 5, 5)); CHECK(ink(6, 6, 5) > 8 && ink(6, 7, 5) == ink(6, 6, 5));
    CHECK(!ink(1, 1, 0)); CHECK(!ink(6, 8, 5)); CHECK(ink(25, 1, 0) > 8);
    int k = sprintf(page, "\x0C");                            /* page pleine, d'une traite : rien ne se perd */
    for (int row = 1; row <= 24; row++) { k += sprintf(page + k, "\x1F%c\x41", 0x40 + row); for (int col = 1; col <= 39; col++) page[k++] = 'H'; }
    say(page, (size_t)k); watch(600); int whole = 0;
    for (int row = 1; row <= 24; row++) for (int col = 1; col <= 39; col++) whole += ink(row, col, 0) == ink(1, 1, 0);
    CHECK(ink(1, 1, 0) > 8); CHECK_EQ(whole, 24 * 39); CHECK_EQ(lost, 0);
    k = 0;                                                   /* CAN : efface la fin de la ligne, le curseur ne bouge pas */
    for (int row = 1; row <= 24; row += 2) k += sprintf(page + k, "\x1F%c\x45\x18Hugo", 0x40 + row);
    say(page, (size_t)k); watch(400); whole = 0;
    for (int row = 1; row <= 24; row += 2) whole += ink(row, 4, 0) == ink(1, 1, 0) && ink(row, 5, 0) == ink(1, 1, 0) && ink(row, 8, 0) > 5 && !ink(row, 9, 0) && !ink(row, 39, 0) && ink(row + 1, 39, 0);
    CHECK_EQ(whole, 12); CHECK_EQ(lost, 0);
    type("a\n"); frames(40); CHECK(heard(b, 16) == 3 && !memcmp(b, "a\x13\x41", 3));       /* Ret : touche Envoi */
    static const char keys[][4] = {"\x1B""2E", "\x1B""3G", "\x1B""4C", "\x1B""6F", "\x1B""7D", "\x1B""8B", "\x1B""9H", "\x7F""E", "\x1B#G"};     /* celles de SQTEL */
    for (size_t i = 0; i < sizeof keys / sizeof *keys; i++) {
        char t[4] = "";
        size_t n = strlen(keys[i]) - 1;
        memcpy(t, keys[i], n); type(t); frames(40);
        CHECK(heard(b, 16) == 2 && b[0] == 0x13 && b[1] == keys[i][n]);
    }
    type("\x1B""0"); frames(40); CHECK(heard(b, 16) < 0);                                    /* Échap 0, archivage : absent */
    SAY("\x0C"); type("\x1B"); SAY("H"); frames(30); CHECK(ink(1, 1, 0) > 8);               /* on reçoit en attendant le chiffre */
    type("5"); CHECK(heard(b, 16) < 0);
    type("\x1B""1"); CHECK_EQ(modem_state(m->modem), LINE_IDLE); CHECK_EQ(recv(peer, b, 1, 0), 0);              /* Échap 1 raccroche */
    type("x"); type("o"); CHECK(until(LINE_OPEN)); answer(); frames(60);
    close(peer); peer = -1; frames(60); CHECK_EQ(modem_state(m->modem), LINE_IDLE);          /* le programme a raccroché */
    type("x"); type("n"); CHECK(until(LINE_OPEN)); answer(); frames(60);                      /* texte simple */
    k = 0; for (int row = 0; row < 40; row++) k += sprintf(page + k, "ligne %02d\r\n", row);
    say(page, (size_t)k); watch(500); CHECK_EQ(lost, 0); squale_screenshot(m, "build/texte.ppm");
    CHECK(ink(15, 8, 0) > 5 && !ink(3, 9, 0) && !ink(4, 9, 0) && !ink(17, 1, 0));      /* 25 lignes, effacement, puis 15 */
    type("b\n"); frames(40); CHECK(heard(b, 16) == 2 && !memcmp(b, "b\r", 2));
    type("\x1B""xa"); frames(40); CHECK(heard(b, 16) == 3 && !memcmp(b, "\x1Bxa", 3));
    /* toutes les touches, puis taper pendant que le serveur parle : rien ne se perd, ni dans un sens ni dans l'autre */
    static const char *const all[] = {"abcdefghijklm", "nopqrstuvwxyz", "ABCDEFGHIJKLM", "NOPQRSTUVWXYZ", "0123456789,;:.-/", "!\"#$%&'()<>?=*+ "};
    for (size_t i = 0; i < sizeof all / sizeof *all; i++) typed(all[i], all[i]);
    k = sprintf(page, "\x0C"); for (int row = 0; row < 24; row++) { k += sprintf(page + k, "%s", row ? "\r\n" : ""); for (int col = 1; col <= 39; col++) page[k++] = 'H'; }
    say(page, (size_t)k); typed("abcdefghijklmnopqrstuvwxyz0123456789", "abcdefghijklmnopqrstuvwxyz0123456789"); watch(200); whole = 0;
    for (int row = 1; row <= 24; row++) for (int col = 1; col <= 39; col++) whole += ink(row, col, 0) == ink(1, 1, 0);
    CHECK(ink(1, 1, 0) > 8); CHECK_EQ(whole, 24 * 39); CHECK_EQ(lost, 0);
    key_set(m, 7, 3, true); watch(100); key_set(m, 7, 3, false); watch(100);                  /* deux secondes : répétée après une demie, au rythme de la ligne */
    { char t[64]; k = heard(t, 64); CHECK(k >= 9 && k <= 13); for (int i = 0; i < k; i++) CHECK_EQ(t[i], 'c'); }
    type("\x1B""1"); type("x"); key_set(m, 7, 5, true); CHECK(until(LINE_OPEN)); answer(); frames(20); key_set(m, 7, 5, false); frames(60);
    CHECK(heard(b, 16) < 0);                                 /* la touche qui a répondu à la question n'est pas envoyée */
    type("\x1B""1");
}

int main(void)
{
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_addr.s_addr = htonl(INADDR_LOOPBACK)};
    socklen_t n = sizeof a;
    server = socket(AF_INET, SOCK_STREAM, 0);
    if (server < 0 || bind(server, (struct sockaddr *)&a, sizeof a) || listen(server, 4) || getsockname(server, (struct sockaddr *)&a, &n)) { puts("modem : pas de réseau local, essai sauté"); return 0; }
    struct timeval t = {5, 0};
    setsockopt(server, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof t);
    snprintf(address, sizeof address, "127.0.0.1:%d", ntohs(a.sin_port));
    m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    config_init(&c);
    CHECK(media_modem(m, &c, address, msg));
    test_line(); test_addresses(); test_terminal("roms/sqmon_2r1.bin"); test_terminal("rom/moniteur.bin");
    squale_free(m);
    free(m);
    return done("modem");
}
