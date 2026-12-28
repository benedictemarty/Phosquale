; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; RENAME ancien,nouveau : sans extension, le nouveau garde celle de l'ancien.
        INCLUDE "equ.inc"

        ORG $C100
RENAME  BRA DEPART
        FCB 1

DEPART  LDX #FCBSYS
        JSR GETFIL
        LBCS SYNTAXE
        LDA LTRAV       ; le nouveau nom est sur le même lecteur : un autre, écrit en clair, est une faute
        PSHS A
        LDA FLECT,X
        STA LTRAV
        LDX #NOUV
        JSR GETFIL
        PULS A
        STA LTRAV
        LBCS SYNTAXE
        JSR FINLIG
        LBNE SYNTAXE
        LDA NOUV+FLECT
        LDX #FCBSYS
        CMPA FLECT,X
        LBNE SYNTAXE
        LDX #NOUV+FNOM
        LDY #FCBSYS+FNOUV
        LDB #11
.b      LDA ,X+
        STA ,Y+
        DECB
        BNE .b
        LDX #FCBSYS
        LDA #13
        JSR APPELLE
        LBNE ECHEC
        JSR ECRNOM
        LDX #MFAIT
        JSR DIRE
        JMP WARMS

MFAIT   FCC " : NOUVEAU NOM",FIN
        INCLUDE "commun.inc"
        INCLUDE "nomme.inc"
NOUV    RMB 15          ; le début d'un FCB : GETFIL n'écrit que jusqu'à l'extension
