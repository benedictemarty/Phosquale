; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; TTYSET [XX=valeur...] : réglages du clavier et de l'écran, CC00 à CC0A. Sans paramètre, les montre.
        INCLUDE "equ.inc"

        ORG $C100
TTYSET  BRA DEPART
        FCB 1
NOMRE   FDB 0           ; nom lu
NB      FDB 0

DEPART  LDX #EFFAR      ; les valeurs sont préparées à part : une faute ne change rien
        LDY #VALEURS
        JSR ONZE
        JSR FINLIG
        LBEQ .montre
.l      JSR NXTCH
        CMPA #$20
        LBEQ .suite
        CMPA #',
        LBEQ .suite
        ANDA #$DF
        STA NOMRE
        JSR NXTCH
        ANDA #$DF
        STA NOMRE+1
        JSR NXTCH
        CMPA #'=
        LBNE SYNTAXE
        LDX #NOMS
        CLRB
.c      LDY ,X++
        CMPY NOMRE
        BEQ .trouve
        INCB
        CMPB #11
        BNE .c
        JMP SYNTAXE
.trouve LDY #VALEURS
        LEAY B,Y
        CMPB #9
        BEQ .pause
        CMPB #3         ; DP et WD en décimal
        BEQ .dec
        CMPB #4
        BEQ .dec
        JSR GETHEX
        BRA .val
.dec    JSR INDEC
.val    LBCS SYNTAXE
        TSTB
        LBEQ SYNTAXE
        CMPB #3
        LBHI SYNTAXE
        TFR X,D
        TSTA
        LBNE SYNTAXE
        STB ,Y
        BRA .suite
.pause  JSR NXTCH
        ANDA #$DF
        CLRB            ; Y : attendre à chaque page
        CMPA #'Y
        BEQ .p
        LDB #$FF
        CMPA #'N
        LBNE SYNTAXE
.p      STB ,Y
        JSR NXTCH       ; ce qui suit doit séparer
        CMPA #$20
        BEQ .suite
        CMPA #',
        BEQ .suite
        CMPA #CR
        BEQ .suite
        CMPA SEPAR
        LBNE SYNTAXE
.suite  JSR FINLIG
        LBNE .l
        LDX #VALEURS
        LDY #EFFAR
        BSR ONZE
.montre JSR PCRLF
        LDY #NOMS
        LDU #VALEURS
        CLR ,-S
.m      LDA ,Y+
        JSR PUTCHR
        LDA ,Y+
        JSR PUTCHR
        LDA #'=
        JSR PUTCHR
        LDA ,S
        CMPA #9
        BEQ .mp
        CMPA #3
        BEQ .md
        CMPA #4
        BEQ .md
        TFR U,X
        JSR OUTHEX
        BRA .ms
.md     LDB ,U
        CLRA
        STD NB
        LDX #NB
        CLRB
        JSR OUTDEC
        BRA .ms
.mp     LDA #'Y
        TST ,U
        BEQ .mc
        LDA #'N
.mc     JSR PUTCHR
.ms     LEAU 1,U
        LDA #$20
        JSR PUTCHR
        INC ,S
        LDA ,S
        CMPA #11
        BEQ .fin
        CMPA #6
        BNE .m
        JSR PCRLF
        BRA .m
.fin    LEAS 1,S
        JMP WARMS

ONZE    LDB #11
.b      LDA ,X+
        STA ,Y+
        DECB
        BNE .b
        RTS

NOMS    FCC "BSDLELDPWDNLTBBEEJPSES"
        INCLUDE "commun.inc"
VALEURS RMB 11
