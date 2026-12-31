; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; LINK fichier : la disquette démarrera avec ce système. Son premier secteur doit être un amorçage de SQLDOS.
        INCLUDE "equ.inc"

        ORG $C100
LINK    BRA DEPART
        FCB 1
ADR     FDB 0

DEPART  LDX #FCBSYS
        JSR GETFIL
        LBCS SYNTAXE
        JSR FINLIG
        LBNE SYNTAXE
        LDA #4
        JSR SETEXT
        LDA #1
        JSR APPELLE
        LBNE ECHEC
        LDD FDEB,X
        STD ADR
        BEQ .pas        ; fichier vide
        TST FCARTE,X
        BNE .pas
        LDA #$FF        ; un système commence par un bloc binaire
        STA FCOMP,X
        JSR FMS
        LBNE ECHEC
        CMPA #2
        BNE .pas
        LDA #4
        JSR APPELLE
        LDD #1
        STD FPS,X
        LDA #9
        JSR APPELLE
        LBNE ECHEC
        LDA FTAMP,X
        CMPA #$20
        BNE .etr
        LDD FTAMP+3,X
        CMPD #$5351     ; « SQ », octets 3 et 4
        BNE .etr
        LDD ADR
        STD FTAMP+5,X
        LDA #10
        JSR APPELLE
        LBNE ECHEC
        JSR ECRNOM
        LDX #MFAIT
        JSR DIRE
        JMP WARMS
.pas    LDX #MPAS
        BRA .dit
.etr    LDX #METR
.dit    JSR PSTRNG
        JMP ARRETE

MFAIT   FCC " DEMARRERA",FIN
MPAS    FCC "CE FICHIER N'EST PAS UN SYSTEME",FIN
METR    FCC "AMORCAGE ETRANGER A SQLDOS, LAISSE",FIN
        INCLUDE "commun.inc"
        INCLUDE "nomme.inc"
