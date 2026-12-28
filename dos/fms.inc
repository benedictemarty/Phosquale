; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Gestion des fichiers. Dans toute cette partie, U = FCB ; une fonction rend C = 0, ou C = 1 et B = erreur.

        ORG $D400
        JMP FINIT
        JMP FTOUT
        JMP FONCT
PREMIER FDB 0           ; D409 : octets 28-29 du premier FCB ouvert
DERNIER FDB 0           ; D40B : dernier FCB traité
CELLULE FDB 0           ; adresse cherchée dans la chaîne
PARPIST FCB 255,255,255,255   ; secteurs par piste, par lecteur, relevés dans le SIR

        ORG $D435
VERIF   FCB $FF         ; vérification après écriture, étape 2

FINIT   CLRA
        CLRB
        STD PREMIER
        STD DERNIER
        LDA #$FF
        STA VERIF
        RTS

; Ferme tous les fichiers. Un FCB de la chaîne qui n'a plus l'air ouvert a été recouvert : la chaîne est abandonnée
FTOUT   LDX PREMIER
        BEQ .r
        LEAX -FLIEN,X
        LDA FMODE,X
        BEQ .coupe
        CMPA #3
        BHI .coupe
        LDA #4
        STA FFCT,X
        JSR FMS
        BEQ FTOUT
.r      RTS
.coupe  LDX #0
        STX PREMIER
        RTS

FONCT   PSHS B,X,Y,U
        STX DERNIER
        TFR X,U
        LDB FFCT,U
        BNE .autre
        BSR OCTET
        BCS .err
.bon    CLR FERR,U      ; Z = 1, C = 0
        PULS B,X,Y,U,PC
.autre  CMPB #22
        BHI .inc
        ASLB
        LDX #TABFONC
        ABX
        JSR [,X]
        BCC .bon
.err    STB FERR,U      ; Z = 0, C = 1
        PULS B,X,Y,U,PC
.inc    LDB #1
        ORCC #1
        BRA .err

TABFONC FDB OCTET,OUVRE,ABSENTE,ABSENTE,FERME,REMBOB,OUVREP,ENTREE
        FDB ABSENTE,LITSEC,ABSENTE,INCONNU,ABSENTE,ABSENTE,INCONNU,SAUTE
        FDB LITSIR,RANG,ABSENTE,INCONNU,LECTSUI,ALLER,RECULE

; Fonctions 2, 3, 8, 10, 12, 13 et 18 : étape 2. Elles rendent l'erreur 1 sans toucher à la disquette
ABSENTE
INCONNU LDB #1
        ORCC #1
        RTS
MALOUV  LDB #18
        ORCC #1
        RTS

; ---------- 0 : octet suivant ----------

OCTET   LDB FMODE,U
        CMPB #1
        BNE .non
        LDB FCOMP,U
        BEQ .texte
        CMPB #$FF
        BEQ BRUT
        DEC FCOMP,U     ; espaces en cours
.esp    LDA #$20
        ANDCC #$FE
        RTS
.texte  BSR BRUT
        BCS .r
        TSTA
        BEQ .texte
        CMPA #$18
        BEQ .texte
        CMPA #$09
        BNE .bon
        BSR BRUT
        BCS .r
        TSTA
        BEQ .texte      ; zéro espace : rien
        DECA
        STA FCOMP,U
        BRA .esp
.bon    ANDCC #$FE
.r      RTS
.non    CMPB #2
        BEQ ABSENTE
        BRA MALOUV

BRUT    LDB FPLACE,U
        BNE .la
        BSR SUIVANT
        BCS .r
        LDB #4
.la     LEAX FTAMP,U
        ABX
        LDA ,X
        INCB            ; 255 puis 0 : secteur fini
        STB FPLACE,U
        ANDCC #$FE
.r      RTS

; Enregistrement suivant. Le contrôle du numéro arrête aussi une chaîne qui boucle : un secteur ne porte qu'un numéro
SUIVANT LDD FTAMP,U
        BNE .lit
        LDB #8
        ORCC #1
        RTS
.lit    STD FPS,U
        LDX FENR,U
        LEAX 1,X
        STX FENR,U
        BSR LITSEC
        BCS NUMERO.r
NUMERO  LDD FTAMP+2,U
        CMPD FENR,U
        BEQ .bon
        LDB #25
        ORCC #1
        RTS
.bon    ANDCC #$FE
.r      RTS

; ---------- 9 : secteur désigné par FPS ----------

; Trois essais, deux si le secteur est introuvable (l'accès au disque a déjà essayé l'autre densité)
LITSEC  TFR U,X
        JSR DCHOIX
        BNE .abs
        LDA #3
        PSHS A
.b      LDD FPS,U
        LEAX FTAMP,U
        JSR DLIRE
        BEQ .ok
        BCS .abs1
        BITB #$10
        BEQ .c
        DEC ,S
.c      DEC ,S
        BLE .err
        TFR U,X
        JSR DRETOUR
        BRA .b
.ok     LEAS 1,S
        LDA #4
        STA FPLACE,U
        ANDCC #$FE
        RTS
.err    LEAS 1,S
        LDB #9
        ORCC #1
        RTS
.abs1   LEAS 1,S
.abs    LDB #16
        ORCC #1
        RTS

; ---------- 16 : SIR ; règle aussi la densité du lecteur ----------

LITSIR  LDD #3
        STD FPS,U
        BSR LITSEC
        BCS .r
        LDD FTAMP+38,U
        CMPD #$FFFF     ; cartouche absente : que des $FF
        BEQ .abs
        TSTB
        BNE .p
        DECB
.p      LDA FLECT,U
        LDX #PARPIST
        STB A,X
        TFR U,X
        JSR DENSITE
        ANDCC #$FE
.r      RTS
.abs    LDB #16
        ORCC #1
        RTS

; ---------- 6 et 7 : répertoire ----------

OUVREP  LDA FLECT,U
        CMPA #$FF
        BNE .un
        CLR FLECT,U
.un     BSR LITSIR
        BCC .bon
        CMPB #9         ; SIR illisible : le répertoire l'est peut-être
        BNE .err
.bon    LDD #5
        STD FTAMP,U     ; suivant : piste 0, secteur 5
        CLRB
        STD FENR,U      ; ici, secteurs parcourus
        CLR FPLACE,U
        ANDCC #$FE
        RTS
.err    ORCC #1
        RTS

; X = entrée suivante dans le tampon ; FREP la désigne
POINTE  LDB FPLACE,U
        BNE .la
        BSR REPSUI
        BCS .r
        LDB #16
.la     LEAX FTAMP,U
        ABX
        STB FREP+2,U
        ADDB #24
        STB FPLACE,U    ; 0 après la dixième
        LDD FPS,U
        STD FREP,U
        ANDCC #$FE
.r      RTS

; Secteur suivant du répertoire. Leur numéro est nul : une boucle se voit en gardant l'adresse du secteur
; parcouru au rang 1, 2, 4, 8... et en la comparant aux suivantes
REPSUI  LDD FTAMP,U
        BNE .va
        LDB #8
        ORCC #1
        RTS
.va     LDX FENR,U
        BEQ .pas
        CMPD FREPERE,U
        BEQ .boucle
.pas    STD FPS,U
        LEAX 1,X
        STX FENR,U
        TFR X,D
        SUBD #1
        ANDA FENR,U
        ANDB FENR+1,U
        PSHS A
        ORB ,S+
        LBNE LITSEC
        LDD FPS,U
        STD FREPERE,U
        JMP LITSEC
.boucle LDB #25
        ORCC #1
        RTS

ENTREE  BSR POINTE
        BCS COPIE.r
COPIE   LEAY FNOM,U
        LDB #24
.b      LDA ,X+
        STA ,Y+
        DECB
        BNE .b
        ANDCC #$FE
.r      RTS

; Cherche le nom du FCB sur son lecteur ; trouvé : entrée copiée
CHERCHE JSR OUVREP
        BCS .r
.b      BSR POINTE
        BCS .fin
        LDA ,X
        BEQ .abs
        BMI .b
        PSHS X
        LEAY FNOM,U
        LDB #11
.c      LDA ,X+
        CMPA ,Y+
        BNE .autre
        DECB
        BNE .c
        PULS X
        BRA COPIE
.autre  PULS X
        BRA .b
.fin    CMPB #8
        BNE .err
.abs    LDB #4
.err    ORCC #1
.r      RTS

; ---------- 1, 4, 5 : ouvrir, fermer, revenir au début ----------

OUVRE   JSR DANSCH
        BCS .libre
        LDB #2
        ORCC #1
        RTS
.libre  CLR FMODE,U
        LDB #21
        LDA FNOM,U
        BEQ .err
        LDA FLECT,U
        CMPA #$FF
        BEQ .tous
        BSR CHERCHE
        BCS .r
.trouve JSR DEBUT
        BCS .r
        CLR FCOMP,U
        CLR FFCT,U
        LDA #1
        STA FMODE,U
        LDD PREMIER
        STD FLIEN,U
        LEAX FLIEN,U
        STX PREMIER
        ANDCC #$FE
.r      RTS
.tous   CLR FLECT,U
        BSR CHERCHE
        BCC .trouve
        BSR .passe
        BNE .faute
        PSHS B
        INC FLECT,U
        BSR CHERCHE
        PULS A
        BCC .trouve
        CMPB #16        ; lecteur 1 vide : seul le lecteur 0 compte
        BNE .faute
        TFR A,B
.faute  LDA #$FF
        STA FLECT,U
.err    ORCC #1
        RTS
.passe  CMPB #4         ; Z = 1 : absent de ce lecteur, voir l'autre
        BEQ .q
        CMPB #16
.q      RTS

; Avant le premier enregistrement ; un fichier direct a deux secteurs de carte à passer
DEBUT   LDD FDEB,U
        STD FPS,U
        STD FTAMP,U
        LDX #0
        STX FENR,U
        CLR FPLACE,U
        LDB FCARTE,U
        BEQ .bon
        JSR LITSEC
        BCS .r
        LDD FTAMP,U
        BEQ .sans
        STD FPS,U
        JSR LITSEC
        BCS .r
        CLR FPLACE,U
.bon    ANDCC #$FE
.r      RTS
.sans   LDB #24
        ORCC #1
        RTS

REMBOB  LDA FMODE,U
        CMPA #1
        LBNE MALOUV
        BSR DEBUT
        BCS NETTOIE.r
        CLR FFCT,U

; Oublie les espaces en cours
NETTOIE LDA FCOMP,U
        CMPA #$FF
        BEQ .bin
        CLR FCOMP,U
.bin    ANDCC #$FE
.r      RTS

FERME   BSR DANSCH
        BCS .faux
        LDD FLIEN,U
        STD ,X
        CLR FMODE,U
        ANDCC #$FE
        RTS
.faux   LDB #13
        ORCC #1
        RTS

        ORG $D754
        FCB 0           ; des programmes y écrivent : sans effet

; Cherche le FCB dans la chaîne ; C = 0 : X = cellule qui le désigne
DANSCH  LEAX FLIEN,U
        STX CELLULE
        LDX #PREMIER
        CLRB
.b      LDY ,X
        BEQ .non
        CMPY CELLULE
        BEQ .oui
        TFR Y,X
        DECB            ; 256 au plus : la chaîne peut être abîmée
        BNE .b
.non    ORCC #1
        RTS
.oui    ANDCC #$FE
        RTS

; ---------- 15, 17, 20 ----------

SAUTE   LDA FMODE,U
        CMPA #2
        LBEQ ABSENTE
        CMPA #1
        LBNE MALOUV
        LDB FPLACE,U
        CMPB #5
        BLO NETTOIE.bin
        CLR FPLACE,U
        BRA NETTOIE

RANG    LDB FRANG,U
        LEAX FTAMP,U
        ABX
        LDA ,X
        ANDCC #$FE
        RTS

LECTSUI LDA FLECT,U
        CMPA #$FF
        BEQ .va
        TSTA
        BNE .fini
.va     INC FLECT,U
        ANDCC #$FE
        RTS
.fini   LDB #16
        ORCC #1
        RTS

; ---------- 21 et 22 : accès direct ----------

ALLER   LDA FMODE,U
        CMPA #1
        LBNE MALOUV
        LDA FCARTE,U
        LBEQ MALOUV
        LDX FENR,U
        PSHS X          ; enregistrements qui restent à passer
        LDD FDEB,U
        STD FPS,U
        JSR LITSEC
        BCS .r
        LDX ,S
        BEQ .fait       ; 0 : premier secteur de la carte
.grp    LDB FPLACE,U
        LEAX FTAMP,U
        ABX
        LDD ,X
        BEQ .trop
        CLRA
        LDB 2,X
        CMPD ,S
        BHS .la
        PSHS A,B
        LDD 2,S
        SUBD ,S++
        STD ,S
        LDA FPLACE,U
        ADDA #3
        STA FPLACE,U
        BNE .grp
        LDD FPS,U       ; fin du premier secteur de la carte : voir le second
        CMPD FDEB,U
        BNE .trop
        LDD FTAMP,U
        BEQ .trop
        STD FPS,U
        JSR LITSEC
        BCC .grp
.r      LEAS 2,S
        ORCC #1
        RTS
.trop   LDB #24
        BRA .r
.la     LDA FLECT,U     ; secteur + reste - 1, en passant de piste en piste
        LDY #PARPIST
        LDB A,Y
        CLRA
        PSHS A,B        ; secteurs par piste
        LDA ,X
        PSHS A          ; piste
        CLRA
        LDB 1,X
        ADDD 3,S
        SUBD #1
.p      CMPD 1,S
        BLS .calc
        SUBD 1,S
        INC ,S
        BRA .p
.calc   LDA ,S
        LEAS 3,S
        STD FPS,U
        JSR LITSEC
        BCS .r
        LEAS 2,S
        JSR NETTOIE
        JMP NUMERO
.fait   LEAS 2,S
        JMP NETTOIE

; Enregistrement précédent. Un fichier séquentiel n'a pas de lien arrière : on repart du début
RECULE  LDA FMODE,U
        CMPA #1
        LBNE MALOUV
        LDX FENR,U
        CMPX #2
        BLO .trop
        LEAX -1,X
        STX FENR,U
        LDA FCARTE,U
        LBNE ALLER
        PSHS X
        JSR DEBUT
        BCS .q
.b      JSR SUIVANT
        BCS .q
        LDX FENR,U
        CMPX ,S
        BNE .b
        LEAS 2,S
        JMP NETTOIE
.q      LEAS 2,S
        ORCC #1
        RTS
.trop   LDB #24
        ORCC #1
        RTS

        ORG $DDA2
        FCB 0           ; des programmes y écrivent : sans effet

        ORG $DDFD
        RTS             ; appelé par des programmes, rôle inconnu
