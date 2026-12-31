; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Écriture des fichiers, suite : fin d'un fichier neuf, entrées du répertoire. À la suite de l'accès aux disques, faute de place dans D400-DDFF.

; Écrit le groupe en cours à sa place dans la carte, 84 par secteur
ECRGRP  LDX FDEB,U
        LDA FGRANG,U
        CMPA #84
        BLO .un
        SUBA #84
        LDX FCAR2,U
.un     PSHS X
        LDB #3
        MUL
        ADDB #4
        PSHS B
        LDD 1,S
        LDX #TEMP
        JSR LIRED
        BCS .r
        LDB ,S
        ABX
        LDD FGPS,U
        STD ,X
        LDA FGN,U
        STA 2,X
        LDD 1,S
        LDX #TEMP
        JSR ECRID
.r      LEAS 3,S
        RTS

; ---------- 4 : terminer un fichier neuf ----------

; La carte, puis le SIR, puis le dernier secteur, dont le lien nul couperait la chaîne libre tant que le SIR y mène encore, puis l'entrée
FINIR   JSR VIDESP
        PSHS CC,B       ; disquette pleine : garder ce qui est écrit, et le dire
        LDD FPS,U
        BEQ .rien
        LDA FCARTE,U
        BEQ .sir
        BSR ECRGRP
        BCS .err
.sir    JSR ECRISIR
        BCS .err
        LDD FPS,U
        STD FFIN,U
        CLRA
        CLRB
        STD FTAMP,U
        JSR ECRSEC
        BCS .err
        JSR JOINDRE
        BCS .err
        BSR MEMENT
        BCS .err
        PULS CC,B,PC
.rien   BSR MEMENT.efface       ; jamais écrit : son nom disparaît
        BCS .err
        PULS CC,B,PC
.err    LEAS 2,S
        RTS

; ---------- 8 : récrire l'entrée 4-27 à sa place FREP ----------

; MEMENT : seulement si l'entrée porte encore ce nom ; MEMENT.efface : de même, en la marquant effacée
MEMENT  CLRA
        BRA .m
.efface LDA #$80
.m      PSHS A
        BSR LITENT
        BCS .r
        PSHS X
        LEAY FNOM,U
        LDB #11
.c      LDA ,X+
        CMPA ,Y+
        BNE .autre
        DECB
        BNE .c
        PULS X
        BSR METENT
        PULS A
        ORA ,X
        STA ,X
        BRA ECRTEMP
.autre  LEAS 2,S
        LDB #10
        ORCC #1
.r      LEAS 1,S
        RTS

ECRENT  BSR LITENT
        BCS METENT.r
        BSR METENT
ECRTEMP LDD FREP,U
        LDX #TEMP
        JMP ECRID

; Copie l'entrée du FCB en X ; garde X
METENT  PSHS X
        LEAY FNOM,U
        LDB #24
.b      LDA ,Y+
        STA ,X+
        DECB
        BNE .b
        PULS X
.r      RTS

; Lit dans TEMP le secteur du répertoire désigné par FREP ; X = l'entrée
LITENT  LDD FREP,U
        LDX #TEMP
        JSR LIRED
        BCS .r
        LDX TEMP+2      ; un secteur du répertoire n'a pas de numéro
        BNE .faux
        LDB FREP+2,U
        SUBB #16
.m      BCS .faux
        BEQ .oui
        SUBB #24
        BRA .m
.oui    LDX #TEMP
        LDB FREP+2,U
        ABX
        ANDCC #$FE
        RTS
.faux   LDB #25
        ORCC #1
.r      RTS
