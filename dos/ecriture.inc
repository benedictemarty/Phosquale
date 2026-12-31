; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Écriture des fichiers. Mêmes conventions que fms.inc : U = FCB ; C = 0, ou C = 1 et B = erreur.
;
; La place libre d'un lecteur est tenue en mémoire (ETATS) tant qu'un fichier y est ouvert en écriture ; le SIR n'est récrit qu'à la
; fermeture, ou à chaque secteur pris si plusieurs fichiers s'écrivent sur ce lecteur. Jusque-là, chaque secteur écrit garde son lien
; vers le suivant de la chaîne libre : une coupure laisse cette chaîne entière.

; Y = état du lecteur du FCB ; garde A, B, X
ETAT    PSHS A,B
        LDB FLECT,U
        ANDB #3
        LDA #8
        MUL
        LDY #ETATS
        LEAY D,Y
        PULS A,B,PC

; B = nombre de fichiers ouverts en écriture sur le lecteur du FCB, Z selon B ; garde X, Y
ECRIVAI PSHS X
        LDX #PREMIER
        CLRB
        CLR ,-S         ; 256 FCB au plus : la chaîne peut être abîmée
.b      LDX ,X
        BEQ .r
        DEC ,S
        BEQ .r
        LDA FMODE-FLIEN,X
        CMPA #2
        BNE .b
        LDA FLECT-FLIEN,X
        CMPA FLECT,U
        BNE .b
        INCB
        BRA .b
.r      LEAS 1,S
        TSTB
        PULS X,PC

; C = 0 si l'adresse D est sur la disquette, hors de la piste 0 ; garde tout
VALIDE  PSHS A,B,X
        TSTA
        BEQ .non
        TSTB
        BEQ .non
        LDX #PARPIST
        LDB FLECT,U
        ABX
        LDD ,S
        CMPA 4,X        ; DERPIST
        BHI .non
        CMPB ,X
        BHI .non
        ANDCC #$FE
        PULS A,B,X,PC
.non    ORCC #1
        PULS A,B,X,PC

; Note que le secteur D est pris ; C = 1 s'il l'était déjà : la place libre boucle. Garde tout.
; Lecteurs 0 et 1, 2560 secteurs au plus ; au-delà, rien n'est contrôlé
MARQUE  PSHS A,B,X
        LDB FLECT,U
        CMPB #1
        BHI .bon
        LDX #PARPIST
        ABX
        LDA ,S
        DECA
        LDB ,X
        MUL
        ADDB 1,S
        ADCA #0
        CMPD #8*LCARTE
        BHS .bon
        PSHS B
        LSRA
        RORB
        LSRA
        RORB
        LSRA
        RORB
        LDX #CARTES
        LEAX D,X
        LDA FLECT,U
        BEQ .bit
        LEAX LCARTE,X
.bit    PULS B
        ANDB #7
        LDA #1
.d      DECB
        BMI .voir
        ASLA
        BRA .d
.voir   BITA ,X
        BNE .deja
        ORA ,X
        STA ,X
.bon    ANDCC #$FE
        PULS A,B,X,PC
.deja   ORCC #1
        PULS A,B,X,PC

; Oublie ces marques pour le lecteur du FCB
DEMARQ  LDA FLECT,U
        CMPA #1
        BHI ZERO.r
        LDX #CARTES
        TSTA
        BEQ .b
        LEAX LCARTE,X
.b      LDB #LCARTE/2
        BRA ZERO

; Met à zéro 256 octets, ou deux fois B, à partir de X
ZERO256 LDB #128
ZERO    CLR ,X+
        CLR ,X+
        DECB
        BNE ZERO
.r      RTS

; Prend un secteur en tête de la place libre ; D = son adresse. En erreur, rien n'est écrit
PRISE   JSR ETAT
        LDD ELIB,Y
        LBEQ PLEINE
        LDD ETETE,Y
        JSR VALIDE
        BCS .abime
        LDX #TEMP
        JSR LIRED
        BCS .lect
        LDX ELIB,Y
        LEAX -1,X
        BEQ .dernier
        LDD TEMP
        JSR VALIDE
        BCC .prend
.abime  CLRA            ; chaîne abîmée : le reste de la place libre n'est plus sûr, il est abandonné
        CLRB
        STD ELIB,Y
        LDB #25
        ORCC #1
        RTS
.lect   LDB #10
        ORCC #1
        RTS
.dernier LDD ETETE,Y    ; le lien du dernier ne compte pas : une coupure a pu le laisser
        CMPD EQUEUE,Y
        BNE .abime
        CLRA
        CLRB
.prend  PSHS A,B
        LDD ETETE,Y
        JSR MARQUE
        PULS X
        BCS .abime
        STX ETETE,Y
        PSHS A,B
        LDD ELIB,Y
        SUBD #1
        STD ELIB,Y
        JSR ECRIVAI
        CMPB #2
        BLO .seul       ; un seul fichier : le SIR attendra la fermeture
        BSR ECRISIR
        BCS .r
.seul   ANDCC #$FE
        PULS A,B,PC
.r      PULS X,PC

; Récrit la place libre dans le SIR, relu avant : si ce n'est plus le même, la disquette a été changée, erreur 10
ECRISIR PSHS X,Y
        LDX #TEMP
        LDD #3
        JSR LIRED
        BCS .r
        JSR ETAT
        JSR SOMME
        CMPD ESOM,Y
        BNE .autre
        LDD ELIB,Y
        STD TEMP+33
        BNE .p
        STD ETETE,Y
        STD EQUEUE,Y
.p      LDD ETETE,Y
        STD TEMP+29
        LDD EQUEUE,Y
        STD TEMP+31
        LDD #3
        JSR ECRID
        BCS .r
        JSR SOMME
        STD ESOM,Y
        ANDCC #$FE
.r      PULS X,Y,PC
.autre  LDB #10
        ORCC #1
        PULS X,Y,PC

PLEINE  LDB #7
        ORCC #1
        RTS

; C = 0 si le FCB porte encore la marque de son ouverture
SIGNE   CMPU FSIGNE,U
        BEQ .oui        ; ouvert en écriture
        TFR U,D
        COMA
        COMB
        CMPD FSIGNE,U
        BNE .non
.oui    ANDCC #$FE
        RTS
.non    LDB #18
        ORCC #1
        RTS

; ---------- 2 : ouvrir en écriture ----------

; L'entrée est prise tout de suite, vide : ainsi la fermeture ne manquera pas de place au répertoire
OUVECR  JSR DANSCH
        LDB #2
        BCC .err
        CLR FMODE,U
        LDB #21
        LDA FNOM,U
        BEQ .err
        LDA FLECT,U
        CMPA #$FF
        BNE .un
        CLR FLECT,U
.un     JSR CHERCHE
        BCS .abs
        LDB #3
.err    ORCC #1
.r      RTS
.abs    CMPB #4
        BNE .err
        JSR ETAT
        LDD ELIB,Y
        BEQ PLEINE
        JSR ECRIVAI
        BNE .rep
        JSR DEMARQ
.rep    LDA FEFF+1,U
        BEQ .pas
        STA FREP+1,U
        LDA FEFF,U
        STA FREP,U
        LDA FEFF+2,U
        STA FREP+2,U
        BRA .entree
.pas    LDA FREP+1,U
        BNE .entree
        BSR AGRANDI
        BCS .r
.entree LEAX FPROT,U
        LDB #5
        JSR ZERO
        LDD DATMOIS
        STD FDATE,U
        LDA DATAN
        STA FDATE+2,U
        JSR ECRENT
        BCS .r
        CLRA
        CLRB
        STD FPS,U
        STD FENR,U
        STA FPLACE,U
        STD FGRANG,U    ; et la piste du groupe
        STA FGN,U
        LDA #2
        JSR ENCHAIN
        STU FSIGNE,U    ; autre marque qu'en lecture : voir PROLONG
        CLR FJOINT,U
        CLR FJOINT+1,U
        RTS

; Répertoire plein : un secteur de la place libre, à zéro, relié au dernier. Le SIR d'abord : une coupure ne perd que ce secteur
AGRANDI LDD FPS,U
        PSHS A,B
        JSR PRISE
        BCS .r
        STD FREP,U
        LDA #16
        STA FREP+2,U
        JSR ECRISIR
        BCS .r
        LDX #TEMP
        JSR ZERO256
        LDD FREP,U
        LDX #TEMP
        JSR ECRID
        BCS .r
        LDD ,S
        JSR LIRED
        BCS .r
        LDD FREP,U
        STD TEMP
        LDD ,S
        JSR ECRID
.r      LEAS 2,S
        RTS

; ---------- 0 : écrire un octet ----------

ECROCT  LDB FCOMP,U
        CMPB #$FF
        BEQ ECRBRUT
        CMPA #$20
        BNE .car
        CMPB #127
        BLO .compte
        BSR .vide
        BCS .r
.compte INC FCOMP,U
        ANDCC #$FE
        RTS
.car    BSR .vide
        BCC ECRBRUT
.r      RTS
.vide   PSHS A
        BSR VIDESP
        PULS A,PC

; Écrit les espaces en attente
VIDESP  LDB FCOMP,U
        BEQ .bon
        CMPB #$FF
        BEQ .bon
        LDA #$20
        CMPB #1
        BEQ .un
        LDA #$09
        BSR ECRBRUT
        BCS .r
        LDA FCOMP,U
.un     BSR ECRBRUT
        BCS .r
        CLR FCOMP,U
.bon    ANDCC #$FE
.r      RTS

ECRBRUT PSHS A
        LDB FPLACE,U
        CMPB #4         ; 4 : tampon qu'un programme vient de lire, fichier à prolonger
        BHI .la
        BSR AVANCE
        BCS .r
        LDB #4
.la     LEAX FTAMP,U
        ABX
        LDA ,S
        STA ,X
        INCB            ; 255 puis 0 : secteur plein, écrit quand on saura le suivant
        STB FPLACE,U
        ANDCC #$FE
.r      PULS A,PC

; Secteur plein : prend le suivant, puis écrit celui-ci, relié. Tant que cela échoue, le tampon attend la fermeture
AVANCE  JSR DANSCH      ; un FCB sorti de la chaîne n'a plus de droit sur la place libre
        LDB #18
        LBCS .err
        JSR SIGNE
        LBCS .r
        JSR PROLONG
        LBCS .r
        LDD FPS,U
        BEQ .premier
        JSR SUITOK
        BCS .r
        JSR PRISE
        BCS .r
        JSR RELIER
        BCS .r
        BRA NEUF
.premier LDA FCARTE,U
        BNE .direct
        JSR PRISE
        BCS .r
        STD FDEB,U
        BRA NEUF
; Fichier direct : deux secteurs de carte à zéro, puis le premier des données
.direct JSR ETAT
        LDD ELIB,Y
        CMPD #3
        LBLO PLEINE
        JSR PRISE
        BCS .r
        STD FDEB,U
        JSR PRISE
        BCS .r
        STD FCAR2,U
        JSR PRISE
        BCS .r
        PSHS A,B
        LEAX FTAMP,U
        JSR ZERO256
        LDD FCAR2,U
        STD FTAMP,U
        LDD FDEB,U
        LEAX FTAMP,U
        JSR ECRID
        BCS .r2
        LDD ,S
        STD FTAMP,U
        LDD FCAR2,U
        LEAX FTAMP,U
        JSR ECRID
        BCS .r2
        LDD #2
        STD FTAIL,U
        STB FCARTE,U    ; valeur ordinaire, 2
        PULS A,B
        BRA NEUF
.r2     LEAS 2,S
.err    ORCC #1
.r      RTS

; Le secteur D, vide, devient celui du tampon
NEUF    STD FPS,U
        LEAX FTAMP,U
        JSR ZERO256
        LDX FENR,U
        LEAX 1,X
        STX FENR,U
        STX FTAMP+2,U
        LDX FTAIL,U
        LEAX 1,X
        STX FTAIL,U
        LDA #4
        STA FPLACE,U
        LDA FCARTE,U
        BEQ .bon
        LDD FPS,U       ; fichier direct : groupe en cours, ou nouveau
        BSR SUIT
        BCC .plus
        LDA FGN,U
        BEQ .grp
        JSR ECRGRP
        BCS .casse
        INC FGRANG,U
.grp    LDD FPS,U
        STD FGPS,U
        CLR FGN,U
.plus   INC FGN,U
        LDD FPS,U
        STD FDERS,U
.bon    ANDCC #$FE
        RTS
.casse  CLR FSIGNE,U    ; la carte ne vaut plus rien : ce fichier ne sera pas gardé
        CLR FSIGNE+1,U
        RTS

        ORG $DDA2
        FCB 0           ; des programmes y écrivent : sans effet

; Fichier direct : C = 1 et B = 23 si le prochain secteur demande un groupe de plus et que la carte est pleine
SUITOK  LDA FCARTE,U
        BEQ .oui
        LDA FGRANG,U
        CMPA #167
        BLO .oui
        JSR ETAT
        LDD ETETE,Y
        BSR SUIT
        BCC .r
        LDB #23
.r      RTS
.oui    ANDCC #$FE
        RTS

; C = 0 si le secteur D prolonge le groupe en cours
SUIT    PSHS A,B
        LDA FGN,U
        BEQ .non
        INCA
        BEQ .non        ; 255 secteurs : groupe plein
        LDX #PARPIST
        LDB FLECT,U
        ABX
        LDD FDERS,U
        INCB
        CMPB ,X
        BLS .meme
        INCA
        LDB #1
.meme   CMPD ,S
        BNE .non
        ANDCC #$FE
        PULS A,B,PC
.non    ORCC #1
        PULS A,B,PC

        ORG $DDFD
        RTS             ; appelé par des programmes, rôle inconnu
