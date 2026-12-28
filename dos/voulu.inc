; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; C = 0 si l'entrée répond à un filtre, ou s'il n'y en a pas
VOULU   LDB NBFILT
        BEQ .oui
        LDY #FILTRES
.f      PSHS B,Y
        LDX #FCBSYS+FNOM
        LDB #8
        BSR .debut
        BNE .non
        LDX #FCBSYS+FEXT
        LDY 1,S
        LEAY 8,Y
        LDB #3
        BSR .debut
        BNE .non
        LEAS 3,S
.oui    ANDCC #$FE
        RTS
.non    PULS B,Y
        LEAY 11,Y
        DECB
        BNE .f
        ORCC #1
        RTS
.debut  LDA ,Y+         ; Z = 1 si X commence par Y
        BEQ .r
        CMPA ,X+
        BNE .r
        DECB
        BNE .debut
.r      RTS
