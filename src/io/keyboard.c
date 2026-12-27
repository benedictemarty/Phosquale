/* SPDX-License-Identifier: EUPL-1.2 */
/* Clavier : matrice relevée dans le pilote squale de MAME, câblage d'après le schéma. */
#include "squale.h"
#include <string.h>

/* rangée = bit de PB, place = bit de PA ; '\0' : rien. Seconde table : avec Shift. */
static const char plain[8][9] = {
    "  etyip ", " azruo ;", " \03335690\r", " 12478:-", "  xv ,. ", "  sfhkl ", "  qdgjm ", "  wcbn/ "};
static const char shifted[8][9] = {
    "  ETYIP ", " AZRUO +", "  #%&) \r", " !\"$'(*=", "  XV <> ", "  SFHKL ", "  QDGJM ", "  WCBN? "};

bool key_lookup(char c, int *row, int *bit, bool *shift)
{
    *shift = false;
    if (c == '\n') c = '\r';
    if (c == ' ') { *row = 4; *bit = 4; return true; }
    if (c == '\b' || c == 127) { *row = 1; *bit = 6; return true; }
    for (int s = 0; s < 2; s++)
        for (*row = 0; *row < 8; ++*row)
            for (*bit = 1; *bit < 8; ++*bit)
                if (c != ' ' && (s ? shifted : plain)[*row][*bit] == c) { *shift = s; return true; }
    return false;
}

void squale_inputs(squale_t *m)
{
    uint8_t lines = pia_pins(&m->kbd.p[0]), in = 0xFF;
    for (int i = 0; i < 8; i++)
        if (m->key[i] & ~lines) in &= (uint8_t)~(1 << i);
    m->kbd.p[1].in = in;
    m->ay.in[0] = (uint8_t)~((m->joy[0] & 0x8F) | (m->gdp.pen ? 0x20 : 0));           /* contacts à la masse : actifs à 0 */
    m->ay.in[1] = (uint8_t)~((m->joy[1] & 0x8F) | (m->mods & 0x70));
}

void squale_pen(squale_t *m, int x, int y)
{
    m->gdp.pen = x >= 0 && x < 256 && y >= 0 && y < 256 ? 1u + (uint32_t)(y << 8 | x) : 0;
    squale_inputs(m);
}

void key_set(squale_t *m, int row, int bit, bool down)
{
    if (down) m->key[row] |= (uint8_t)(1 << bit);
    else m->key[row] &= (uint8_t)~(1 << bit);
    squale_inputs(m);
}

bool squale_type(squale_t *m, const char *text)
{
    int r, b;
    bool s;
    if (strlen(text) >= TYPE_CAP) return false;
    for (const char *p = text; *p; p++) if (!key_lookup(*p, &r, &b, &s)) return false;
    strcpy(m->type, text);
    m->type_pos = 0;
    m->type_down = 0;
    m->type_unlock = 2;
    return true;
}

/* Une fois par image : touche tenue 4 images, puis relâchée 4 images. Le moniteur démarre verrouillé, les chiffres
 * donnant des symboles : un appui sur Shift déverrouille. */
void type_tick(squale_t *m)
{
    int r, b;
    bool s;
    if (m->type_wait) { m->type_wait--; return; }
    if (!m->type[m->type_pos]) return;
    if (m->type_unlock) {
        m->mods = --m->type_unlock ? m->mods | K_SHIFT : m->mods & (uint8_t)~K_SHIFT;
        squale_inputs(m);
        m->type_wait = 3;
        return;
    }
    if (!key_lookup(m->type[m->type_pos], &r, &b, &s)) { m->type_pos++; return; }
    m->type_down = !m->type_down;
    if (s) m->mods = m->type_down ? m->mods | K_SHIFT : m->mods & (uint8_t)~K_SHIFT;
    key_set(m, r, b, m->type_down);
    if (!m->type_down) m->type_pos++;
    m->type_wait = 3;
}
