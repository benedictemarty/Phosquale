; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Serveur Vidéotex par la carte Wi-Fi picowifi2ext (épopée E20, étape 3).
; Moteur piloté par une ARBORESCENCE : pages reliées par les touches de
; fonction (Suite, Retour, Sommaire), menus à choix numérotés et accès
; direct par mot-clef + Envoi, à la manière de la Télématic du Telestrat.
; Le rendu (mosaïques, couleurs) est à la charge du client appelant : le
; serveur ne produit que le flux de codes Vidéotex.
;
; Arborescence (inspirée de l'annexe A1 du « Manuel des applications
; télématiques » et de l'analyse de la cartouche Telematic) : chaque page
; est un descripteur fixe désigné par la table PAGES.
;   +0  FDB : pointeur vers le flux Vidéotex (FF ... 0)
;   +2  FCB : index page SUITE   ($FF = pas de suite)
;   +3  FCB : index page RETOUR  ($FF = pas de retour)
;   +4  FCB : nombre de choix du menu (0 si page simple)
;   +5  5x  : index cible des choix 1..5 ($FF si absent)
;   +10 7x  : nom / mot-clef (7 octets, majuscules, complété d'espaces)

; ---------- carte Wi-Fi ($F0A0-$F0AF) ----------
NETAT   EQU $F0A0       ; bit 0 : octet reçu ; bit 1 : prête à émettre ; bit 2 : ligne tombée ; bits 4-7 : carte absente
NDONNEE EQU $F0A1

; ---------- cartouche ----------
CARTE   EQU $F048
CARTEC  EQU $F049
CLAVBC  EQU $F047

; ---------- codes ----------
CR      EQU 13
LF      EQU 10
FF      EQU $0C         ; efface l'écran Vidéotex
SEP     EQU $13         ; préfixe des touches de fonction Minitel
ENVOI   EQU $41         ; SEP 'A' : Envoi
RETOUR  EQU $42         ; SEP 'B' : Retour
ANNUL   EQU $45         ; SEP 'E' : Annulation
SOMM    EQU $46         ; SEP 'F' : Sommaire
CORR    EQU $47         ; SEP 'G' : Correction
SUITE   EQU $48         ; SEP 'H' : Suite
RACCR   EQU $43         ; écrit dans NETAT : raccroche et vide

NPAGES  EQU 4           ; nombre de pages de l'arborescence DEMO

        ORG $C100
; --- amorce : le moniteur lit 256 octets, on recopie la cartouche puis « debut » ---
        ORCC #$50               ; pas d'interruptions
        CLRA
        TFR A,DP
        LDS #$BF00
        CLR CARTEC
        CLR CARTE
        LDA #$2C                ; chaque lecture avance d'un octet
        STA CARTEC
        LDA #$3C                ; compteur de la cartouche à zéro
        STA CLAVBC
        LDA #$34
        STA CLAVBC
        LDX #$C100
amorce  LDA CARTE
        STA ,X+
        CMPX #fin
        BNE amorce
        JMP debut

; ---------------------------------------------------------------------------
debut   JSR INIT                ; met la carte en serveur
boucle  JSR ATTEND              ; attend un appel
        BCS boucle              ; carte absente : réessaie
        JSR SESSION             ; sert jusqu'au raccrochage
        BRA boucle

; --- met la carte en serveur : ATE0, ATS0=1 (réponse automatique), AT+CIPSERVER ---
INIT    LDA #RACCR
        STA NETAT
        LDX #MATE
        JSR CHAINE
        JSR ATTOK
        LDX #MATS0
        JSR CHAINE
        JSR ATTOK
        LDX #MSERV
        JSR CHAINE
        JSR ATTOK
        RTS

; --- attend « OK » (lit jusqu'au K). C=1 si carte partie ---
ATTOK   JSR RECOIS
        BCS .r
        CMPA #'K
        BNE ATTOK
.r      RTS

; --- attend un appel : lit jusqu'à CONNECT, consomme la fin de ligne. C=1 si carte partie ---
ATTEND  JSR RECOIS
        BCS .err
        CMPA #'C                ; 'C' de CONNECT ; RING n'en a pas, au repos rien n'arrive
        BNE ATTEND
.c      JSR RECOIS
        BCS .err
        CMPA #LF
        BNE .c
        ANDCC #$FE
        RTS
.err    ORCC #$01
        RTS

; --- sert une session : page d'accueil (0), puis suit l'arborescence ---
SESSION LDA #0
        JSR SHOW                ; page 0 = sommaire
.touche LDA NETAT
        BITA #$F0
        LBNE .fin                ; carte partie
        BITA #4
        LBNE .fin                ; l'appelant a raccroché
        BITA #1
        BEQ .touche             ; pas de touche
        LDA NDONNEE
        CMPA #SEP
        BEQ .fonc
        CMPA #$20               ; touche imprimable : saisie + écho
        BLO .touche
        LBRA .echo
; --- touche de fonction : lit la lettre ---
.fonc   JSR RECOIS
        LBCS .fin
        CMPA #ENVOI
        BEQ .envoi
        CMPA #SUITE
        BEQ .suite
        CMPA #RETOUR
        BEQ .retour
        CMPA #SOMM
        BEQ .somm
        CMPA #CORR
        BEQ .corr
        CMPA #ANNUL
        BEQ .annul
        BRA .touche
.suite  JSR CURREC
        LDA 2,X                 ; index SUITE
        BRA .go
.retour JSR CURREC
        LDA 3,X                 ; index RETOUR
.go     CMPA #$FF
        BEQ .touche
        JSR SHOW
        BRA .touche
.somm   LDA #0
        JSR SHOW
        BRA .touche
.corr   LDA BUFLEN
        BEQ .touche
        DEC BUFLEN
        BRA .touche
.annul  JSR RESETBUF
        BRA .touche
; --- Envoi : valide un numéro de choix ou un mot-clef ---
.envoi  LDA BUFLEN
        BEQ .touche             ; rien saisi
        CMPA #1
        BNE .kw                 ; plusieurs caractères : mot-clef
        LDA BUF
        CMPA #'1
        BLO .kw
        CMPA #'9
        BHI .kw
        SUBA #'0                ; n = numéro du choix (1..9)
        PSHS A
        JSR CURREC              ; X -> descripteur courant
        PULS A
        CMPA 4,X                ; n <= nombre de choix ?
        LBHI .touche
        DECA                    ; n-1
        LEAX 5,X                ; X -> table des choix
        LEAX A,X                ; X -> choix n
        LDA ,X
        CMPA #$FF
        LBEQ .touche
        JSR SHOW
        LBRA .touche
.kw     JSR MATCH               ; cherche le mot-clef dans les noms de pages
        LBCS .touche             ; inconnu : ignore
        JSR SHOW
        LBRA .touche
; --- caractère imprimable : ajoute au tampon (majuscule) et écho ---
.echo   CMPA #'a
        BLO .nomaj
        CMPA #'z
        BHI .nomaj
        SUBA #$20               ; en majuscule
.nomaj  LDB BUFLEN
        CMPB #7
        BHS .sendecho           ; tampon plein : écho seul
        LDX #BUF
        STA B,X
        INC BUFLEN
.sendecho
        JSR ENVOIE
        LBRA .touche
.fin    LDA #RACCR              ; raccroche, prêt pour le prochain appel
        STA NETAT
        RTS

; --- affiche la page d'index A : mémorise, vide le tampon, émet le flux ---
SHOW    STA CURPAGE
        JSR RESETBUF
        JSR CURREC              ; X -> descripteur
        LDX ,X                  ; X -> flux Vidéotex
        JMP CHAINE              ; émet (RTS via CHAINE)

; --- X -> descripteur de la page d'index A ---
RECAT   LDB #2
        MUL                     ; D = index*2
        ADDD #PAGES
        TFR D,X
        LDX ,X                  ; X = adresse du descripteur
        RTS
; --- X -> descripteur de la page courante ---
CURREC  LDA CURPAGE
        BRA RECAT

; --- cherche BUF (7 octets) parmi les noms de pages. C=0 et A=index si trouvé ---
MATCH   CLR MIDX
.ml     LDA MIDX
        JSR RECAT               ; X -> descripteur
        LEAX 10,X               ; X -> nom
        LDY #BUF
        LDB #7
.cmp    LDA ,X+
        CMPA ,Y+
        BNE .no
        DECB
        BNE .cmp
        LDA MIDX                ; trouvé
        ANDCC #$FE
        RTS
.no     INC MIDX
        LDA MIDX
        CMPA #NPAGES
        BLO .ml
        ORCC #$01               ; non trouvé
        RTS

; --- vide le tampon de saisie (7 espaces) ---
RESETBUF
        CLR BUFLEN
        LDX #BUF
        LDA #' '
        LDB #7
.r      STA ,X+
        DECB
        BNE .r
        RTS

; --- envoie l'octet A ; attend que la carte soit prête. C=1 si carte partie ---
ENVOIE  PSHS A
.w      LDA NETAT
        BITA #$F0
        BNE .gone
        BITA #2
        BEQ .w
        PULS A
        STA NDONNEE
        ANDCC #$FE
        RTS
.gone   PULS A
        ORCC #$01
        RTS

; --- envoie la chaîne X (finie par 0). C=1 si carte partie ---
CHAINE  LDA ,X+
        BEQ .ok
        JSR ENVOIE
        BCS .err
        BRA CHAINE
.ok     ANDCC #$FE
        RTS
.err    RTS                     ; C déjà à 1

; --- reçoit un octet dans A ; attend (serveur). C=1 si carte partie ---
RECOIS  LDA NETAT
        BITA #$F0
        BNE .gone
        BITA #1
        BEQ RECOIS
        LDA NDONNEE
        ANDCC #$FE
        RTS
.gone   ORCC #$01
        RTS

; ---------- commandes AT ----------
MATE    FCC "ATE0"
        FCB CR,0
MATS0   FCC "ATS0=1"
        FCB CR,0
MSERV   FCC "AT+CIPSERVER=1,3615"
        FCB CR,0

; ---------- arborescence DEMO ----------
PAGES   FDB REC0,REC1,REC2,REC3

REC0    FDB CONT0
        FCB $FF                 ; suite
        FCB $FF                 ; retour
        FCB 2                   ; 2 choix
        FCB 1,3,$FF,$FF,$FF     ; 1->INFOS, 2->JEUX
        FCC "SOMMAIR"
REC1    FDB CONT1
        FCB 2                   ; suite -> INFOS2
        FCB 0                   ; retour -> sommaire
        FCB 0
        FCB $FF,$FF,$FF,$FF,$FF
        FCC "INFOS  "
REC2    FDB CONT2
        FCB $FF
        FCB 1                   ; retour -> INFOS
        FCB 0
        FCB $FF,$FF,$FF,$FF,$FF
        FCC "INFOS2 "
REC3    FDB CONT3
        FCB $FF
        FCB 0                   ; retour -> sommaire
        FCB 0
        FCB $FF,$FF,$FF,$FF,$FF
        FCC "JEUX   "

; ---------- pages Vidéotex (flux rendu par le client) ----------
CONT0   FCB FF
        FCC "*** SERVEUR SQUALE ***"
        FCB CR,LF,LF
        FCC "1 INFOS"
        FCB CR,LF
        FCC "2 JEUX"
        FCB CR,LF,LF
        FCC "CHOIX + ENVOI"
        FCB 0
CONT1   FCB FF
        FCC "INFOS (1/2)"
        FCB CR,LF,LF
        FCC "SUITE: PAGE 2"
        FCB CR,LF
        FCC "SOMMAIRE: ACCUEIL"
        FCB 0
CONT2   FCB FF
        FCC "INFOS (2/2)"
        FCB CR,LF,LF
        FCC "RETOUR: PAGE 1"
        FCB 0
CONT3   FCB FF
        FCC "JEUX"
        FCB CR,LF,LF
        FCC "SOMMAIRE: ACCUEIL"
        FCB 0

; ---------- variables (en RAM après recopie) ----------
CURPAGE FCB 0
BUFLEN  FCB 0
MIDX    FCB 0
BUF     FCB $20,$20,$20,$20,$20,$20,$20

fin
