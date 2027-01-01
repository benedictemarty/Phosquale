/* SPDX-License-Identifier: EUPL-1.2 */
#include "squale.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* bits 0 à 2 : bleu, vert, rouge, actifs à 0 ; bit 3 : demi-intensité, 0,59 de la pleine
 * d'après une mesure sur un vrai Squale (docs/squale/materiel.md) */
const uint8_t palette[16][3] = {
    {255, 255, 255}, {255, 255, 0}, {255, 0, 255}, {255, 0, 0}, {0, 255, 255}, {0, 255, 0}, {0, 0, 255}, {0, 0, 0},
    {150, 150, 150}, {150, 150, 0}, {150, 0, 150}, {150, 0, 0}, {0, 150, 150}, {0, 150, 0}, {0, 0, 150}, {0, 0, 0}};

uint32_t crc32_of(const void *d, size_t n)
{
    const uint8_t *p = d;
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int i = 0; i < 8; i++) c = (c >> 1) ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

/* ---------- cartouche : lue octet par octet, l'adresse vient des compteurs U73 et U74 ---------- */

static void cart_data(squale_t *m) { m->cart_pia.p[0].in = m->cart ? m->cart[m->cart_addr % m->cart_size] : 0xFF; }

#define ACK_CYCLES 88                      /* environ 100 µs : l'imprimante émulée n'est jamais occupée */

static void cart_c2(void *ud, int port, bool level)          /* U72, CA2 : horloge des compteurs ; CB2 : validation de l'imprimante */
{
    squale_t *m = ud;
    if (port && !level && m->printer && m->cart_pia.p[1].ddr == 0xFF) {
        printer_byte(m->printer, pia_pins(&m->cart_pia.p[1]));
        m->ack = ACK_CYCLES;
    }
    if (port || level || (m->kbd.p[1].c2)) return;            /* front descendant, hors remise à zéro */
    m->cart_addr++;
    cart_data(m);
}

void squale_plug_printer(squale_t *m, printer_t *p)
{
    printer_close(m->printer);
    m->printer = p;
    if (p) m->ack = ACK_CYCLES;            /* à la mise sous tension, sa sortie ACK monte : libère un programme déjà en attente (supposé) */
}

void squale_plug_modem(squale_t *m, modem_t *line)
{
    modem_close(m->modem);
    m->modem = line;
}

void squale_plug_wifi(squale_t *m, wifi_t *card)
{
    wifi_close(m->wifi);
    m->wifi = card;
}

void squale_plug_nano(squale_t *m, nano_t *card)
{
    nano_close(m->nano);
    m->nano = card;
}

void squale_plug_nano_poste(squale_t *m, poste_t *p)
{
    poste_ferme(m->nano_poste);
    m->nano_poste = p;
}

void squale_plug_nanofid(squale_t *m, nanofid_t *card)
{
    nanofid_close(m->nanofid);
    m->nanofid = card;
}

static void kbd_c2(void *ud, int port, bool level)           /* U75, CB2 : remise à zéro des compteurs */
{
    squale_t *m = ud;
    if (port != 1 || !level) return;
    m->cart_addr = 0;
    cart_data(m);
}

/* ---------- carte contrôleur de disquettes : WD1770 si A3 = 0, PIA si A3 = 1 ---------- */

static void drives(squale_t *m)            /* port B : lecteurs 3 à 0, face, simple densité ; tout à 1 sans programmation */
{
    uint8_t v = pia_pins(&m->fdc_pia.p[1]);
    m->fdc.drive = v & 8 ? 0 : v & 4 ? 1 : v & 2 ? 2 : v & 1 ? 3 : -1;
    m->fdc.side = v & 0x10;
    m->fdc.dd = !(v & 0x20);
}

bool squale_load_disk(squale_t *m, int drive, const char *path)
{
    disk_t *d = disk_open(path);
    if (!d) return false;
    if (!squale_eject(m, drive)) { disk_free(d); return false; }
    disk_free(d);                          /* relue : l'éjection a pu réécrire ce même fichier */
    if (!(d = disk_open(path))) return false;
    m->fdc.disk[drive] = d;
    m->fdc_on = true;
    return true;
}

bool squale_eject(squale_t *m, int drive)
{
    disk_t *d = m->fdc.disk[drive];
    if (d && d->dirty && d->path && !disk_save(d, d->path)) return false;
    disk_free(d);
    m->fdc.disk[drive] = NULL;
    return true;
}

/* ---------- bus ---------- */

static uint8_t pixels(const squale_t *m, int first)          /* deux points, IRVB chacun */
{
    return (uint8_t)(m->gdp.latch[first] << 4 | m->gdp.latch[first + 1]);
}

uint8_t squale_peek(const squale_t *m, uint16_t a)
{
    if (a < 0xF000) return m->ram[a];
    if (a >= 0xF100) return m->rom[(a & 0xFFF) | (m->rom_banked && (m->reg1 & 0x80) ? 0x1000 : 0)];
    switch (a >> 4 & 15) {
    case 0: return ef_peek(&m->gdp, a & 15);
    case 2: return pixels(m, 0);
    case 3: return pixels(m, 2);
    case 4:
        if (a & 4) return pia_peek(&m->kbd, a & 3);
        return a & 8 ? pia_peek(&m->cart_pia, a & 3) : 0xFF;
    case 5: return acia_peek(&m->acia, a & 1);
    case 6: return ay_read(&m->ay);
    case 8: return !m->fdc_on ? 0xFF : a & 8 ? pia_peek(&m->fdc_pia, a & 3) : fdc_peek(&m->fdc, a & 3);
    case 10: return m->wifi ? wifi_peek(m->wifi, a & 3) : 0xFF;
    case 11:
        if (m->nanofid) return nanofid_peek(m->nanofid, a & 7);
        return m->nano ? nano_peek(m->nano, a & 3) : 0xFF;
    default: return 0xFF;
    }
}

static uint8_t bus_read(void *ud, uint16_t a)
{
    squale_t *m = ud;
    if (a < 0xF010 && a >= 0xF000) return ef_read(&m->gdp, a & 15);
    if ((a & 0xFFFC) == 0xF044) return pia_read(&m->kbd, a & 3);
    if ((a & 0xFFFC) == 0xF048) return pia_read(&m->cart_pia, a & 3);
    if ((a & 0xFFF0) == 0xF050) { m->polled = m->frames; return acia_read(&m->acia, a & 1); }
    if ((a & 0xFFF8) == 0xF080 && m->fdc_on) return fdc_read(&m->fdc, a & 3);
    if ((a & 0xFFF0) == 0xF0A0 && m->wifi) return wifi_read(m->wifi, a & 3);
    if ((a & 0xFFF0) == 0xF0B0 && m->nanofid) return nanofid_read(m->nanofid, a & 7);
    if ((a & 0xFFF0) == 0xF0B0 && m->nano) return nano_read(m->nano, a & 3);
    return squale_peek(m, a);
}

static void bus_write(void *ud, uint16_t a, uint8_t v)
{
    squale_t *m = ud;
    if (a < 0xF000) { m->ram[a] = v; return; }
    if (a >= 0xF100) return;
    switch (a >> 4 & 15) {
    case 0: ef_write(&m->gdp, a & 15, v); break;
    case 1: m->reg1 = v; m->gdp.color = v & 15; break;
    case 4:
        if (a & 4) { pia_write(&m->kbd, a & 3, v); squale_inputs(m); }
        if (a & 8) pia_write(&m->cart_pia, a & 3, v);
        break;
    case 5:
        /* Le Squale ne commande pas le moteur. À la place de l'utilisateur, la lecture ou l'enregistrement part quand un
         * programme sort l'ACIA de sa réinitialisation, bit K7 de REG1 à 1 : lecture si RTS est au repos. */
        if (!(a & 1) && acia_held(&m->acia) && (v & 3) != 3 && (m->reg1 & 0x10)) {
            if ((v & 0x60) != 0x40) { m->rec_on = true; m->rec_gap = 0; }
            else if (m->tape_pos < m->tape.len) m->playing = true;
        }
        acia_write(&m->acia, a & 1, v);
        break;
    case 6:
        if (a & 1) ay_write(&m->ay, v);
        else m->ay.addr = v;
        break;
    case 8:
        if (!m->fdc_on) break;
        if (a & 8) { pia_write(&m->fdc_pia, a & 3, v); drives(m); }
        else fdc_write(&m->fdc, a & 3, v);
        break;
    case 10:
        if (m->wifi) wifi_write(m->wifi, a & 3, v);
        break;
    case 11:
        if (m->nanofid) nanofid_write(m->nanofid, a & 7, v);
        else if (m->nano) nano_write(m->nano, a & 3, v);
        break;
    default: break;
    }
}

/* ---------- machine ---------- */

void squale_init(squale_t *m)
{
    m->cpu.rd = bus_read;
    m->cpu.wr = bus_write;
    m->cpu.ud = m->kbd.ud = m->cart_pia.ud = m;
    m->kbd.c2 = kbd_c2;
    m->cart_pia.c2 = cart_c2;
    bootrom_build(m->rom);
    m->internal = true;
    ef_builtin_charset(&m->gdp);
    squale_reset(m);
}

void squale_free(squale_t *m)
{
    free(m->cart);
    m->cart = NULL;
    for (int i = 0; i < FDC_DRIVES; i++) { disk_free(m->fdc.disk[i]); m->fdc.disk[i] = NULL; }
    tape_free(&m->tape);
    free(m->rec.data);
    squale_plug_printer(m, NULL);
    squale_plug_modem(m, NULL);
    squale_plug_wifi(m, NULL);
    squale_plug_nano_poste(m, NULL);
    squale_plug_nano(m, NULL);
    squale_plug_nanofid(m, NULL);
    m->rec = (tape_rec_t){0};
}

void squale_reset(squale_t *m)
{
    m->reg1 = 0;
    pia_reset(&m->kbd);
    pia_reset(&m->cart_pia);
    pia_reset(&m->fdc_pia);
    m->fdc_pia.p[0].in = m->fdc_pia.p[1].in = 0xFF;
    fdc_reset(&m->fdc);
    drives(m);
    m->ack = 0;
    m->cart_addr = 0;
    cart_data(m);
    ef_reset(&m->gdp);
    m->gdp.color = 0;
    ay_reset(&m->ay);
    m->acia.dcd = true;
    acia_reset(&m->acia);
    if (m->wifi) wifi_reset(m->wifi);
    if (m->nano) nano_reset(m->nano);
    if (m->nanofid) nanofid_reset(m->nanofid);
    squale_inputs(m);
    m->frame_pos = 0;
    m6809_reset(&m->cpu);
}

static uint8_t *load(const char *path, size_t max, size_t *n)
{
    FILE *f = fopen(path, "rb");
    uint8_t *d = malloc(max + 1);
    *n = f && d ? fread(d, 1, max + 1, f) : 0;
    if (f) fclose(f);
    if (*n && *n <= max) return d;
    free(d);
    return NULL;
}

bool squale_load_rom(squale_t *m, const char *path)
{
    size_t n;
    uint8_t *d = load(path, sizeof m->rom, &n);
    bool ok = d && (n == 0x1000 || n == 0x2000);
    if (ok) {
        memcpy(m->rom, d, n);
        m->rom_banked = n == 0x2000;
        m->internal = false;
    }
    free(d);
    return ok;
}

void squale_open_rom(squale_t *m)
{
    memcpy(m->rom, open_rom, sizeof m->rom);
    m->rom_banked = true;
    m->internal = false;
}

bool squale_load_charset(squale_t *m, const char *path)
{
    size_t n;
    uint8_t *d = load(path, EF_CHARSET, &n);
    bool ok = d && n == EF_CHARSET;
    if (ok) memcpy(m->gdp.charset, d, n);
    free(d);
    return ok;
}

bool squale_load_cart(squale_t *m, const char *path)
{
    size_t n;
    uint8_t *d = load(path, 0x10000, &n);
    if (!d) return false;
    free(m->cart);
    m->cart = d;
    m->cart_size = (uint32_t)n;
    cart_data(m);
    return true;
}

bool squale_load_tape(squale_t *m, const char *path)
{
    if (!tape_load(&m->tape, path)) return false;
    squale_rewind(m);
    return true;
}

void squale_remove_cart(squale_t *m)
{
    free(m->cart);
    m->cart = NULL;
    m->cart_size = 0;
    cart_data(m);
}

void squale_remove_tape(squale_t *m)
{
    tape_free(&m->tape);
    m->tape = (tape_t){0};
    squale_rewind(m);
}

void squale_rewind(squale_t *m) { m->tape_pos = m->tape_acc = 0; m->playing = false; }
bool squale_tape_busy(const squale_t *m) { return m->playing && m->frames - m->polled < 2; }

static void tape(squale_t *m, uint32_t cycles)
{
    uint8_t s = TAPE_ONE;
    bool rxd = true, carrier = false;
    if (m->modem) modem_run(m->modem, cycles, m->reg1 & 0x20, m->acia.txd, !(m->reg1 & 0x10) && acia_rts(&m->acia), &rxd, &carrier);
    if (m->playing) {
        for (m->tape_acc += cycles * m->tape.rate; m->tape_acc >= CPU_HZ; m->tape_acc -= CPU_HZ) m->tape_pos++;
        if (m->tape_pos < m->tape.len) s = m->tape.state[m->tape_pos];
        else { m->tape_pos = m->tape.len; m->playing = false; }
    }
    if (!m->playing && carrier) s = (uint8_t)(TAPE_CARRIER | (rxd ? TAPE_ONE : 0));      /* la bande l'emporte sur la ligne */
    acia_run(&m->acia, cycles, s & TAPE_ONE, !(s & TAPE_CARRIER), m->reg1 & 0x10);
    if (!m->recording) return;
    if (m->rec_on && !acia_rts(&m->acia)) { m->rec_on = false; m->rec_gap = REC_RATE; }           /* puis une seconde de silence */
    if (!m->rec_on && !m->rec_gap) return;
    for (m->rec_acc += cycles * REC_RATE; m->rec_acc >= CPU_HZ; m->rec_acc -= CPU_HZ) {
        rec_add(&m->rec, m->rec_on ? (m->acia.txd ? 1300 : 2100) : 0);
        if (m->rec_gap) m->rec_gap--;
    }
}

static void sound(squale_t *m, uint32_t cycles)
{
    for (m->ay_acc += cycles; m->ay_acc >= 4; m->ay_acc -= 4) {              /* 8 périodes de 1,75 MHz */
        m->audio_sum += ay_tick(&m->ay);
        m->audio_n++;
        m->audio_acc += AUDIO_RATE;
        if (m->audio_acc < CPU_HZ / 4) continue;
        m->audio_acc -= CPU_HZ / 4;
        double v = m->audio_sum / m->audio_n;
        m->audio_sum = 0;
        m->audio_n = 0;
        m->audio_dc += (v - m->audio_dc) * 0.002;                          /* condensateur de liaison */
        if (m->audio_len < AUDIO_CAP) m->audio[m->audio_len++] = (int16_t)((v - m->audio_dc) * 24000);
    }
}

int squale_step(squale_t *m)
{
    m->cpu.irq = m->gdp.irq != 0;          /* seul l'EF9365 est relié à /IRQ, avec le port d'extension */
    int n = m6809_step(&m->cpu);
    m->cycles += (uint64_t)n;
    ef_run(&m->gdp, (uint32_t)n * 2);
    fdc_run(&m->fdc, n);
    if (m->ack && (m->ack -= m->ack < (uint32_t)n ? m->ack : (uint32_t)n) == 0) pia_c1(&m->cart_pia, 1);
    tape(m, (uint32_t)n);
    if (m->wifi) wifi_run(m->wifi, (uint32_t)n);
    if (m->nano) nano_run(m->nano, (uint32_t)n);
    if (m->nano_poste) poste_tourne(m->nano_poste);
    if (m->nanofid) nanofid_run(m->nanofid, (uint32_t)n);
    sound(m, (uint32_t)n);
    m->frame_pos += (uint32_t)n;
    return n;
}

void squale_frame(squale_t *m)
{
    type_tick(m);
    while (m->frame_pos < FRAME_CYCLES) squale_step(m);
    m->frame_pos -= FRAME_CYCLES;
    m->frames++;
    if (m->printer) printer_frame(m->printer);
}

bool squale_screenshot(const squale_t *m, const char *path)
{
    FILE *f = fopen(path, "wb");
    if (!f) return false;
    fprintf(f, "P6\n256 256\n255\n");
    for (int i = 0; i < 65536; i++) fwrite(palette[m->gdp.seen[i] & 15], 1, 3, f);
    return !fclose(f);
}
