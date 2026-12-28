; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; APPEND fichier,fichier[,fichier...],résultat : met des fichiers bout à bout, textes ou binaires. Le résultat ne doit pas exister.
; Le remplissage de zéros entre deux fichiers est sauté à la lecture des textes comme au chargement des binaires. Extension par défaut TXT.
        INCLUDE "equ.inc"

        ORG $C100
APPEND  BRA DEPART
        FCB 1
DEBUT   FDB 0           ; début des noms dans la ligne
NOMBRE  FCB 0
RESTE   FCB 0

DEPART  LDD PTR
        STD DEBUT
.lire   JSR FINLIG
        BEQ .lus
        JSR UNNOM
        INC NOMBRE
        BRA .lire
.lus    LDA NOMBRE
        CMPA #3
        LBLO SYNTAXE
        JSR AUDEBUT     ; toutes les sources existent-elles ?
.voir   JSR UNNOM
        LDA #1
        JSR APPELLE
        LBNE .err
        LDA #4
        JSR APPELLE
        DEC RESTE
        BNE .voir
        LDX #FCB2       ; le dernier nom
        JSR UNNOM2
        LDA #2
        JSR APPELLE
        LBNE ECHEC
        LDA #$FF
        STA FCOMP,X
        BSR AUDEBUT
.source BSR UNNOM
        LDA #1
        JSR APPELLE
        BNE .rate
        LDA #$FF
        STA FCOMP,X
.b      LDX #FCBSYS
        JSR FMS
        BNE .bout
        LDX #FCB2
        JSR FMS
        BEQ .b
.rate   JSR RPTERR
        LDX #FCB2
        LDA #4
        JSR APPELLE
        LDA #12
        JSR APPELLE
        JSR ECRNOM
        LDX #MINC
        JSR DIRE
        JMP ARRETE
.bout   LDB FERR,X
        CMPB #8
        BNE .rate
        LDA #4
        JSR APPELLE
        DEC RESTE
        BNE .source
        LDX #FCB2
        LDA #4
        JSR APPELLE
        BNE .rate
        JSR ECRNOM
        LDX #MFAIT
        JSR DIRE
        JMP WARMS
.err    JSR ECRNOM
        JMP ECHEC

; Reprend la ligne au premier nom ; RESTE = nombre de sources
AUDEBUT LDD DEBUT
        STD PTR
        LDA NOMBRE
        DECA
        STA RESTE
        RTS

UNNOM   LDX #FCBSYS
UNNOM2  JSR GETFIL
        LBCS SYNTAXE
        LDA #1
        JMP SETEXT

MFAIT   FCC " ECRIT",FIN
MINC    FCC " INCOMPLET, EFFACE",FIN
        INCLUDE "commun.inc"
        INCLUDE "nomme.inc"
FCB2    RMB 320
