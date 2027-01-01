/* SPDX-License-Identifier: EUPL-1.2 */
#include "config.h"
#include "debug.h"
#include "state.h"
#include "systeme.h"
#include <getopt.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

static void usage(void)
{
    puts("Phosquale " PHOSQUALE_VERSION " - émulateur du Squale d'Apollo 7\n"
         "Usage : phosquale [options]\n"
         "  -r, --rom FICHIER       moniteur, 4 ou 8 Kio, ou « libre » (défaut : roms/sqmon_2r1.bin, sinon le moniteur libre)\n"
         "      --boot-rom          ROM d'amorçage maison, pour cartouches seulement\n"
         "      --charset FICHIER   caractères de l'EF9365, 480 octets, ou libre (défaut : charset_ef9365.rom, cherché dans roms/, ici et à côté du programme)\n"
         "  -c, --cart FICHIER      cartouche, 64 Kio au plus\n"
         "  -t, --tape FICHIER      cassette .wav ; taper E, sa lecture part seule\n"
         "      --turbo-tape        accélère pendant la lecture de la cassette\n"
         "      --record FICHIER    écrit en .wav, à la sortie, ce que la machine a enregistré (commande S)\n"
         "      --disk FICHIER      disquette du premier lecteur, .dsk ou .imd ; réécrite à la sortie si elle a changé\n"
         "      --disk2 FICHIER     disquette du second lecteur\n"
         "      --protect           disquettes protégées en écriture\n"
         "      --new-disk F.imd    crée une disquette vierge, non formatée, et s'arrête\n"
         "  -d, --debug             débogueur dans le terminal, avec ou sans fenêtre ; ? pour l'aide, Ctrl+C ou F9 pour y revenir\n"
         "  -n, --headless          sans fenêtre\n"
         "  -f, --frames N          s'arrête après N images (sans fenêtre ; défaut 500)\n"
         "      --type-keys TEXTE   tape TEXTE (\\n = Ret)\n"
         "      --type-at N         ... après N images (défaut 100)\n"
         "      --screenshot F.ppm  copie d'écran à la sortie\n"
         "      --audio-wav F.wav   enregistre le son (sans fenêtre)\n"
         "      --scale N           agrandissement de la fenêtre, 1 à 6 (défaut 3)\n"
         "      --config FICHIER    réglages de la fenêtre (défaut : phosquale.cfg, écrit par le menu F1)\n"
         "      --no-config         sans fichier de réglages\n"
         "      --state FICHIER     reprend un instantané .sqs ; il remplace moniteur, cartouche, cassette et disquettes\n"
         "      --save-state F.sqs  enregistre un instantané à la sortie\n"
         "      --printer FICHIER   imprimante : .png, pages d'une Epson FX-80 (F-001.png...) ; sinon texte, ajouté au fichier.\n"
         "                          Sans cette option : réglage du menu F1 avec fenêtre, aucune imprimante sans fenêtre\n"
         "      --modem HOTE:PORT   adresse appelée en TCP quand un programme prend la ligne\n"
         "      --wifi              carte Wi-Fi picowifi2ext en F0A0 : un programme y compose par ATDT hote:port\n"
         "      --nano              coupleur Nano-Réseau en F0B0 : réseau local de salle de classe\n"
         "      --nano-hote H:PORT  relie le coupleur à un maître Nano-Réseau (boucle locale) ; --nano-numero N : numéro de poste 1 à 31 (défaut 1)\n"
         "      --nano-fidele N     coupleur Nano-Réseau fidèle (MC6854) en F0B0, station N (1 à 31) ; exclusif de --nano\n"
         "      --nano-fidele-hote H:PORT  relie le coupleur fidèle à un bus distant (serveur nanobus) au lieu du bus interne\n"
         "      --pen X,Y           crayon optique posé sur l'écran, (0,0) en bas à gauche (sans fenêtre)\n"
         "  -h, --help / -V, --version\n"
         "Fenêtre : F1 menu, F2 et F4 instantané rapide (sauver, reprendre), F5 réinitialise, F6 lecture ou pause, F7 rembobine, F10 quitte, F11 plein écran, F12 copie d'écran ; manettes du PC, ou pavé numérique et 0 pour le tir ; crayon optique : souris, bouton gauche");
}

static void interrupted(int sig) { (void)sig; debug_break(); }

static bool number(const char *s, long lo, long hi, long *v)
{
    char *end;
    *v = strtol(s, &end, 10);
    return end != s && !*end && *v >= lo && *v <= hi;
}

static void put32(FILE *f, uint32_t v) { for (int i = 0; i < 4; i++, v >>= 8) fputc((int)(v & 255), f); }

static void wav_header(FILE *f, uint32_t samples)
{
    fputs("RIFF", f); put32(f, 36 + samples * 2); fputs("WAVEfmt ", f);
    put32(f, 16); put32(f, 1 | (1 << 16)); put32(f, AUDIO_RATE); put32(f, AUDIO_RATE * 2); put32(f, 2 | (16 << 16));
    fputs("data", f); put32(f, samples * 2);
}

#define CHARSET "charset_ef9365.rom"
static bool find_charset(squale_t *m)      /* dans roms/ puis ici, d'abord du dossier courant, ensuite de celui du programme */
{
    static const char *const names[] = {"roms/" CHARSET, CHARSET};
    char p[PATH_CAP];
    for (int i = 0; i < 2; i++) if (squale_load_charset(m, names[i])) return true;
    for (int i = 0; i < 2; i++) if (system_beside(p, sizeof p, names[i]) && squale_load_charset(m, p)) return true;
    return false;
}

int main(int argc, char **argv)
{
    enum { O_CHARSET = 256, O_BOOT, O_TYPE, O_TYPEAT, O_SHOT, O_WAV, O_SCALE, O_TURBO, O_REC, O_DISK, O_DISK2, O_PROTECT, O_NEW, O_CFG, O_NOCFG, O_STATE, O_SAVESTATE, O_PRINTER, O_PEN, O_MODEM, O_WIFI, O_NANO, O_NANOHOTE, O_NANONUM, O_NANOFID, O_NANOFIDHOTE };
    static const struct option opts[] = {
        {"rom", 1, 0, 'r'}, {"cart", 1, 0, 'c'}, {"tape", 1, 0, 't'}, {"turbo-tape", 0, 0, O_TURBO}, {"record", 1, 0, O_REC}, {"disk", 1, 0, O_DISK}, {"disk2", 1, 0, O_DISK2}, {"protect", 0, 0, O_PROTECT}, {"new-disk", 1, 0, O_NEW}, {"headless", 0, 0, 'n'}, {"debug", 0, 0, 'd'}, {"frames", 1, 0, 'f'}, {"help", 0, 0, 'h'},
        {"version", 0, 0, 'V'}, {"charset", 1, 0, O_CHARSET}, {"boot-rom", 0, 0, O_BOOT}, {"type-keys", 1, 0, O_TYPE},
        {"wifi", 0, 0, O_WIFI}, {"type-at", 1, 0, O_TYPEAT}, {"screenshot", 1, 0, O_SHOT}, {"audio-wav", 1, 0, O_WAV}, {"scale", 1, 0, O_SCALE}, {"config", 1, 0, O_CFG}, {"no-config", 0, 0, O_NOCFG}, {"state", 1, 0, O_STATE}, {"save-state", 1, 0, O_SAVESTATE}, {"printer", 1, 0, O_PRINTER}, {"pen", 1, 0, O_PEN}, {"modem", 1, 0, O_MODEM}, {"nano", 0, 0, O_NANO}, {"nano-hote", 1, 0, O_NANOHOTE}, {"nano-numero", 1, 0, O_NANONUM}, {"nano-fidele", 1, 0, O_NANOFID}, {"nano-fidele-hote", 1, 0, O_NANOFIDHOTE}, {0, 0, 0, 0}};
    const char *rom = NULL, *charset = NULL, *cart = NULL, *shot = NULL, *wav = NULL, *tape = NULL, *rec = NULL, *disk[2] = {NULL, NULL}, *blank = NULL, *cfg = "phosquale.cfg", *state = NULL, *keep = NULL, *paper = NULL, *phone = NULL, *nanohote = NULL, *nanofidhote = NULL;
    char msg[MSG_CAP];
    config_t c;
    char *text = NULL;
    bool headless = false, boot = false, turbo = false, debug = false, protect = false, wifi = false, nano = false;
    long frames = 500, type_at = 100, scale = 0, nanonum = 1, nanofid = -1;
    int o, rc = 1, pen[2] = {-1, -1};
    system_start(argc, argv);
    while ((o = getopt_long(argc, argv, "r:c:t:dnf:hV", opts, NULL)) != -1) {
        bool ok = true;
        switch (o) {
        case 'r': rom = optarg; break;
        case 'c': cart = optarg; break;
        case 't': tape = optarg; break;
        case O_TURBO: turbo = true; break;
        case O_REC: rec = optarg; break;
        case O_DISK: disk[0] = optarg; break;
        case O_DISK2: disk[1] = optarg; break;
        case O_PROTECT: protect = true; break;
        case O_NEW: blank = optarg; break;
        case O_CFG: cfg = optarg; break;
        case O_NOCFG: cfg = NULL; break;
        case O_STATE: state = optarg; break;
        case O_SAVESTATE: keep = optarg; break;
        case O_PEN: { char z; ok = sscanf(optarg, "%d,%d%c", &pen[0], &pen[1], &z) == 2 && pen[0] >= 0 && pen[0] < 256 && pen[1] >= 0 && pen[1] < 256; break; }
        case O_MODEM: phone = optarg; break;
        case O_WIFI: wifi = true; break;
        case O_NANO: nano = true; break;
        case O_NANOHOTE: nanohote = optarg; break;
        case O_NANONUM: ok = number(optarg, 1, 31, &nanonum); break;
        case O_NANOFID: ok = number(optarg, 1, 31, &nanofid); break;
        case O_NANOFIDHOTE: nanofidhote = optarg; break;
        case O_PRINTER: paper = optarg; break;
        case 'd': debug = true; break;
        case 'n': headless = true; break;
        case 'f': ok = number(optarg, 1, 10000000, &frames); break;
        case 'h': usage(); return 0;
        case 'V': puts("phosquale " PHOSQUALE_VERSION); return 0;
        case O_CHARSET: charset = optarg; break;
        case O_BOOT: boot = true; break;
        case O_TYPE: text = optarg; break;
        case O_TYPEAT: ok = number(optarg, 0, 1000000, &type_at); break;
        case O_SHOT: shot = optarg; break;
        case O_WAV: wav = optarg; break;
        case O_SCALE: ok = number(optarg, 1, 6, &scale); break;
        default: return 2;
        }
        if (!ok) { fprintf(stderr, "Valeur invalide : %s\n", optarg); return 2; }
    }
    if (optind < argc) { fprintf(stderr, "Argument inattendu : %s\n", argv[optind]); return 2; }

    if (blank) {
        disk_t *d = access(blank, F_OK) ? disk_blank() : NULL;               /* n'écrase jamais un fichier */
        size_t n = strlen(blank);
        bool ok = d && !(n > 4 && !strcasecmp(blank + n - 4, ".dsk")) && disk_save(d, blank);
        disk_free(d);
        if (!ok) fprintf(stderr, "Disquette vierge refusée (nouveau fichier .imd attendu) : %s\n", blank);
        return !ok;
    }
    squale_t *m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    config_init(&c);
    if (!headless && cfg) config_load(&c, cfg);
    if (scale) c.scale = (int)scale;
    c.turbo |= turbo;
    c.protect |= protect;
    c.wifi |= wifi;
    if (c.wifi) squale_plug_wifi(m, wifi_open());
    c.nano |= nano;
    if (nanohote) c.nano = true;                 /* --nano-hote implique le coupleur */
    if (c.nano && !m->nano) squale_plug_nano(m, nano_open());
    if (nanohote) {
        char h[LINE_CAP]; int pt;
        if (sscanf(nanohote, "%63[^:]:%d", h, &pt) != 2 || pt < 1 || pt > 65535) {
            fprintf(stderr, "Adresse --nano-hote invalide (HOTE:PORT attendu) : %s\n", nanohote); goto out;
        }
        poste_t *p = poste_ouvre(m->nano, h, (uint16_t)pt, (uint8_t)nanonum);
        if (!p) { fprintf(stderr, "Nano-Réseau : connexion au maître %s impossible\n", nanohote); goto out; }
        squale_plug_nano_poste(m, p);
    }
    if (nanofidhote && nanofid < 0) {
        fprintf(stderr, "--nano-fidele-hote exige --nano-fidele N\n"); goto out;
    }
    if (nanofid >= 0) {
        if (m->nano || m->nano_poste) {
            fprintf(stderr, "--nano-fidele est exclusif de --nano / --nano-hote\n"); goto out;
        }
        squale_plug_nanofid(m, nanofid_open((uint8_t)nanofid));
        if (!m->nanofid) { fprintf(stderr, "Nano-Réseau fidèle : initialisation impossible\n"); goto out; }
        if (nanofidhote) {
            char h[LINE_CAP]; int pt;
            if (sscanf(nanofidhote, "%63[^:]:%d", h, &pt) != 2 || pt < 1 || pt > 65535) {
                fprintf(stderr, "Adresse --nano-fidele-hote invalide (HOTE:PORT attendu) : %s\n", nanofidhote); goto out;
            }
            if (!nanofid_relie(m->nanofid, h, (uint16_t)pt)) {
                fprintf(stderr, "Nano-Réseau fidèle : connexion au bus %s impossible\n", nanofidhote); goto out;
            }
        }
    }
    if (rom && !media_set_rom(m, rom)) { fprintf(stderr, "ROM refusée (4 ou 8 Kio attendus) : %s\n", rom); goto out; }
    if (!rom && !boot) media_set_rom(m, NULL);
    if (charset && strcmp(charset, "libre") && !squale_load_charset(m, charset)) { fprintf(stderr, "Jeu de caractères refusé (480 octets attendus) : %s\n", charset); goto out; }
    if (!charset && !find_charset(m)) fputs("Caractères de l'EF9365 absents : caractères libres. Mettre " CHARSET " (480 octets) à côté du programme pour les avoir\n", stderr);
    if (cart && !squale_load_cart(m, cart)) { fprintf(stderr, "Cartouche refusée (64 Kio au plus) : %s\n", cart); goto out; }
    if (tape && !squale_load_tape(m, tape)) { fprintf(stderr, "Cassette refusée (WAV, 8 ou 16 bits attendu) : %s\n", tape); goto out; }
    for (int i = 0; i < 2; i++) {
        if (!disk[i]) continue;
        if (!squale_load_disk(m, i, disk[i])) { fprintf(stderr, "Disquette refusée (.dsk ou .imd attendu) : %s\n", disk[i]); goto out; }
    }
    /* réglages : le moniteur sauf --rom ou --boot-rom, les supports si la ligne de commande n'en donne aucun */
    config_t want = c;
    c.rom[0] = c.cart[0] = c.tape[0] = c.disk[0][0] = c.disk[1][0] = 0;
    if (rom) snprintf(c.rom, sizeof c.rom, "%s", rom);
    else if (!boot && *want.rom && !media_rom(m, &c, want.rom, msg)) fprintf(stderr, "%s\n", msg);
    if (cart || tape || disk[0] || disk[1]) {
        snprintf(c.cart, sizeof c.cart, "%s", cart ? cart : "");
        snprintf(c.tape, sizeof c.tape, "%s", tape ? tape : "");
        for (int i = 0; i < 2; i++) snprintf(c.disk[i], sizeof c.disk[i], "%s", disk[i] ? disk[i] : "");
    } else {
        if (*want.cart && !media_cart(m, &c, want.cart, msg)) fprintf(stderr, "%s\n", msg);
        if (*want.tape && !media_tape(m, &c, want.tape, msg)) fprintf(stderr, "%s\n", msg);
        for (int i = 0; i < 2; i++) if (*want.disk[i] && !media_disk(m, &c, i, want.disk[i], msg)) fprintf(stderr, "%s\n", msg);
    }
    media_protect(m, &c);
    if (!phone && !headless && *want.modem) phone = want.modem;
    c.modem[0] = 0;
    if (phone && !media_modem(m, &c, phone, msg)) { fprintf(stderr, "%s\n", msg); goto out; }
    if (paper) {
        const char *e = strrchr(paper, '.');
        c.printer = e && !strcasecmp(e, ".png") ? PRN_EPSON : PRN_TEXT;
        squale_plug_printer(m, printer_open(c.printer, paper));
    } else if (!headless) media_printer(m, &c, c.printer);
    m->recording = rec != NULL;
    squale_reset(m);
    if (state) {
        state_result_t r = state_load(m, &c, state, msg);
        if (r != STATE_OK) fprintf(stderr, "%s\n", msg);
        if (r == STATE_FAILED) goto out;
    }
    if (headless) squale_pen(m, pen[0], 255 - pen[1]);
    if (text) {
        for (char *p = text; (p = strstr(p, "\\n"));) { *p = '\n'; memmove(p + 1, p + 2, strlen(p + 2) + 1); }
        if (!squale_type(m, text)) { fprintf(stderr, "Texte impossible à taper\n"); goto out; }
        m->type_wait = (uint32_t)type_at;
    }
    if (debug) {
        debug_open(stdin, stdout, isatty(0));
        if (isatty(0)) signal(SIGINT, interrupted);
    }
    rc = 0;
    if (headless) {
        FILE *w = wav ? fopen(wav, "wb") : NULL;
        uint32_t samples = 0;
        if (wav && !w) { fprintf(stderr, "Écriture impossible : %s\n", wav); rc = 1; goto out; }
        if (w) wav_header(w, 0);
        for (long i = 0; debug ? !debug_quit() : i < frames; i++) {
            m->audio_len = 0;
            if (debug) debug_frame(m); else squale_frame(m);
            for (uint32_t k = 0; w && k < m->audio_len; k++) { fputc(m->audio[k] & 255, w); fputc((m->audio[k] >> 8) & 255, w); }
            samples += m->audio_len;
        }
        if (w) { rewind(w); wav_header(w, samples); fclose(w); }
        if (m->cpu.illegal) fprintf(stderr, "Attention : %u code(s) inconnu(s) du 6809\n", m->cpu.illegal);
    } else {
#ifdef HAVE_SDL2
        rc = sdl_run(m, &c, cfg);
#else
        fputs("Construit sans SDL2 : utilisez --headless\n", stderr);
        rc = 2;
#endif
    }
    if (keep && !state_save(m, &c, keep, msg)) { fprintf(stderr, "%s\n", msg); rc = 1; }
    for (int i = 0; i < FDC_DRIVES; i++) {
        if (!media_eject(m, i, msg)) rc = 1;
        if (*msg) { fprintf(stderr, "%s\n", msg); rc = 1; }
    }
    if (rec && !rec_save(&m->rec, rec)) { fprintf(stderr, "Rien d'enregistré, ou écriture impossible : %s\n", rec); rc = 1; }
    if (shot && !squale_screenshot(m, shot)) { fprintf(stderr, "Écriture impossible : %s\n", shot); rc = 1; }
out:
    squale_free(m);
    free(m);
    return rc;
}
