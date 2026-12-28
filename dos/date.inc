; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Date : lecture, contrôle, rangement. Partagé par le démarrage et la commande DATE.

; Trois nombres de la ligne, dans DNB ; C = 1 si l'un manque ou est faux
TROISNB LDX #DNB
.b      PSHS X
        JSR INDEC
        BCS .faux
        TSTB
        BEQ .faux
        TFR X,D
        TSTA
        BNE .faux
        PULS X
        STB ,X+
        CMPX #DNB+3
        BNE .b
        ANDCC #$FE
        RTS
.faux   PULS X
        ORCC #1
        RTS
DNB     FCB 0,0,0

; Contrôle jour A, mois B, année dans DNB+2 ; C = 1 si faux
JUSTE   TSTA
        BEQ .faux
        DECB
        CMPB #11
        BHI .faux
        LDX #DURMOIS
        CMPA B,X
        BHI .faux
        CMPB #1
        BNE .an
        CMPA #29
        BNE .an
        LDB DNB+2
        BITB #3
        BNE .faux
.an     LDB DNB+2
        CMPB #99
        BHI .faux
        ANDCC #$FE
        RTS
.faux   ORCC #1
        RTS
DURMOIS FCB 31,29,31,30,31,30,31,31,30,31,30,31

; Range jour A, mois B, année DNB+2, aussi chez le moniteur : drapeau non nul puis JJ/MM/AA
RANGE   STA DATJOUR
        STB DATMOIS
        LDA DNB+2
        STA DATAN
        SWI
        FCB MDATE
        LDD #1
        STD -2,X
        LDB DATJOUR
        BSR .deux
        LDA #'/
        STA ,X+
        LDB DATMOIS
        BSR .deux
        LDA #'/
        STA ,X+
        LDB DATAN
        BSR .deux
        LDA #FIN
        STA ,X
        RTS
.deux   LDA #'0-1
.d      INCA
        SUBB #10
        BHS .d
        ADDB #'0+10
        STD ,X++
        RTS
