; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; LIST fichier[,première[-dernière]][,+N] : montre un fichier texte.
        INCLUDE "equ.inc"

        ORG $C100
LISTE   BRA DEPART
        FCB 1

NUMERO  FDB 0           ; ligne en cours
PREM    FDB 1
DER     FDB $FFFF
NUMS    FCB 0           ; non nul : numéroter

DEPART  LDX #FCBSYS
        JSR GETFIL
        LBCS ERREURF
        LDA #1
        JSR SETEXT
.opt    LDA [PTR]
        CMPA #CR
        BEQ .ouvre
        CMPA SEPAR
        BEQ .ouvre
        CMPA #'+
        BNE .lignes
        JSR NXTCH
        JSR NXTCH
        ANDA #$DF
        CMPA #'N
        BNE .faux
        STA NUMS
        JSR NXTCH
        CMPA #',
        BEQ .opt
        CMPA #$20
        BEQ .opt
        CMPA #CR
        BEQ .ouvre
        CMPA SEPAR
        BEQ .ouvre
        BRA .faux
.lignes JSR INDEC
        BCS .faux
        TSTB
        BEQ .tiret      ; -20 : jusqu'à la ligne 20
        STX PREM
.tiret  LDA CAR
        CMPA #'-
        BNE .suite
        JSR INDEC
        BCS .faux
        TSTB
        BEQ .suite      ; 10- : jusqu'à la fin
        STX DER
.suite  LDA CAR
        CMPA #$20
        BEQ .opt
        CMPA #',
        BEQ .opt
        CMPA #CR
        BEQ .ouvre
        CMPA SEPAR
        BEQ .ouvre
.faux   LDX #MFAUX
        JSR PSTRNG
        JMP WARMS

.ouvre  LDX #FCBSYS
        LDA #1
        STA FFCT,X
        JSR FMS
        BNE ERREURF

LIGNES  LDX NUMERO
        LEAX 1,X
        STX NUMERO
        CMPX DER
        BHI .fini
        LDX #FCBSYS
        JSR FMS         ; premier caractère avant d'aller à la ligne : la fin du fichier n'en ajoute pas une
        BNE .err
        PSHS A
        BSR VISIBLE
        BCS .deb
        JSR PCRLF
        TST NUMS
        BEQ .deb
        LDX #NUMERO
        LDB #1
        JSR OUTDEC
        LDA #$20
        JSR PUTCHR
.deb    PULS A
.car    CMPA #CR
        BEQ LIGNES
        CMPA #$20       ; un caractère de commande dérangerait l'écran
        BLO .suiv
        BSR VISIBLE
        BCS .suiv
        JSR PUTCHR
.suiv   LDX #FCBSYS
        JSR FMS
        BEQ .car
.err    LDB FERR,X
        CMPB #8
        BNE ERREURF
.fini   LDX #FCBSYS
        LDA #4
        STA FFCT,X
        JSR FMS
        JMP WARMS

ERREURF LDX #FCBSYS
        JSR RPTERR
        JMP WARMS

; C = 0 si la ligne en cours est à montrer ; garde A
VISIBLE LDX NUMERO
        CMPX PREM
        RTS

MFAUX   FCC "LIST : PARAMETRE INCORRECT",FIN
