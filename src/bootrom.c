/* SPDX-License-Identifier: EUPL-1.2 */
/* ROM d'amorçage maison, utilisée sans le moniteur d'origine : prépare l'écran, copie les 256 premiers octets de la
 * cartouche en $C100 et y saute, comme l'attendent les chargeurs de cartouche. Ce n'est pas le moniteur du Squale. */
#include "squale.h"
#include <string.h>

void bootrom_build(uint8_t rom[0x1000])
{
    static const uint8_t code[] = {
        0x1A, 0x50,                        /* F100  ORCC #$50 */
        0x10, 0xCE, 0xEF, 0x00,            /* F102  LDS #$EF00 */
        0x7F, 0xF0, 0x49,                  /* F106  CLR $F049     U72, direction du port A */
        0x7F, 0xF0, 0x48,                  /* F109  CLR $F048     en entrée */
        0x86, 0x2C, 0xB7, 0xF0, 0x49,      /* F10C  LDA #$2C STA $F049  CA2 : une impulsion par lecture */
        0x86, 0x3C, 0xB7, 0xF0, 0x47,      /* F111  LDA #$3C STA $F047  CB2 haut : compteurs à zéro */
        0x86, 0x34, 0xB7, 0xF0, 0x47,      /* F116  LDA #$34 STA $F047  CB2 bas */
        0x86, 0x07, 0xB7, 0xF0, 0x00,      /* F11B  LDA #7 STA $F000    efface l'écran */
        0x8D, 0x41,                        /* F120  BSR attente */
        0x86, 0x03, 0xB7, 0xF0, 0x01,      /* F122  LDA #3 STA $F001    plume baissée */
        0x8E, 0xC1, 0x00,                  /* F127  LDX #$C100 */
        0xB6, 0xF0, 0x48,                  /* F12A  LDA $F048 */
        0xA7, 0x80,                        /* F12D  STA ,X+ */
        0x8C, 0xC2, 0x00,                  /* F12F  CMPX #$C200 */
        0x26, 0xF6,                        /* F132  BNE $F12A */
        0xB6, 0xC1, 0x00,                  /* F134  LDA $C100 */
        0x81, 0xFF,                        /* F137  CMPA #$FF     $FF : pas de cartouche */
        0x27, 0x03,                        /* F139  BEQ $F13E */
        0x7E, 0xC1, 0x00,                  /* F13B  JMP $C100 */
        0x7F, 0xF0, 0x10,                  /* F13E  CLR $F010     blanc */
        0x86, 0x11, 0xB7, 0xF0, 0x03,      /* F141  LDA #$11 STA $F003 */
        0xCC, 0x08, 0x80,                  /* F146  LDD #$0880 */
        0xB7, 0xF0, 0x09,                  /* F149  STA $F009     X */
        0xF7, 0xF0, 0x0B,                  /* F14C  STB $F00B     Y */
        0x8E, 0xF1, 0x80,                  /* F14F  LDX #$F180 */
        0xA6, 0x80,                        /* F152  LDA ,X+ */
        0x27, 0xFE,                        /* F154  BEQ *         fin */
        0xB7, 0xF0, 0x00,                  /* F156  STA $F000 */
        0x8D, 0x08,                        /* F159  BSR attente */
        0x20, 0xF5,                        /* F15B  BRA $F152 */
    };
    static const uint8_t wait[] = {0xF6, 0xF0, 0x00, 0xC5, 0x04, 0x27, 0xF9, 0x39};       /* LDB $F000 BITB #4 BEQ RTS */
    static const char text[] = "PHOSQUALE : NI MONITEUR NI CARTOUCHE";
    /* vecteurs : JMP [adresse] en RAM, aux places données par squale_hw.h du dépôt Apollo_7_Squale */
    static const struct { uint16_t vec, ram; } v[] = {{0xFFF6, 0xEFF8}, {0xFFF8, 0xEFFA}, {0xFFFC, 0xEFFE}};
    memset(rom, 0xFF, 0x1000);
    memcpy(rom + 0x100, code, sizeof code);
    memcpy(rom + 0x163, wait, sizeof wait);
    memcpy(rom + 0x180, text, sizeof text);
    for (int i = 0; i < 3; i++) {
        uint8_t *p = rom + 0x1C0 + 4 * i;
        p[0] = 0x6E; p[1] = 0x9F; p[2] = (uint8_t)(v[i].ram >> 8); p[3] = (uint8_t)v[i].ram;
        rom[v[i].vec & 0xFFF] = 0xF1;
        rom[(v[i].vec & 0xFFF) + 1] = (uint8_t)(0xC0 + 4 * i);
    }
    rom[0xFFE] = 0xF1;
    rom[0xFFF] = 0x00;
}
