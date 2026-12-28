; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; JUMP adresse : saute à une adresse hexadécimale.
        INCLUDE "equ.inc"

        ORG $C100
SAUT    BRA DEPART
        FCB 1
DEPART  JSR GETHEX
        BCS .faux
        TSTB
        BEQ .faux
        JMP ,X
.faux   LDX #MFAUX
        JSR PSTRNG
        JMP WARMS
MFAUX   FCC "JUMP : ADRESSE HEXADECIMALE ATTENDUE",FIN
