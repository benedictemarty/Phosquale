; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Accès aux disques, par les services du moniteur. X, Y et U gardés ; Z = 0 et B = état du contrôleur en cas d'erreur.

        ORG $DE00
        JMP DLIT
        JMP DINTERD
        JMP DINTERD
        JMP DPIST0
        JMP DUNITE
        JMP DPRETE
        JMP DPRETE
UNITE   FCB 0           ; lecteur choisi

; Écriture et vérification : étape 2. État « protégée », sans toucher à la disquette
DINTERD LDB #$40
        ANDCC #$FE
        RTS

; Lit piste A, secteur B vers X. Le moniteur rend le même état pour un lecteur vide et pour un secteur introuvable :
; la lecture du SIR les départage. C = 1 : pas de disquette
DLIT    PSHS A,B,X,Y
        SWI
        FCB MSECT
        BEQ .bon
        BITB #$10
        BEQ .err
        LDD #3
        SWI
        FCB MSECT
        BEQ .la
        BITB #$10
        BNE .vide
.la     LDA ,S
        BEQ .relit      ; piste 0 : densité connue du moniteur
        LDB 39,X        ; le SIR vient d'être lu en X : adresse hors de la disquette ?
        BEQ .autre      ; ce n'est pas un SIR
        CMPB 1,S
        BLO .hors
        CMPA 38,X
        BHI .hors
.autre  BSR INVERSE
        LDD ,S
        SWI
        FCB MSECT
        BEQ .bon
        PSHS B
        BSR INVERSE     ; l'autre densité ne va pas mieux
        PULS B
        BRA .err
.hors   LDB #$10
        BRA .err
.relit  LDD ,S
        SWI
        FCB MSECT
        BNE .err
.bon    LEAS 2,S
        CLRB
        PULS X,Y,PC
.err    LEAS 2,S
        ANDCC #$FE
        TSTB
        PULS X,Y,PC
.vide   LEAS 2,S
        LDB #$10
        ORCC #1
        PULS X,Y,PC

; Change la densité courante du lecteur choisi ; garde X, Y
INVERSE LDA UNITE
        LDB #1
        SWI
        FCB MUNITE
        RTS

; Densité d'après le SIR, dans le tampon du FCB en X : une face a 10 secteurs en simple densité, 16 à 18 en double
DENSITE PSHS X,Y
        LDB FTAMP+39,X
        CMPB #11
        BLO .simple
        CMPB #20
        BEQ .simple
        LDB #$08
        BRA .voir
.simple CLRB
.voir   PSHS B
        LDA UNITE
        CLRB
        SWI
        FCB MUNITE
        CMPA #1         ; une cartouche n'a pas de densité
        BNE .r
        TFR X,D
        ANDB #$08
        CMPB ,S
        BEQ .r
        BSR INVERSE
.r      LEAS 1,S
        PULS X,Y,PC

DUNITE  LDA FLECT,X
        CMPA #3
        BHI DABSENT
        STA UNITE
        SWI
        FCB MCHOIX
        RTS
DABSENT LDB #$0F
        ORCC #1
        RTS

DPIST0  BSR DUNITE
        BNE .r
        LDA UNITE
        SWI
        FCB MPISTE0
        BEQ .bon
        BITB #$40
        BEQ DABSENT
        LDB #$0B
        ANDCC #$FE
.r      RTS
.bon    CLRB
        RTS

DPRETE  LDA FLECT,X
        CMPA #1
        BHI DUNITE
        CLRB
        RTS
