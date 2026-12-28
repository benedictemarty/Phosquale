; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; ASN [W=n][,S=n] : lecteurs de travail (W) et des commandes (S), 0 à 3, ou A pour tous.
        INCLUDE "equ.inc"

        ORG $C100
CHOISIR BRA DEPART
        FCB 1
TRAV    FCB 0           ; nouveaux réglages, posés seulement si toute la ligne est juste
SYST    FCB 0

DEPART  LDA LTRAV
        LDB LSYS
        STA TRAV
        STB SYST
.b      LDA [PTR]
        CMPA #CR
        BEQ .pose
        CMPA SEPAR
        BEQ .pose
        JSR NXTCH
        CMPA #$20
        BEQ .b
        CMPA #',
        BEQ .b
        LDY #TRAV
        ANDA #$DF
        CMPA #'W
        BEQ .egal
        LEAY 1,Y
        CMPA #'S
        BNE .faux
.egal   JSR NXTCH
        CMPA #'=
        BNE .faux
        JSR NXTCH
        LDB #$FF
        CMPA #'A
        BEQ .met
        CMPA #'a
        BEQ .met
        SUBA #'0
        CMPA #3
        BHI .faux
        TFR A,B
.met    STB ,Y
        LDA [PTR]       ; un seul caractère
        JSR CLASS
        BCS .b
.faux   LDX #MFAUX
        JSR PSTRNG
        JMP WARMS

.pose   LDA TRAV
        LDB SYST
        STA LTRAV
        STB LSYS
        LDX #MTRAV
        BSR .un
        LDA LSYS
        LDX #MSYST
        BSR .un
        JMP WARMS
.un     PSHS A
        JSR PSTRNG
        PULS A
        TSTA
        BMI .tous
        ADDA #'0
        JMP PUTCHR
.tous   LDX #MTOUS
.t      LDA ,X+
        CMPA #FIN
        BEQ .r
        JSR PUTCHR
        BRA .t
.r      RTS

MTRAV   FCC "LECTEUR DE TRAVAIL (W) : ",FIN
MSYST   FCC "LECTEUR DES COMMANDES (S) : ",FIN
MTOUS   FCC "TOUS",FIN
MFAUX   FCC "ASN : W=N OU S=N, N DE 0 A 3 OU A",FIN
