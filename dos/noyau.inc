; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Entrées du DOS et interprète de commandes. Y et U sont gardés partout ; tout est en adressage étendu, donc DP est indifférent.

        ORG $CD00
        JMP FROID       ; changé en départ à chaud après le premier passage
        JMP CHAUD
        JMP REPREND
        JMP TOUCHE
        JMP TOUCHE
        JMP ECRAN
        JMP ECRAN
        JMP PRENDS
        JMP MONTREA
        JMP LISLIG
        JMP TEXTE
        JMP CLASSE
        JMP ALALIG
        JMP SUIVCAR
        JMP REMETES
        JMP LISNOM
        JMP CHARGE
        JMP EXTENS
        JMP AJOUTE
        JMP DECIMAL
        JMP HEXA
        JMP ANNONCE
        JMP LISHEXA
        JMP ADRESSE
        JMP LISDEC
        JMP EXECUTE
        JMP TESTE

; ---------- clavier et écran ----------

; Touche sans écho. La touche d'effacement du Squale envoie $7F ; les programmes attendent $08, comme la flèche gauche
MUETTE  SWI
        FCB MLIRE
        CMPA #$7F
        BNE .r
        LDA #$08        ; pour $7F
.r      RTS

; Touche, avec écho. L'écho saute les caractères de commande, qui agiraient sur l'écran, sauf effacement et retour.
TOUCHE  BSR MUETTE
        CMPA #$08
        BEQ ECRAN
        CMPA #CR
        BEQ ECRAN
        CMPA #$20
        BHS ECRAN
        RTS

ECRAN   SWI
        FCB MECRAN
        RTS

TESTE   SWI
        FCB MTOUCHE
        RTS

; Touche, ou octet du fichier d'entrée. À la fin du fichier : un retour, puis le clavier.
PRENDS  BSR .lit
        ORCC #4         ; Z = 1, comme FLEX
        RTS
.lit    PSHS B,X
        CLR LIGNE
        TST ENTSP
        BNE .fixe
        LDX FCBENT
        BNE .fich
        JSR INCH
        PULS B,X,PC
.fixe   JSR INCH2
        PULS B,X,PC
.fich   JSR FMS
        BNE .fin
        TST MONTRE
        BEQ .r
        BSR MONTREA
.r      PULS B,X,PC
.fin    LDB FERR,X
        CMPB #8
        LBNE FATALE
        LDX #0
        STX FCBENT
        LDA #CR
        PULS B,X,PC

; Affiche A en comptant les colonnes
MONTREA PSHS A,B,X
        LDX FCBSOR      ; ni largeur ni arrêt dans un fichier
        BNE .sort
        TST SANSLIM
        BNE .sort
        CMPA #$20
        BHS .impr
        CLR COLONNE
        BRA .sort
.impr   LDB LARGEUR
        BEQ .cpt
        CMPB COLONNE
        BHI .cpt
        BSR ALALIG
.cpt    INC COLONNE
        LDB COLONNE     ; le moniteur ne voit une touche que si on l'interroge : le faire aussi en cours de ligne,
        ANDB #3         ; un caractère sur quatre, pour qu'un appui bref sur la touche d'arrêt ne soit pas perdu
        BNE .sort
        JSR TESTE
.sort   LDA ,S
        BSR EMET
        PULS A,B,X,PC

; Envoie A à l'écran ou au fichier de sortie ; change X
EMET    TST SORSP
        BNE .fixe
        LDX FCBSOR
        BNE .fich
        JMP OUTCH
.fixe   JMP OUTCH2
.fich   CMPA #LF        ; un fichier de texte n'a que des CR
        BEQ .r
        JSR FMS
        LBNE FATALE
.r      RTS

; Va à la ligne ; avant, arrêt demandé et fin de page. Garde A, B, X
ALALIG  PSHS A,B,X
        TST SANSLIM
        BNE .va
        LDX FCBSOR
        BNE .va
        JSR TESTE
        BEQ .page
        SWI
        FCB MLIRE
        CMPA ARRET
        BNE .remet
        BSR ATTEND
        BRA .page
.remet  SWI             ; une autre touche : la rendre au moniteur
        FCB MREMET
.page   LDB PAGE
        BEQ .va
        CMPB LIGNE
        BHI .va
        TST SUITE
        BNE .blanc
        BSR ATTEND
.blanc  CLR LIGNE
        LDB BLANCS
.b      BEQ .va
        BSR CRLF
        DECB
        BRA .b
.va     BSR CRLF
        INC LIGNE
        PULS A,B,X
        CLRA            ; A = 0, Z = 1 : RELASMB s'en sert
        RTS

; Attend la touche d'arrêt pour continuer, ou Ret pour abandonner
ATTEND  SWI
        FCB MLIRE
        CMPA ARRET
        BEQ .r
        CMPA #CR
        BNE ATTEND
        CLR DERNSEP
        CLR LIGNE       ; sinon une page pleine redemanderait une touche
        JMP [ABANDON]
.r      RTS

CRLF    PSHS B
        LDA #CR
        JSR EMET
        LDA #LF
        JSR EMET
        LDX FCBSOR
        BNE .r
        LDB NULS
.b      BEQ .r
        CLRA
        JSR EMET
        DECB
        BRA .b
.r      CLR COLONNE
        PULS B,PC

TEXTE   PSHS B
        JSR ALALIG
.b      LDA ,X+
        CMPA #FIN
        BEQ .r
        JSR MONTREA
        BRA .b
.r      PULS B,PC

; Ligne tapée, dans LIGCMD
LISLIG  LDX #LIGCMD
.b      JSR GETCHR
        CMPA EFFAR
        BEQ .arr
        CMPA ANNUL
        BEQ .annul
        CMPA #CR
        BEQ .fin
        CMPA #LF
        BEQ .lf
        CMPA #$20
        BLO .b
        CMPA #$7F
        BEQ .b
.met    CMPX #LIGCMD+127
        BHS .b
        STA ,X+
        BRA .b
.lf     JSR ALALIG
        LDA #$20
        BRA .met
.annul  LDX #MANNUL
        BSR TEXTE
        JSR ALALIG
        BRA LISLIG
.arr    CMPX #LIGCMD
        BEQ .vide
        LEAX -1,X
        LDA ECHO
        CMPA #$08
        BNE .echo
        CMPA EFFAR
        BNE .echo
        LDA #$20        ; l'écho de la touche a déjà reculé le curseur
        JSR MONTREA
        LDA #$08
.echo   JSR MONTREA
        BRA .b
.vide   LDA EFFAR       ; rien à effacer : défaire le recul
        CMPA #$08
        BNE .b
        LDA #$09
        BRA .echo
.fin    STA ,X
        LDX #LIGCMD
        STX PTR
        CLR COLONNE
        RTS

; ---------- lecture de la ligne ----------

; Caractère suivant ; finit par CLASSE
SUIVCAR PSHS X
        LDA CAR
        STA CARPREC
        LDX PTR
.b      LDA ,X+
        CMPA #CR
        BEQ .reste
        CMPA SEPAR
        BEQ .reste
        CMPA #$20
        BNE .avance
        CMPA ,X         ; dernier d'une suite d'espaces ?
        BEQ .b
.avance STX PTR
.reste  STA CAR
        PULS X

; C = 0 si A est une lettre ou un chiffre, sinon C = 1 et A dans DERNSEP
CLASSE  CMPA #'0
        BLO .non
        CMPA #'9
        BLS .oui
        CMPA #'A
        BLO .non
        CMPA #'Z
        BLS .oui
        CMPA #'a
        BLO .non
        CMPA #'z
        BLS .oui
.non    STA DERNSEP
        ORCC #1
        RTS
.oui    ANDCC #$FE
        RTS

; Fin d'un champ : saute les espaces et une virgule ; note la fin de ligne si elle suit. Garde A, B, X
FINCH   PSHS A,B,X
        CLRB            ; B non nul : virgule passée
        LDX PTR
        LDA CAR
        CMPA #$20
        BEQ .b
        CMPA #',
        BNE .r
        INCB
.b      LDA ,X
        CMPA #$20
        BEQ .saute
        CMPA #',
        BNE .fin
        TSTB
        BNE .fin
        INCB
.saute  LEAX 1,X
        BRA .b
.fin    STX PTR
        CMPA #CR
        BEQ .note
        CMPA SEPAR
        BNE .r
.note   BSR SUIVCAR
.r      PULS A,B,X,PC

; Nom de fichier, dans le FCB en X. LISNOM2 : A = lecteur par défaut
LISNOM  LDA LTRAV
LISNOM2 PSHS X,Y
        STA FLECT,X
        CLR LECDON
        LEAY FNOM,X
        LDB #11
.z      CLR ,Y+
        DECB
        BNE .z
        LEAY FNOM,X
.tete   JSR SUIVCAR
        BCC .debut
        CMPA #$20       ; espaces en tête
        BEQ .tete
        BRA .faux
.debut  JSR LECTN       ; lecteur en tête ?
        BCS .nom
        CMPA #'.
        BNE .faux
        JSR SUIVCAR
        BCS .faux
.nom    LDB #8
        BSR MOT
        BCS .faux
        CMPA #'.
        BNE .fin
        JSR SUIVCAR
        BCS .faux
        BSR LECT
        BCC .apres
        LEAY FEXT,X
        LDB #3
        BSR MOT
        BCS .faux
        CMPA #'.
        BNE .fin
        JSR SUIVCAR
        BCS .faux
        BSR LECT
        BCS .faux
.apres  JSR CLASSE
        BCC .faux
        CMPA #'.
        BEQ .faux
.fin    JSR FINCH       ; tout ce qui n'est ni lettre ni chiffre finit le nom
        ANDCC #$FE
        PULS X,Y,PC
.faux   LDB #21
        STB FERR,X
        ORCC #1
        PULS X,Y,PC

; A est-il un numéro de lecteur, pas encore donné ? C = 0 : rangé, A = caractère suivant. C = 1 : non
LECT    CMPA #'0
        BLO .non
        CMPA #'3
        BHI .non
        TST LECDON
        BNE .non
        INC LECDON
        SUBA #'0
        STA FLECT,X
        JSR SUIVCAR
        ANDCC #$FE
        RTS
.non    ORCC #1
        RTS

; Copie un mot de B caractères au plus vers Y, en majuscules ; C = 1 si faux
MOT     CMPA #'A        ; un chiffre ne commence pas un nom
        BLO .faux
.b      DECB
        BMI .faux
        CMPA #'a
        BLO .maj
        SUBA #$20
.maj    STA ,Y+
        JSR SUIVCAR
        BCC .b
        CMPA #'-
        BEQ .b
        CMPA #'_
        BEQ .b
        ANDCC #$FE
        RTS
.faux   ORCC #1
        RTS

; Nombres : X = valeur, B = nombre de chiffres
LISHEXA LDB #16
        BRA NOMB
LISDEC  LDB #10
NOMB    PSHS B          ; base
        LDX #0
        PSHS X          ; valeur
        CLR ,-S         ; chiffres
.b      JSR SUIVCAR
        BCS .fin
        CMPA #'9
        BLS .chif
        ANDA #$DF
        SUBA #7
.chif   SUBA #'0
        CMPA 3,S
        BHS .faux
        PSHS A
        LDA 3,S         ; poids faible x base + chiffre
        LDB 4,S
        MUL
        ADDB ,S+
        ADCA #0
        PSHS A,B
        LDA 3,S         ; poids fort x base
        LDB 5,S
        MUL
        ADDB ,S
        STB 3,S
        LDB 1,S
        STB 4,S
        LEAS 2,S
        INC ,S
        BRA .b
.fin    JSR FINCH
        ANDCC #$FE
        PULS B,X
        LEAS 1,S
        RTS
.faux   JSR SUIVCAR
        BCC .faux
        JSR FINCH
        LEAS 4,S
        ORCC #1
        RTS

; Extension par défaut, code A
EXTENS  TST FEXT,X
        BNE .r
        CMPA #11
        BHI .r
        PSHS Y
        LDB #3
        MUL
        LDY #TEXTENS
        LEAY B,Y
        LDD ,Y
        STD FEXT,X
        LDA 2,Y
        STA FEXT+2,X
        CLRB            ; B = 0 et Z = 1 si l'extension vient d'être mise
        PULS Y
.r      RTS

AJOUTE  ABX
        RTS

; ---------- nombres affichés ----------

; Deux octets en X, en décimal ; B non nul : espaces à la place des zéros de tête
DECIMAL PSHS Y
        LDY ,X
        TSTB
        BEQ .deb
        LDB #1
.deb    PSHS B          ; 0 rien, 1 espaces, 2 chiffres commencés
        LDX #PUISS
.c      CLR ,-S
        TFR Y,D
.s      SUBD ,X
        BLO .reste
        INC ,S
        BRA .s
.reste  ADDD ,X++
        TFR D,Y
        PULS A
        TSTA
        BNE .chif
        CMPX #PUISS+10
        BEQ .chif
        LDB ,S
        BEQ .suite
        LDA #$20
        CMPB #1
        BEQ .aff
        CLRA
.chif   LDB #2
        STB ,S
        ADDA #'0
.aff    JSR MONTREA
.suite  CMPX #PUISS+10
        BNE .c
        PULS B
        PULS Y,PC

ADRESSE BSR HEXA
        LEAX 1,X
HEXA    LDA ,X
        LSRA
        LSRA
        LSRA
        LSRA
        BSR .c
        LDA ,X
        ANDA #$0F
.c      ADDA #$90
        DAA
        ADCA #$40
        DAA
        JMP MONTREA

; ---------- fichiers ----------

REMETES PSHS A,B
        LDD INCH2+1
        STD INCH+1
        LDD OUTCH2+1
        STD OUTCH+1
        CLRA
        CLRB
        STD SORSP
        STD FCBSOR
        STD FCBENT
        PULS A,B,PC

; Charge le fichier binaire ouvert dans FCBSYS
CHARGE  PSHS Y
        CLR ALANCER
        LDX #FCBSYS
        LDA #$FF
        STA FCOMP,X
.b      JSR FMS
        BNE .fin
        CMPA #$02
        BEQ .bloc
        CMPA #$16
        BNE .b
        BSR .mot
        STD LANCE
        LDA #$FF
        STA ALANCER
        BRA .b
.bloc   BSR .mot
        ADDD DECAL
        TFR D,Y
        BSR .oct
        TFR A,B
        TSTB
        BEQ .b
.d      BSR .oct
        STA ,Y+
        DECB
        BNE .d
        BRA .b
.fin    LDB FERR,X
        CMPB #8
        BNE FATALE
        LDA #4
        STA FFCT,X
        JSR FMS
        PULS Y,PC
.mot    BSR .oct
        PSHS A
        BSR .oct
        TFR A,B
        PULS A,PC
.oct    JSR FMS
        BNE FATALE      ; la fin du fichier est une erreur au milieu d'un bloc
        RTS

FATALE  BSR ANNONCE
        CLR DERNSEP
        JMP WARMS

; Annonce l'erreur du FCB en X
ANNONCE PSHS X,Y
        LDB FERR,X
        STB ERREUR
        JSR REMETES
        TSTB
        BEQ .r
        CMPX #FCBMES    ; l'erreur vient du fichier des messages lui-même
        BEQ .nu
        CMPB #16
        BNE .cherche
        LDA FLECT,X     ; lecteur du système vide : ne pas l'attendre une seconde fois
        CMPA LSYS
        BEQ .nu
        LDA LSYS
        BMI .nu
.cherche LDX #FCBMES
        LDY NOMERR
        BNE .nom
        LDY #NOMMES
.nom    LDB #11
.c      LDA ,Y+
        STA FNOM,X
        LEAX 1,X
        DECB
        BNE .c
        LDX #FCBMES
        LDA LSYS
        STA FLECT,X
        LDA #1
        STA FFCT,X
        JSR FMS
        BNE .nu
        LDB ERREUR      ; quatre messages par enregistrement
        DECB
        LSRB
        LSRB
        INCB
        CLRA
        STD FENR,X
        LDA #21
        STA FFCT,X
        JSR FMS
        BNE .nuf
        LDB ERREUR
        DECB
        ANDB #3
        LDA #63
        MUL
        LEAX FTAMP+4,X
        ABX
        LDB #63         ; longueur sans les espaces de la fin
.long   DECB
        BMI .nuf
        LDA B,X
        BEQ .long
        CMPA #$20
        BEQ .long
        INCB
        JSR ALALIG
.aff    LDA ,X+
        JSR MONTREA
        DECB
        BNE .aff
        BSR .ferme
.r      PULS X,Y,PC
.nuf    BSR .ferme
.nu     LDX #MERR
        JSR TEXTE
        CLRA
        LDB ERREUR
        STD NOMBRE
        CLRB
        LDX #NOMBRE
        JSR DECIMAL
        PULS X,Y,PC
.ferme  LDX #FCBMES
        LDA #4
        STA FFCT,X
        JMP FMS

; ---------- interprète ----------

CHAUD   LDS #PILE
        TST ENCMD
        BEQ .es
        LDS SAUVS       ; ne pas écraser la pile de l'appelant de DOCMND
.es     JSR REMETES
.ferme  JSR FMSCLS
        BEQ .fini
        JSR ANNONCE
        BRA .ferme
.fini   LDA DERNSEP
        CMPA SEPAR
        BNE NOUV
        LDX PTR         ; sur le séparateur. Introl C écrit sa ligne en C080 et met C07F ici : ne pas lire cet octet
        LEAX 1,X
        BRA REPREND.s
NOUV    TST ENCMD
        BNE RETCMD
        LDX #INVITE
        JSR TEXTE
        JSR INBUFF

REPREND LDX PTR
.s      LDA ,X
        CMPA #$20
        BEQ .saute
        CMPA SEPAR
        BNE .car
.saute  LEAX 1,X
        BRA .s
.car    STX PTR
        CMPA #CR
        BEQ NOUV
        LDX #0
        STX DECAL
        LDX #FCBSYS
        LDA LSYS
        JSR LISNOM2
        BCS QUOI
        LDA LECDON      ; lecteur ou extension donnés : sur disquette
        ORA FEXT,X
        BNE .disque
        LDY #RESID
        JSR TABLE
        BEQ .lance
        LDY TABPROG
        BEQ .disque
        BSR TABLE
        BNE .disque
.lance  JMP [,Y]
.disque LDX #FCBSYS
        LDA #2
        JSR EXTENS
        BSR OUVRL
        JSR CHARGE
        TST ALANCER
        BEQ SANSLAN
        JMP [LANCE]

; Rend la main à l'appelant de DOCMND
RETCMD  LDS SAUVS
        PULS B,X
        STB ENCMD
        STX SAUVS
        LDB ERREUR
        PULS Y,U,PC

; Exécute LIGCMD. L'état précédent est empilé : une commande appelée ainsi peut en appeler une autre
EXECUTE PSHS Y,U
        LDX SAUVS
        LDB ENCMD
        PSHS B,X
        STS SAUVS
        LDA #$FF
        STA ENCMD
        CLR ERREUR
        JMP REPREND     ; la ligne est là où CC14 la désigne : XBASIC donne la sienne

SANSLAN LDX #MLIEN
        LDB #26
        BRA REFUS
QUOI    LDX #MQUOI
        LDB #21
REFUS   STB ERREUR
        JSR TEXTE
        CLR DERNSEP     ; le reste de la ligne est abandonné
        JMP WARMS

; Ouvre en lecture le fichier de FCBSYS, ou refuse la commande
OUVRL   LDX #FCBSYS
        LDA #1
        STA FFCT,X
        JSR FMS
        BEQ .r
        LDB FERR,X
        CMPB #4
        LBNE FATALE
        LDX #MABSENT
        BRA REFUS
.r      RTS

; Cherche le nom de FCBSYS dans la table Y ; Z = 1 et Y sur l'adresse si trouvé
TABLE   LDX #FCBSYS+FNOM
        LDA ,Y
        BEQ .abs
.c      LDA ,Y+
        BEQ .fin
        CMPA ,X+
        BEQ .c
.s      LDA ,Y+
        BNE .s
.suite  LEAY 2,Y
        BRA TABLE
.fin    LDA ,X          ; après huit lettres : l'extension, vide ici
        BNE .suite
        RTS
.abs    LDA #1
        RTS

RESID   FCC "GET",0
        FDB PRENDRE
        FCC "MON",0
        FDB MONIT
        FCB 0

MONIT   SWI
        FCB MRETOUR
        JMP WARMS

; GET : charge des fichiers sans les lancer
PRENDRE LDX #FCBSYS
        JSR LISNOM
        BCS QUOI
        CLRA
        JSR EXTENS
        BSR OUVRL
        JSR CHARGE
        LDA [PTR]
        CMPA #CR
        BEQ .r
        CMPA SEPAR
        BNE PRENDRE
.r      JMP WARMS

MQUOI   FCC "WHAT?",FIN
MABSENT FCC "NOT THERE",FIN
MLIEN   FCC "NO LINK",FIN
MERR    FCC "DISK ERROR #",FIN

; Lecteur en tête d'un nom : chiffre, comme LECT, ou « N: » quand NET a branché le réseau. Le « : » est aussi le séparateur de commandes
LECTN   CMPA #'n
        BEQ .n
        CMPA #'N
        BNE .chif
.n      LDB [PTR]
        CMPB #':
        BNE .chif
        LDB DLIRE+1     ; le pilote est en C7xx
        CMPB #$C7
        BNE .chif
        LDA #3
        STA FLECT,X
        INC LECDON
        LDD PTR
        ADDD #1
        STD PTR
        LDA #'.         ; comme après un chiffre
        RTS             ; C = 0
.chif   JMP LECT
NSUITE  EQU *           ; place libre, prise par le pilote de N:

; ---------- adresses de la console, à place fixe : des programmes les appellent par saut indirect ----------
        ORG $D3E5
        FDB MUETTE      ; D3E5 touche sans écho
        FDB RIENI       ; D3E7 interruption
        FDB RIEN,RIEN,RIEN,RIEN,RIEN    ; D3E9 à D3F1
        FDB $F100       ; D3F3 entrée du moniteur
        FDB RIEN        ; D3F5
        FDB TESTE       ; D3F7 touche en attente ?
        FDB ECRAN       ; D3F9 affiche A
        FDB TOUCHE      ; D3FB touche avec écho
RIENI   RTI
RIEN    RTS
