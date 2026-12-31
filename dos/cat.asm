; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; CAT [lecteurs][,débuts de nom ou .extension] : catalogue, deux fichiers par ligne de 39 caractères.
        INCLUDE "equ.inc"

MAXFILT EQU 8

        ORG $C100
CAT     BRA DEPART
        FCB 1

NBLECT  FCB 0
NBFILT  FCB 0
NBFICH  FDB 0
LIBRES  FDB 0
DROITE  FCB 0           ; non nul : la colonne de droite est à remplir

DEPART  LDX PTR
        LDA ,X
        CMPA #CR
        LBEQ .lus
        CMPA SEPAR
        LBEQ .lus
        ANDA #$DF
        CMPA #'N
        BNE .suite
        LDA 1,X
        CMPA #':
        BNE .suite
        LDD #$3320      ; « N: » est le lecteur 3
        STD ,X
.suite  JSR NXTCH
        CMPA #',
        BEQ DEPART
        CMPA #$20
        BEQ DEPART
        CMPA #'0
        BLO .filtre
        CMPA #'9
        BHI .filtre
        CMPA #'3
        BHI .faux
        SUBA #'0
        LDB NBLECT
        CMPB #4
        BHS .faux
        LDX #LECT
        STA B,X
        INC NBLECT
        JSR NXTCH       ; un chiffre seul
        BCS DEPART
.faux   LDX #MFAUX
        JSR PSTRNG
        JMP WARMS

.filtre JSR FILTRE
        BCS .faux
        BRA DEPART

.lus    LDA NBLECT
        BNE .un
        LDA LTRAV       ; aucun lecteur donné : celui de travail
        BMI .tous
        STA LECT
        INC NBLECT
        BRA .un
.tous   LDD #$0001
        STD LECT
        LDA #2
        STA NBLECT
.un     LDU #LECT
.l      LDA ,U+
        BSR UNLECT
        DEC NBLECT
        BNE .l
        JMP WARMS

; Catalogue du lecteur A
UNLECT  LDX #FCBSYS
        STA FLECT,X
        LDA #16
        STA FFCT,X
        JSR FMS
        LBNE ERRLECT
        LDD FTAMP+33,X
        STD LIBRES
        LDX #MLECT
        JSR PSTRNG
        LDA FCBSYS+FLECT
        ADDA #'0
        JSR PUTCHR
        LDA #$20
        JSR PUTCHR
        LDX #FCBSYS+FTAMP+16
        LDB #11
.v      LDA ,X+
        CMPA #$20
        BLO .num
        JSR PUTCHR
        DECB
        BNE .v
.num    LDX #MNUM
        BSR DIRE
        LDX #FCBSYS+FTAMP+27
        CLRB
        JSR OUTDEC
        JSR PCRLF
        CLRA
        CLRB
        STD NBFICH
        STA DROITE
        LDX #FCBSYS
        LDA #6
        STA FFCT,X
        JSR FMS
        LBNE ERRLECT
.e      LDX #FCBSYS
        LDA #7
        STA FFCT,X
        JSR FMS
        BNE .fin
        LDA FNOM,X
        BEQ .total      ; jamais servie : les suivantes non plus
        BMI .e
        LDA FPROT,X
        BITA #$10       ; caché au catalogue
        BNE .e
        JSR VOULU
        BCS .e
        BSR FICHE
        BRA .e
.fin    LDA FERR,X
        CMPA #8
        BEQ .total
        JSR RPTERR
.total  JSR PCRLF
        LDX #NBFICH
        CLRB
        JSR OUTDEC
        LDX #MFICH
        BSR DIRE
        LDX #LIBRES
        CLRB
        JSR OUTDEC
        LDX #MLIBRES

; Affiche le message X à la suite
DIRE    LDA ,X+
        CMPA #FIN
        BEQ .r
        JSR PUTCHR
        BRA DIRE
.r      RTS

ERRLECT LDX #FCBSYS
        JMP RPTERR

; Une entrée, sur 19 caractères : nom, taille, protections
FICHE   LDX NBFICH
        LEAX 1,X
        STX NBFICH
        COM DROITE
        BEQ .meme
        JSR PCRLF
        BRA .nom
.meme   LDA #$20
        JSR PUTCHR
.nom    LDX #FCBSYS+FNOM
        LDB #8
        CLR LONG
        BSR CHAMP
        LDA FCBSYS+FEXT
        BEQ .blanc
        LDA #'.
        BSR SORT
        LDX #FCBSYS+FEXT
        LDB #3
        BSR CHAMP
.blanc  LDA LONG
        CMPA #12
        BHS .taille
        LDA #$20
        BSR SORT
        BRA .blanc
.taille LDD FCBSYS+FTAIL
        BSR QUATRE
        LDA #$20
        BSR SORT
        LDA #'W
        LDB FCBSYS+FPROT
        BMI .w
        LDA #$20
.w      BSR SORT
        LDA #'D
        BITB #$40
        BNE SORT
        LDA #$20
SORT    INC LONG
        JMP PUTCHR
CHAMP   LDA ,X+
        BEQ .r
        BSR SORT
        DECB
        BNE CHAMP
.r      RTS

; Nombre D sur quatre colonnes ; au-delà de 9999, pas de disquette aussi grande
QUATRE  LDX #MILLE
        CLR VUS
.c      CLR ,-S
.s      SUBD ,X
        BLO .reste
        INC ,S
        BRA .s
.reste  ADDD ,X++
        PSHS A,B
        LDA 2,S
        BNE .chif
        CMPX #MILLE+8
        BEQ .chif
        TST VUS
        BNE .chif
        LDA #$20
        BRA .aff
.chif   INC VUS
        ADDA #'0
.aff    BSR SORT
        PULS A,B
        LEAS 1,S
        CMPX #MILLE+8
        BNE .c
        RTS
MILLE   FDB 1000,100,10,1

        INCLUDE "filtres.inc"
        INCLUDE "voulu.inc"

MFAUX   FCC "CAT : PARAMETRE INCORRECT",FIN
MLECT   FCC "LECTEUR ",FIN
MNUM    FCC "  NUMERO ",FIN
MFICH   FCC " FICHIER(S), ",FIN
MLIBRES FCC " SECTEUR(S) LIBRE(S)",FIN
LONG    RMB 1
VUS     RMB 1
LECT    RMB 4
FILTRES RMB 11*MAXFILT
