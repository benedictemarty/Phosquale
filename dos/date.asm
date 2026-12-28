; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; DATE [mois,jour,année] : montre ou change la date.
        INCLUDE "equ.inc"

        ORG $C100
DATER   BRA DEPART
        FCB 1
DEPART  LDA [PTR]
        CMPA #CR
        BEQ MONTRER
        CMPA SEPAR
        BEQ MONTRER
        JSR TROISNB
        BCS .faux
        LDA DNB+1       ; jour
        LDB DNB         ; mois
        JSR JUSTE
        BCS .faux
        LDA DNB+1
        LDB DNB
        JSR RANGE
        BRA MONTRER
.faux   LDX #MFAUX
        JSR PSTRNG
        JMP WARMS

MONTRER LDX #MSANS
        LDB DATMOIS
        BEQ .dire
        CMPB #12
        BHI .dire
        LDX #MVIDE
        JSR PSTRNG
        CLR DNB
        LDB DATJOUR
        STB DNB+1
        CLRB
        LDX #DNB
        JSR OUTDEC
        LDA #$20
        JSR PUTCHR
        LDX #NOMMOIS
        LDB DATMOIS
.m      DECB            ; cherche le nom du mois
        BEQ .nom
.s      LDA ,X+
        CMPA #FIN
        BNE .s
        BRA .m
.nom    LDA ,X+
        CMPA #FIN
        BEQ .an
        JSR PUTCHR
        BRA .nom
.an     LDA #$20
        JSR PUTCHR
        LDB DATAN
        LDA #'0-1
.d      INCA
        SUBB #10
        BHS .d
        PSHS B
        JSR PUTCHR
        PULS A
        ADDA #'0+10
        JSR PUTCHR
        JMP WARMS
.dire   JSR PSTRNG
        JMP WARMS

MFAUX   FCC "DATE : MOIS,JOUR,ANNEE",FIN
MSANS   FCC "DATE INCONNUE",FIN
MVIDE   FCB FIN
NOMMOIS FCC "JANVIER",FIN,"FEVRIER",FIN,"MARS",FIN,"AVRIL",FIN
        FCC "MAI",FIN,"JUIN",FIN,"JUILLET",FIN,"AOUT",FIN
        FCC "SEPTEMBRE",FIN,"OCTOBRE",FIN,"NOVEMBRE",FIN,"DECEMBRE",FIN
        INCLUDE "date.inc"
