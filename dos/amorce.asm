; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Secteur d'amorçage : piste 0, secteur 1, chargé en $C100 par le moniteur. Il tient en un secteur ; le secteur 2 reste libre.
; Les octets 5 et 6 donnent le premier secteur du fichier du système ; disque.c les remplit.
        INCLUDE "equ.inc"
TAMPON  EQU $BE00       ; secteur en cours, dans la mémoire des programmes

        ORG $C100
        BRA DEPART
        FCB 1,0,0       ; version, réserve
PREMSEC FCB 0,0         ; octets 5 et 6 : piste, secteur

; Densité d'après le SIR, comme le système
DEPART  CLRA
        SWI
        FCB MCHOIX
        LDX #TAMPON
        LDD #3
        SWI
        FCB MSECT
        LBNE ECHOUE
        LDB TAMPON+39
        CMPB #11
        BLO .simple
        CMPB #20
        BEQ .simple
        CLRA
        CLRB
        SWI
        FCB MUNITE
        TFR X,D
        BITB #$08
        BNE .simple     ; déjà en double densité
        CLRA
        LDB #1
        SWI
        FCB MUNITE
.simple LDD PREMSEC
        STD TAMPON
        LDY #0          ; Y = numéro d'enregistrement
        LDU #TAMPON+256

BLOC    BSR OCT
        CMPA #$16
        BEQ .lance
        CMPA #$02
        BNE BLOC
        BSR MOT
        PSHS A,B
        BSR OCT
        TFR A,B
        PULS X
        TSTB
        BEQ BLOC
.d      PSHS B,X
        BSR OCT
        PULS B,X
        STA ,X+
        DECB
        BNE .d
        BRA BLOC
.lance  BSR MOT
        STD LANCEM
        BRA BLOC

MOT     BSR OCT
        PSHS A
        BSR OCT
        TFR A,B
        PULS A,PC

; Octet suivant dans A ; change B et X. À la fin du fichier, lance le système
OCT     CMPU #TAMPON+256
        BNE .la
        LDX #TAMPON
        LDD ,X
        BEQ .fin
        SWI
        FCB MSECT
        BNE ECHOUE
        LEAY 1,Y        ; le numéro arrête une chaîne qui boucle
        CMPY 2,X
        BNE ECHOUE
        LEAU 4,X
.la     LDA ,U+
        RTS
.fin    LDX LANCEM
        BEQ ECHOUE
        JMP ,X
LANCEM  FDB 0

ECHOUE  LDX #MESS
        SWI
        FCB MTEXTE
        SWI
        FCB MRETOUR
MESS    FCB CR,LF
        FCC "SYSTEME ILLISIBLE OU ABSENT",CR,LF,FIN
