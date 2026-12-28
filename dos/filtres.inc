; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Lecture des filtres de noms, partagée par CAT et COPY ; voulu.inc les applique. Le programme fixe MAXFILT, réserve NBFILT (0)
; et FILTRES, 11*MAXFILT octets.

; Lit un filtre dont A est le premier caractère : début de nom (8) et d'extension (3), complétés par des zéros. C = 1 s'il est faux
FILTRE  LDB NBFILT
        CMPB #MAXFILT
        BHS .faux
        INC NBFILT
        PSHS A
        LDA #11
        MUL
        LDX #FILTRES
        ABX
        LDB #11
.z      CLR ,X+
        DECB
        BNE .z
        LEAX -11,X
        TFR X,Y
        PULS A
        LDB #8
        BSR MOTIF
        CMPA #'.
        BNE .sep
        LEAX 8,Y
        LDB #3
        JSR NXTCH
        BSR MOTIF
.sep    CMPA #',
        BEQ .bon
        CMPA #$20
        BEQ .bon
        CMPA #CR
        BEQ .bon
        CMPA SEPAR
        BEQ .bon
.faux   ORCC #1
        RTS
.bon    ANDCC #$FE
        RTS

; Copie vers X au plus B caractères de nom, en majuscules ; A = premier caractère, puis celui qui suit le mot
MOTIF   CMPA #'-
        BEQ .met
        CMPA #'_
        BEQ .met
        JSR CLASS
        BCS .r
        CMPA #'a
        BLO .met
        SUBA #$20
.met    TSTB
        BEQ .trop
        STA ,X+
        DECB
        JSR NXTCH
        BRA MOTIF
.trop   LDA #'?         ; trop long : refusé par l'appelant
.r      RTS
