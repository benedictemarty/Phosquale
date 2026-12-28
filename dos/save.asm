; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; SAVE fichier,début,fin[,lancement] : range la mémoire dans un fichier binaire. Adresses en hexadécimal, fin comprise.
        INCLUDE "equ.inc"

        ORG $C100
SAVE    BRA DEPART
        FCB 1
DEBUT   FDB 0
DERN    FDB 0
LANCEM  FDB 0
AVEC    FCB 0           ; non nul : lancement donné

DEPART  LDX #FCBSYS
        JSR GETFIL
        LBCS SYNTAXE
        CLRA
        JSR SETEXT
        JSR ADRESSE
        STX DEBUT
        JSR ADRESSE
        STX DERN
        CMPX DEBUT
        LBLO SYNTAXE
        JSR FINLIG
        BEQ .lu
        JSR ADRESSE
        STX LANCEM
        INC AVEC
        JSR FINLIG
        LBNE SYNTAXE
.lu     LDX DEBUT
        CMPX #$C6FF
        BHI .ouvre
        LDX DERN
        CMPX #$C100
        BLO .ouvre
        LDX #MZONE
        JSR PSTRNG
        JMP ARRETE

.ouvre  LDX #FCBSYS
        JSR OUVNEUF
        BEQ .bloc
        TSTB
        LBNE ECHEC
        JMP ARRETE
.bloc   LDD DERN        ; octets restants, moins un
        SUBD DEBUT
        CMPD #249
        BLO .petit
        LDB #249
.petit  INCB
        PSHS B
        LDA #2
        BSR ECRIS
        LDA DEBUT
        BSR ECRIS
        LDA DEBUT+1
        BSR ECRIS
        LDA ,S
        BSR ECRIS
        LDY DEBUT
.d      LDA ,Y+
        BSR ECRIS
        DEC ,S
        BNE .d
        LEAS 1,S
        STY DEBUT
        LEAY -1,Y
        CMPY DERN
        BNE .bloc
        TST AVEC
        BEQ .ferme
        LDA #$16
        BSR ECRIS
        LDA LANCEM
        BSR ECRIS
        LDA LANCEM+1
        BSR ECRIS
.ferme  JSR FERNEUF
        BNE RATE
        JSR NOMFINAL
        LDX #MFAIT
        JSR DIRE
        JMP WARMS

ADRESSE JSR GETHEX
        BCS .faux
        TSTB
        BEQ .faux
        CMPB #4
        BHI .faux
        RTS
.faux   JMP SYNTAXE

ECRIS   LDX #FCBSYS
        JSR FMS
        BNE RATE
        RTS
RATE    JSR LAISSE
        JMP ECHEC

NOMFINAL LDX #FCBSYS
        JMP ECRNOM

MZONE   FCC "C100 A C6FF : PLACE DE SAVE LUI-MEME",FIN
MFAIT   FCC " ENREGISTRE",FIN
        INCLUDE "commun.inc"
        INCLUDE "nomme.inc"
        INCLUDE "remplace.inc"
