; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Serveur Vidéotex minimal par la carte Wi-Fi picowifi2ext (épopée E20, étape 2).
; Décroche un appel entrant, envoie des pages, lit les touches de fonction.
; Le rendu (mosaïques, couleurs) est à la charge du client appelant : le serveur
; ne produit que le flux de codes.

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
ENVOI   EQU $41         ; SEP 'A' : touche Envoi
SOMM    EQU $46         ; SEP 'F' : touche Sommaire
RACCR   EQU $43         ; écrit dans NETAT : raccroche et vide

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

; --- sert une session : page d'accueil, puis suit les touches jusqu'au raccrochage ---
SESSION LDX #PAGE1
        JSR CHAINE
.touche LDA NETAT
        BITA #$F0
        BNE .fin                ; carte partie
        BITA #4
        BNE .fin                ; l'appelant a raccroché
        BITA #1
        BEQ .touche             ; pas de touche
        LDA NDONNEE
        CMPA #SEP
        BEQ .fonc
        CMPA #$20               ; touche imprimable : écho
        BLO .touche
        JSR ENVOIE
        BRA .touche
.fonc   JSR RECOIS              ; lettre de la touche de fonction
        BCS .fin
        CMPA #ENVOI
        BEQ .p2
        CMPA #SOMM
        BEQ .p1
        BRA .touche
.p2     LDX #PAGE2
        JSR CHAINE
        BRA .touche
.p1     LDX #PAGE1
        JSR CHAINE
        BRA .touche
.fin    LDA #RACCR              ; raccroche, prêt pour le prochain appel
        STA NETAT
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

; ---------- pages Vidéotex (flux rendu par le client) ----------
PAGE1   FCB FF
        FCC "*** SERVEUR SQUALE ***"
        FCB CR,LF,LF
        FCC "ENVOI: PAGE SUIVANTE"
        FCB CR,LF
        FCC "SOMMAIRE: ACCUEIL"
        FCB 0
PAGE2   FCB FF
        FCC "--- PAGE 2 ---"
        FCB CR,LF,LF
        FCC "SOMMAIRE POUR REVENIR"
        FCB 0

fin
