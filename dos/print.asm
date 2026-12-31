; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; PRINT.SYS : pilote de l'imprimante du Squale, chargé par les programmes qui impriment. Places et registres : SPEC.md.
        INCLUDE "equ.inc"

        ORG $CCC0       ; initialiser : un octet nul, que l'imprimante ignore ; le moniteur d'origine attend l'acquittement d'un octet précédent
        PSHS A
        CLR IMPR        ; la lecture efface l'acquittement
        LDA #$36        ; validation basse, puis haute
        STA IMPRC
        LDA #$3E
        STA IMPRC
        PULS A,PC
        ORG $CCD8       ; N = 1 si l'imprimante est prête, tous registres gardés
        SWI
        FCB MIMPR       ; Z = 0 si prête
        BNE .prete
        ANDCC #$F7
        RTS
.prete  ORCC #$08
        RTS

        ORG $CCE4       ; envoie A, attend l'imprimante ; garde les registres
        PSHS A,B,X,Y,U
        SWI
        FCB MIMPRIM
        PULS A,B,X,Y,U,PC
