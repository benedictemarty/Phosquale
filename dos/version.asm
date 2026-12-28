; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; VERSION fichier : montre l'octet de version d'une commande, le troisième du programme, après un BRA.
        INCLUDE "equ.inc"

        ORG $C100
VERS    BRA DEPART
        FCB 1
DEPART  LDX #FCBSYS
        JSR GETFIL
        BCS .err
        LDA #2
        JSR SETEXT
        LDA #1
        STA FFCT,X
        JSR FMS
        BNE .err
        LDA #$FF
        STA FCOMP,X
.bloc   JSR FMS
        BNE .fin
        CMPA #$16       ; lancement : deux octets à passer
        BNE .deux
        JSR FMS
        BNE .fin
        JSR FMS
        BNE .fin
        BRA .bloc
.deux   CMPA #$02
        BNE .bloc
        LDB #3          ; adresse et nombre
.p      JSR FMS
        BNE .fin
        DECB
        BNE .p
        CMPA #3
        BLO .sans
        JSR FMS
        BNE .fin
        CMPA #$20
        BNE .sans
        JSR FMS
        BNE .fin
        JSR FMS
        BNE .fin
        STA NB+1
        LDX #MVERS
        JSR PSTRNG
        LDX #NB
        CLRB
        JSR OUTDEC
        BRA .ferme
.fin    LDB FERR,X
        CMPB #8
        BNE .err
.sans   LDX #MSANS
        JSR PSTRNG
.ferme  LDX #FCBSYS
        LDA #4
        STA FFCT,X
        JSR FMS
        JMP WARMS
.err    LDX #FCBSYS
        JSR RPTERR
        JMP WARMS
NB      FDB 0
MVERS   FCC "VERSION ",FIN
MSANS   FCC "PAS D'OCTET DE VERSION",FIN
