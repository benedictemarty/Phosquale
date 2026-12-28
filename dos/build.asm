; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; BUILD fichier : écrit un fichier de texte, tapé ligne par ligne ; une ligne « # » le termine.
        INCLUDE "equ.inc"

        ORG $C100
BUILD   BRA DEPART
        FCB 1

DEPART  LDX #FCBSYS
        JSR GETFIL
        LBCS SYNTAXE
        JSR FINLIG
        LBNE SYNTAXE
        LDA #1
        JSR SETEXT
        LDA #2
        JSR APPELLE
        LBNE ECHEC
        LDX #LIGCMD     ; le reste de la ligne de commande servira après
        LDY #GARDE
        BSR LIGNE128
        LDD PTR
        STD GPTR
        LDA DERNSEP
        STA GSEP
.ligne  LDX #MEGAL
        JSR PSTRNG
        JSR INBUFF
        LDX #LIGCMD
        LDD ,X
        CMPD #$230D     ; « # » seul
        BEQ .fin
        TFR X,Y
.c      LDX #FCBSYS
        LDA ,Y
        JSR FMS
        BNE .err
        LDA ,Y+
        CMPA #CR
        BNE .c
        BRA .ligne
.fin    LDX #FCBSYS
        LDA #4
        JSR APPELLE
        LBNE ECHEC
        JSR ECRNOM
        LDX #MFAIT
        JSR DIRE
        LDX #GARDE
        LDY #LIGCMD
        BSR LIGNE128
        LDD GPTR
        STD PTR
        LDA GSEP
        STA DERNSEP
        JMP WARMS
.err    JMP ECHEC       ; le retour à chaud fermera ce qui est écrit

LIGNE128 LDB #128
.b      LDA ,X+
        STA ,Y+
        DECB
        BNE .b
        RTS

MEGAL   FCC "= ",FIN
MFAIT   FCC " ECRIT",FIN
        INCLUDE "commun.inc"
        INCLUDE "nomme.inc"
GPTR    RMB 2
GSEP    RMB 1
GARDE   RMB 128
