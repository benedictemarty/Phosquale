; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; DELETE fichier[,fichier...] : efface, après une question par fichier. L'extension est obligatoire.
        INCLUDE "equ.inc"

        ORG $C100
DELETE  BRA DEPART
        FCB 1
PREMIER FDB 0           ; début des noms dans la ligne
RATES   FCB 0

DEPART  JSR FINLIG
        LBEQ SYNTAXE
        LDD PTR
        STD PREMIER
.lire   BSR UNNOM       ; toute la ligne est contrôlée avant de commencer
        JSR FINLIG
        BNE .lire
        LDD PREMIER
        STD PTR
.un     BSR UNNOM
        LDA #1          ; existe-t-il, et où ?
        JSR APPELLE
        BNE .rate
        LDA #4
        JSR APPELLE
        LDB #12
        LDA FPROT,X
        ANDA #$C0
        BNE .prot
        LDY #QEFF
        JSR DEMANDE
        BNE .garde
        LDA #12
        JSR APPELLE
        BNE .rate
        LDX #MFAIT
        BRA .dit
.garde  LDX #MGARDE
.dit    JSR DIRE
.suite  JSR FINLIG
        BNE .un
        TST RATES
        LBNE ARRETE
        JMP WARMS
.prot   STB FERR,X
.rate   JSR ECRNOM
        JSR RPTERR
        INC RATES
        BRA .suite

UNNOM   LDX #FCBSYS
        JSR GETFIL
        LBCS SYNTAXE
        TST FEXT,X
        LBEQ SYNTAXE
        RTS

QEFF    FCC " : EFFACER (O/N) ? ",FIN
MFAIT   FCC " EFFACE",FIN
MGARDE  FCC " GARDE",FIN
        INCLUDE "commun.inc"
        INCLUDE "nomme.inc"
