; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Accès aux disques, par les services du moniteur. X, Y et U gardés ; Z = 0 et B = état du contrôleur en cas d'erreur.

        ORG $DE00
        JMP DLIT
        JMP DECR
        JMP DVER
        JMP DPIST0
        JMP DUNITE
        JMP DPRETE
        JMP DPRETE
UNITE   FCB 0           ; lecteur choisi
DENS    FCB $FF,$FF,$FF,$FF ; densité du dernier SIR lu sur chaque lecteur : 0 simple, 8 double, $FF aucun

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

; Écrit X en piste A, secteur B. Introuvable : essaie l'autre densité, sauf en piste 0. X ne sert pas à lire le SIR, contrairement à DLIT :
; un lecteur vide rend donc le même état qu'un secteur introuvable
DECR    PSHS A,B,X,Y
        SWI
        FCB MECRIT
        BEQ DLIT.bon
        BITB #$10
        BEQ DLIT.err
        TST ,S
        BEQ DLIT.err
        BSR INVERSE
        LDD ,S
        SWI
        FCB MECRIT
        BEQ DLIT.bon
        PSHS B
        BSR INVERSE
        PULS B
        BRA DLIT.err

; Relit le secteur qui vient d'être écrit
DVER    SWI
        FCB MRELIT
        BNE .faux
        CLRB
        RTS
.faux   ANDCC #$FE
        TSTB
        RTS

; Change la densité courante du lecteur choisi ; garde X, Y
INVERSE LDA UNITE
        LDB #1
        SWI
        FCB MUNITE
        RTS

; Densité d'après le SIR, dans le tampon du FCB en X : une face a 10 secteurs en simple densité, 16 à 18 en double
; On ne la compare qu'à celle du SIR d'avant : tous les moniteurs ne disent pas la leur. DLIT et DECR rattrapent une supposition fausse
DENSITE PSHS X
        LDB FTAMP+39,X
        CMPB #11
        BLO .simple
        CMPB #20
        BEQ .simple
        LDB #$08
        BRA .voir
.simple CLRB
.voir   LDA UNITE
        LDX #DENS
        LEAX A,X
        LDA ,X
        STB ,X
        TSTA
        BMI .r          ; premier SIR de ce lecteur
        CMPA ,X
        BEQ .r
        BSR INVERSE     ; sans effet sur une cartouche
.r      PULS X,PC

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
