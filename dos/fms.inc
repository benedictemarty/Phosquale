; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Gestion des fichiers : lecture, ouverture, fermeture. Dans toute cette partie, U = FCB ; une fonction rend C = 0, ou C = 1 et B = erreur.

        ORG $D400
        JMP FINIT
        JMP FTOUT
        JMP FONCT
PREMIER FDB 0           ; D409 : octets 28-29 du premier FCB ouvert
DERNIER FDB 0           ; D40B : dernier FCB traité
CELLULE FDB 0           ; adresse cherchée dans la chaîne
PARPIST FCB 255,255,255,255   ; secteurs par piste, par lecteur, relevés dans le SIR
DERPIST FCB 0,0,0,0     ; dernière piste, de même

        ORG VERIF
        FCB $FF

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
        ANDA #$7F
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

TABFONC FDB OCTET,OUVRE,OUVECR,OUVRE,FERME,REMBOB,OUVREP,ENTREE
        FDB ECRENT,LITFPS,ECRSEC,FICHENT,EFFACE,RENOMME,INCONNU,SAUTE
        FDB LITSIR,RANG,METRANG,INCONNU,LECTSUI,ALLER,RECULE

INCONNU LDB #1
        ORCC #1
        RTS
MALOUV  LDB #18
        ORCC #1
        RTS

; ---------- 0 : octet suivant ----------

OCTET   LDB FMODE,U
        CMPB #2
        LBEQ ECROCT
        BSR LECTURE
        BCS .r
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

; C = 0 si le fichier est ouvert en lecture ou en mise à jour ; garde A
LECTURE LDB FMODE,U
        CMPB #1
        BEQ .oui
        BSR MODIFIE
        CMPB #3
        BNE MALOUV
.oui    ANDCC #$FE
        RTS

; Mode $83 : le programme a changé lui-même le tampon ouvert en mise à jour, et le dit par le bit 7. B = mode ; garde A, X
MODIFIE LDB FMODE,U
        CMPB #$83
        BNE .r
        LDB #3
        STB FMODE,U
        STB FMODIF,U
.r      RTS

BRUT    LDB FPLACE,U
        CMPB #4
        BHI .la
        BEQ .quatre
        BSR SUIVANT
        BCS .r
.quatre JSR PLACE4
        BCS .r
        LDB #4
.la     LEAX FTAMP,U
        ABX
        LDA ,X
        INCB            ; 255 puis 0 : secteur fini
        STB FPLACE,U
        ANDCC #$FE
.r      RTS

; Enregistrement suivant. Le contrôle du numéro arrête aussi une chaîne qui boucle : un secteur ne porte qu'un numéro.
; Il suit celui du tampon, et non FENR : un programme (RELASMB) change de secteur par la fonction 9 sans toucher à FENR
SUIVANT LDD FTAMP,U
        BNE .lit
        JMP APRESFIN
.lit    BSR VIDANGE
        BCS NUMERO.r
        LDX FENR,U
        BEQ .prem
        LDX FTAMP+2,U
.prem   LEAX 1,X
        PSHS X
        LDD FTAMP,U
        STD FPS,U
        LDX FENR,U
        LEAX 1,X
        STX FENR,U
        BSR LITSEC
        PULS X
        BCS NUMERO.r
        CMPX FTAMP+2,U
        BRA NUMERO.v
NUMERO  LDD FTAMP+2,U
        CMPD FENR,U
.v      BEQ .bon
        LDB #25
        ORCC #1
        RTS
.bon    ANDCC #$FE
.r      RTS

; Mise à jour : récrit le secteur du tampon s'il a été changé
VIDANGE LDA FMODE,U
        CMPA #3
        BNE .bon
        LDA FMODIF,U
        BEQ .bon
        JSR SIGNE
        BCS .r
        BSR ECRSEC
        BCS .r
        CLR FMODIF,U
.bon    ANDCC #$FE
.r      RTS

; ---------- 9 et 10 : secteur désigné par FPS ----------

LITSEC  LDD FPS,U
        LEAX FTAMP,U
        BSR LIRED
        BCS .err
        LDA #4
        STA FPLACE,U
        RTS
.err    LDX #$FFFF      ; numéro impossible : ce tampon ne sera pas pris pour un secteur du fichier
        STX FTAMP+2,U
        RTS

ECRSEC  LDD FPS,U
        LEAX FTAMP,U

; Écrit le secteur D depuis X, et le vérifie ; LIRED : le lit. D et X gardés si C = 0
ECRID   CLR SENS
        INC SENS
        BRA ACCES
LIRED   CLR SENS

; Trois essais. Secteur introuvable : l'accès au disque a déjà essayé l'autre densité, deux en lecture, un seul en écriture
ACCES   PSHS A,B,X
        TFR U,X
        JSR DCHOIX
        BNE .abs
        LDA #3
        PSHS A
.b      LDD 1,S
        LDX 3,S
        TST SENS
        BNE .ecr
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
        ANDCC #$FE
        PULS A,B,X,PC
.ecr    TSTB
        BEQ .err
        JSR DECRIRE
        BNE .rate
        LDB VERIF
        BEQ .ok
        JSR DVERIF
        BNE .c
        BRA .ok
.rate   BITB #$40
        BNE .prot
        BITB #$10
        BEQ .c
.err    LDB #9
        ADDB SENS       ; 9 lecture, 10 écriture
        BRA .faute
.prot   LDB #11
        BRA .faute
.abs    LEAS -1,S
.abs1   LDB #16
.faute  LEAS 3,S
        ORCC #1
        PULS X,PC

; ---------- 16 : SIR ; règle aussi la densité du lecteur ----------

LITSIR  JSR ECRIVAI
        BNE .lit
        JSR ETAT        ; personne n'écrit sur ce lecteur : oublier ce qu'on savait de sa place libre
        CLRA
        CLRB
        STD ESOM,Y
        STD ELIB,Y
.lit    LDD #3
        STD FPS,U
        JSR LITSEC
        BCS .r
        LDD FTAMP+38,U
        CMPD #$FFFF     ; cartouche absente : que des $FF
        BEQ .abs
        TSTB
        BNE .p
        DECB
.p      LDA FLECT,U
        LDX #PARPIST
        LEAX A,X
        STB ,X
        LDB FTAMP+38,U
        STB 4,X         ; DERPIST
        JSR ECRIVAI
        BNE .dens
        LEAX FTAMP,U
        JSR NOTESIR
.dens   TFR U,X
        JSR DENSITE
        LDA #16         ; la fonction 7 rendra les octets 16 à 39
        STA FPLACE,U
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
        JSR REPSUI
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

; Cherche le nom du FCB sur son lecteur ; trouvé : entrée copiée. Sinon, erreur 4 : FEFF désigne la première entrée effacée
; et FREP la première jamais servie ; leur secteur est nul s'il n'y en a pas
CHERCHE CLR FEFF+1,U
        JSR OUVREP
        BCS .r
.b      BSR POINTE
        BCS .fin
        LDA ,X
        BEQ .abs
        BPL .nom
        LDA FEFF+1,U
        BNE .b
        LDD FREP,U
        STD FEFF,U
        LDA FREP+2,U
        STA FEFF+2,U
        BRA .b
.nom    PSHS X
        LEAY FNOM,U
        LDB #11
.c      LDA ,X+
        CMPA ,Y+
        BNE .autre
        DECB
        BNE .c
        PULS X
        BSR COPIE
        JMP GARDNOM
.autre  PULS X
        BRA .b
.fin    CMPB #8
        BNE .err
        CLR FREP+1,U
.abs    JSR GARDNOM
        LDB #4
.err    ORCC #1
.r      RTS

        ORG $D754
        FCB 0           ; des programmes y écrivent : sans effet

; ---------- 1 et 3 : ouvrir en lecture, en mise à jour ----------

OUVRE   JSR DANSCH
        LDB #2
        BCC TROUVE.err
        CLR FMODE,U
        BSR TROUVE
        BCS TROUVE.r
        LDA FFCT,U
        CMPA #3
        BNE .deb
        LDB #11
        LDA FPROT,U
        BMI TROUVE.err
        JSR AILLEURS
        BCS TROUVE.r
.deb    BSR DEBUT
        BCS TROUVE.r
        LDA FFCT,U
        DECA
        BEQ .mode
        LDD FTAMP,U     ; mise à jour : premier enregistrement lu dès l'ouverture, sauf si le fichier est vide
        BEQ .mode
        JSR SUIVANT
        BCS TROUVE.r
.mode   LDA FFCT,U      ; la fonction donne le mode : 1 lecture, 3 mise à jour

; Entre dans la chaîne avec le mode A
ENCHAIN STA FMODE,U
        CLR FCOMP,U
        CLR FFCT,U
        CLR FMODIF,U
        TFR U,D
        COMA
        COMB
        STD FSIGNE,U
        JMP ENQUEUE

; Cherche le fichier nommé, sur tous les lecteurs si le sien vaut $FF
TROUVE  LDB #21
        LDA FNOM,U
        BEQ .err
        LDA FLECT,U
        CMPA #$FF
        LBNE CHERCHE
        CLR FLECT,U
        JSR CHERCHE
        BCC .r
        BSR .passe
        BNE .faute
        PSHS B
        INC FLECT,U
        JSR CHERCHE
        PULS A
        BCC .r
        CMPB #16        ; lecteur 1 vide : seul le lecteur 0 compte
        BNE .faute
        TFR A,B
.faute  LDA #$FF
        STA FLECT,U
.err    ORCC #1
.r      RTS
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

; ---------- 5 : revenir au début ----------

REMBOB  JSR LECTURE
        BCS NETTOIE.r
        JSR VIDANGE
        BCS NETTOIE.r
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

; ---------- 4 : fermer ----------

; Le FCB sort de la chaîne même si l'écriture échoue : sinon le retour à chaud le fermerait sans fin
FERME   JSR DANSCH
        BCS .faux
        LDA FMODE,U
        CMPA #2
        BLO .lu
        JSR SIGNE
        BCS .perdu
        JSR MODIFIE
        CMPB #2
        BNE .maj
        JSR PROLONG
        BCS .fin
        JSR FINIR
        BRA .fin
.maj    JSR VIDANGE
        BRA .fin
.lu     ANDCC #$FE
.fin    PSHS CC,B
        JSR DANSCH
        LDD FLIEN,U
        STD ,X
        CLR FMODE,U
        PULS CC,B,PC
.perdu  CLR FMODE,U     ; FCB recouvert : son lien ne vaut plus rien, la chaîne est abandonnée
        LDX #0
        STX PREMIER
.faux   LDB #13
        ORCC #1
        RTS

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

; ---------- 15, 17, 18, 20 ----------

SAUTE   CLR FFCT,U      ; des programmes appellent ensuite la fonction 0 sans la remettre
        LDA FMODE,U
        CMPA #2
        BNE .lu
        JSR VIDESP      ; en écriture : le tampon est déjà complété par des zéros
        BCS .r
        CLR FPLACE,U
.r      RTS
.lu     JSR LECTURE
        BCS .r
        JSR NETTOIE
        JMP SUIVANT     ; lu tout de suite, place 4, même si rien n'a été pris dans le secteur : SBASIC passe ainsi de la carte aux données

RANG    LDB FRANG,U
        LEAX FTAMP,U
        ABX
        LDA ,X
        ANDCC #$FE
        RTS

; Écrit A au rang demandé, si le tampon contient bien l'enregistrement en cours. Les rangs 0 à 3 tiennent la chaîne : refusés
METRANG JSR MODIFIE
        CMPB #3
        LBNE MALOUV
        LDB FRANG,U
        CMPB #4
        BLO .rang
        LDX FENR,U
        BNE .num
        LDB FPLACE,U
        BEQ .rien
.num    CMPX FTAMP+2,U
        BNE .rien
        LDB FRANG,U
        LEAX FTAMP,U
        ABX
        STA ,X
        LDA #1
        STA FMODIF,U
        ANDCC #$FE
        RTS
.rang   LDB #19
        ORCC #1
        RTS
.rien   LDB #24
        ORCC #1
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

ALLER   CLR FFCT,U      ; de même, en erreur aussi
        JSR LECTURE
        BCS .r0
        LDA FCARTE,U
        LBEQ MALOUV
        JSR VIDANGE
        BCS .r0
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
.r0     RTS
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
RECULE  CLR FFCT,U
        JSR LECTURE
        BCS ALLER.r0
        JSR VIDANGE     ; avant de changer le numéro
        BCS ALLER.r0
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
