; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; VERIFY [ON ou OFF] : règle ou montre la vérification après chaque écriture.
        INCLUDE "equ.inc"

        ORG $C100
VERIFY  BRA DEPART
        FCB 1

DEPART  JSR FINLIG
        BEQ .montre
        JSR NXTCH
        ANDA #$DF
        CMPA #'O
        LBNE SYNTAXE
        JSR NXTCH
        ANDA #$DF
        LDB #$FF
        CMPA #'N
        BEQ .fin
        CLRB
        CMPA #'F
        LBNE SYNTAXE
        JSR NXTCH
        ANDA #$DF
        CMPA #'F
        LBNE SYNTAXE
.fin    PSHS B
        JSR NXTCH
        CMPA #$20
        BEQ .bout
        CMPA #CR
        BEQ .bout
        CMPA SEPAR
        LBNE SYNTAXE
.bout   JSR FINLIG
        LBNE SYNTAXE
        PULS B
        STB VERIF
.montre LDX #MOUI
        TST VERIF
        BNE .dit
        LDX #MNON
.dit    JSR PSTRNG
        JMP WARMS

MOUI    FCC "VERIFICATION : OUI",FIN
MNON    FCC "VERIFICATION : NON",FIN
        INCLUDE "commun.inc"
