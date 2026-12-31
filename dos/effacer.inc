; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Écriture des fichiers, fin : effacer, renommer. En $E280-$E5FF, faute de place dans D400-DFFF.

        ORG CARTES+2*LCARTE
; ---------- 12 : effacer ----------

; L'entrée marquée, puis la fin de la place libre reliée au fichier, puis le SIR
EFFACE  JSR DANSCH
        LDB #2
        BCC .err
        JSR TROUVE
        BCS .r
        LDB #12
        LDA FPROT,U
        ANDA #$C0
        BNE .err
        JSR AILLEURS
        BCS .r
        LDD FTAIL,U
        BEQ .vide
        BSR BOUTS
        BCS .r
        JSR ETAT
        LDD ELIB,Y
        BEQ .marque
        LDD EQUEUE,Y
        JSR VALIDE
        LDB #25
        BCS .r
.marque JSR MEMENT.efface
        BCS .r
        JSR ETAT
        LDD ELIB,Y
        BNE .relie
        LDD FDEB,U
        STD ETETE,Y
        BRA .sir
.relie  LDD EQUEUE,Y
        LDX #TEMP
        JSR LIRED
        BCS .r
        LDD FDEB,U
        STD TEMP
        LDD EQUEUE,Y
        JSR ECRID
        BCS .r
.sir    LDD FFIN,U
        STD EQUEUE,Y
        LDD ELIB,Y
        ADDD FTAIL,U
        STD ELIB,Y
        JSR DEMARQ
        JMP ECRISIR
.vide   JMP MEMENT.efface
.err    ORCC #1
.r      RTS

; Les deux bouts d'un fichier sont-ils ce que dit son entrée ? Sinon erreur 25 : relier une telle chaîne abîmerait la place libre
BOUTS   LDD FFIN,U
        LDX FTAIL,U
        LDY FCARTE,U    ; carte et octet nul
        BEQ .seq
        LEAX -2,X
.seq    BSR .voir
        BCS .r
        LDD TEMP
        BNE .faux
        LDD FDEB,U
        LDX #1
        LDY FCARTE,U
        BEQ .voir
        LEAX -1,X
; Le secteur D porte-t-il le numéro X ?
.voir   PSHS X
        JSR VALIDE
        BCS .faux2
        LDX #TEMP
        JSR LIRED
        BCS .r2
        PULS X
        CMPX TEMP+2
        BNE .faux
        ANDCC #$FE
        RTS
.r2     LEAS 2,S
        RTS
.faux2  LEAS 2,S
.faux   LDB #25
        ORCC #1
.r      RTS

; Erreur 2 si un autre FCB ouvert porte ce nom sur ce lecteur
AILLEURS CLR ,-S
        LDX PREMIER
.b      BEQ .non
        PSHS X
        LEAX -FLIEN,X
        PSHS X
        CMPU ,S++
        BEQ .autre      ; lui-même, quand il est déjà dans la chaîne
        LEAX FNOM,X
        LEAY FNOM,U
        LDB #11
        LDA -1,X
        CMPA -1,Y       ; lecteur
        BNE .autre
.c      LDA ,X+
        CMPA ,Y+
        BNE .autre
        DECB
        BNE .c
        LEAS 3,S
        LDB #2
        ORCC #1
        RTS
.autre  PULS X
        DEC ,S
        BEQ .non
        LDX ,X
        BRA .b
.non    LEAS 1,S
        ANDCC #$FE
        RTS

; ---------- 13 : renommer ----------

RENOMME JSR DANSCH
        LDB #2
        BCC .err
        LEAX FNOUV,U
        LDY #NOMS
        BSR COPNOM
        LDB #21
        LDA NOMS
        BEQ .err
        JSR TROUVE
        BCS .r
        LDB #11
        LDA FPROT,U
        BMI .err
        BSR AILLEURS
        BCS .r
        LDA NOMS+8
        BNE .ext
        LDD FEXT,U
        STD NOMS+8
        LDA FEXT+2,U
        STA NOMS+10
.ext    LEAX FNOM,U
        LDY #VIEUX
        BSR COPNOM
        LDX FREP,U
        LDA FREP+2,U
        PSHS A,X
        LDX #NOMS
        BSR VERSFCB
        JSR CHERCHE     ; le nouveau nom existe-t-il ?
        PULS A,X
        BCC .existe
        CMPB #4
        BNE .remet
        STX FREP,U      ; absent : l'entrée de l'ancien est restée dans le FCB, sous le nouveau nom
        STA FREP+2,U
        JSR ECRENT
        BCC .r
        BRA .remet
.existe LDB #3
.remet  PSHS B
        LDX #VIEUX
        BSR VERSFCB
        PULS B
.err    ORCC #1
.r      RTS

VERSFCB LEAY FNOM,U
COPNOM  LDB #11
.b      LDA ,X+
        STA ,Y+
        DECB
        BNE .b
        RTS
