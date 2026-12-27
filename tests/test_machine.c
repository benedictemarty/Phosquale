/* SPDX-License-Identifier: EUPL-1.2 */
#include "check.h"
#include "squale.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

static uint8_t in(squale_t *m, uint16_t a) { return m->cpu.rd(m, a); }
static void out(squale_t *m, uint16_t a, uint8_t v) { m->cpu.wr(m, a, v); }

int main(void)
{
    squale_t *m = calloc(1, sizeof *m);
    if (!m) return 1;
    squale_init(m);
    CHECK_EQ(m->cpu.pc, 0xF100);
    out(m, 0xEFFF, 0x5A); CHECK_EQ(in(m, 0xEFFF), 0x5A);
    out(m, 0xF100, 0x00); CHECK_EQ(in(m, 0xF100), 0x1A);
    /* banque de ROM : bit 7 de REG1, seulement avec 8 Kio */
    m->rom[0x1200] = 0x77; m->rom[0x200] = 0x33; out(m, 0xF010, 0x80); CHECK_EQ(in(m, 0xF200), 0x33);
    m->rom_banked = true; CHECK_EQ(in(m, 0xF200), 0x77); out(m, 0xF010, 0); CHECK_EQ(in(m, 0xF200), 0x33); m->rom_banked = false;
    /* clavier : une colonne à 0 par PA fait descendre la ligne PB */
    out(m, 0xF045, 0); out(m, 0xF044, 0xFF); out(m, 0xF045, 4); out(m, 0xF047, 0); out(m, 0xF046, 0); out(m, 0xF047, 4);
    int r, b; bool s;
    CHECK(key_lookup('a', &r, &b, &s)); CHECK_EQ(r, 1); CHECK_EQ(b, 1); CHECK(!s);
    key_set(m, r, b, true);
    out(m, 0xF044, 0xFD); CHECK_EQ(in(m, 0xF046), 0xFD); out(m, 0xF044, 0xFB); CHECK_EQ(in(m, 0xF046), 0xFF);
    key_set(m, r, b, false); out(m, 0xF044, 0xFD); CHECK_EQ(in(m, 0xF046), 0xFF);
    CHECK(key_lookup('?', &r, &b, &s)); CHECK_EQ(r, 7); CHECK_EQ(b, 6); CHECK(s);
    CHECK(key_lookup('\n', &r, &b, &s)); CHECK_EQ(r, 2); CHECK_EQ(b, 7);
    CHECK(!key_lookup('~', &r, &b, &s));
    /* manettes et touches Shift, Ctrl, Lock par l'AY, actives à 0 */
    m->joy[0] = JOY_UP | JOY_FIRE; m->joy[1] = JOY_LEFT; m->mods = K_SHIFT; squale_inputs(m);
    out(m, 0xF060, 7); out(m, 0xF061, 0x3F); out(m, 0xF060, 14); CHECK_EQ(in(m, 0xF060), 0x77);
    out(m, 0xF060, 15); CHECK_EQ(in(m, 0xF060), 0xDD);
    /* cartouche : une lecture de $F048 avance d'un octet ; CB2 du PIA du clavier remet à zéro */
    uint8_t *d = malloc(256);
    if (!d) return 1;
    for (int i = 0; i < 256; i++) d[i] = (uint8_t)(i ^ 0xA5);
    m->cart = d; m->cart_size = 256;
    squale_reset(m);
    out(m, 0xF049, 0x2C); out(m, 0xF047, 0x3C); CHECK_EQ(in(m, 0xF048), 0xA5); CHECK_EQ(in(m, 0xF048), 0xA5);
    out(m, 0xF047, 0x34); CHECK_EQ(in(m, 0xF048), 0xA5); CHECK_EQ(in(m, 0xF048), 0xA4); CHECK_EQ(squale_peek(m, 0xF048), 0xA7); CHECK_EQ(in(m, 0xF048), 0xA7);
    out(m, 0xF047, 0x3C); out(m, 0xF047, 0x34); CHECK_EQ(in(m, 0xF048), 0xA5);
    /* amorçage : les 256 octets sont copiés en $C100, puis exécutés. BRA * au début */
    d[0] = 0x20; d[1] = 0xFE;
    squale_reset(m);
    for (int i = 0; i < 10; i++) squale_frame(m);
    CHECK_EQ(m->cpu.pc, 0xC100); CHECK(!memcmp(m->ram + 0xC100, d, 256));
    /* durée d'une image, son */
    uint64_t t = m->cycles;
    m->audio_len = 0;
    for (int i = 0; i < 100; i++) { squale_frame(m); if (i < 99) m->audio_len = 0; }
    CHECK(llabs((long long)(m->cycles - t) - 100LL * FRAME_CYCLES) < 20);
    CHECK(m->audio_len >= 879 && m->audio_len <= 882);
    out(m, 0xF060, 0); out(m, 0xF061, 0xFA); out(m, 0xF060, 7); out(m, 0xF061, 0x3E); out(m, 0xF060, 8); out(m, 0xF061, 15);
    int edges = 0;
    for (int i = 0; i < 50; i++) {
        m->audio_len = 0;
        squale_frame(m);
        for (uint32_t k = 1; i >= 25 && k < m->audio_len; k++) edges += m->audio[k - 1] < 0 && m->audio[k] >= 0;
    }
    CHECK(edges >= 210 && edges <= 220);                  /* 1,75 MHz / (16 x 250) = 437,5 Hz, sur 25 images */
    /* message sans cartouche */
    free(m->cart); m->cart = NULL;
    squale_reset(m);
    for (int i = 0; i < 20; i++) squale_frame(m);
    int lit = 0;
    for (int i = 0; i < 65536; i++) lit += m->gdp.vram[i] == 0;
    CHECK(lit > 200); CHECK_EQ(m->cpu.illegal, 0);
    squale_free(m);
    free(m);
    return done("machine");
}
