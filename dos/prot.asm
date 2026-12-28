; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; PROT fichier,lettres : D contre l'effacement, W contre l'écriture, C absent du catalogue ; elles s'ajoutent. X lève tout ce qui précède.
        INCLUDE "equ.inc"

        ORG $C100
PROT    BRA DEPART
        FCB 1
METTRE  FCB 0
GARDER  FCB $FF

DEPART  LDX #FCBSYS
        JSR GETFIL
        LBCS SYNTAXE
        JSR FINLIG
        LBEQ SYNTAXE
.l      JSR NXTCH
        BCS .sep
        ANDA #$DF
        CMPA #'X
        BEQ .x
        LDB #$80
        CMPA #'W
        BEQ .met
        LSRB
        CMPA #'D
        BEQ .met
        LDB #$10
        CMPA #'C
        LBNE SYNTAXE
.met    ORB METTRE
        STB METTRE
        BRA .suite
.x      CLR GARDER
        CLR METTRE
.suite  JSR FINLIG
        BNE .l
        BRA .lu
.sep    CMPA #$20
        BEQ .suite
        CMPA #',
        LBNE SYNTAXE
        BRA .suite
.lu     LDX #FCBSYS
        LDA #1          ; trouve l'entrée
        JSR APPELLE
        LBNE ECHEC
        LDA #4
        JSR APPELLE
        LDA FPROT,X
        ANDA GARDER
        ORA METTRE
        STA FPROT,X
        LDA #8
        JSR APPELLE
        LBNE ECHEC
        JSR ECRNOM
        LDB FCBSYS+FPROT
        ANDB #$F0
        BEQ .rien
        LDX #MPROT
        JSR DIRE
        LDA #'W
        LSLB
        BSR .un
        LDA #'D
        LSLB
        BSR .un
        LSLB            ; lecture : sans lettre
        LDA #'C
        LSLB
        BSR .un
        JMP WARMS
.un     BCC .r
        JMP PUTCHR
.r      RTS
.rien   LDX #MRIEN
        JSR DIRE
        JMP WARMS

MPROT   FCC " PROTEGE : ",FIN
MRIEN   FCC " SANS PROTECTION",FIN
        INCLUDE "commun.inc"
        INCLUDE "nomme.inc"
