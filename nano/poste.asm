; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Pilote station du Nano-Réseau (épopée E21, étape 3), en cartouche.
; Démonstration « poste écho » : le poste lit une trame venue du maître et la
; renvoie à son expéditeur. Elle montre comment le 6809 conduit le coupleur
; Nano-Réseau (F0B0-F0BF) : attendre un octet reçu, lire l'en-tête d'une trame,
; lire la charge, puis émettre une trame en respectant la place disponible.
;
; Trame (voir le projet NanoReseau) : en-tête de 5 octets
;   [dst] [src] [type] [long_h] [long_b]  puis la charge.
; Le maître fait autorité sur src ; un poste peut donc laisser src = 0.

; ---------- coupleur Nano-Réseau ($F0B0-$F0BF) ----------
NETAT   EQU $F0B0       ; lecture : état ; écriture : commande
NDON    EQU $F0B1       ; octet reçu (lecture) / émis (écriture)
NSIG    EQU $F0B2       ; signature, $4E
NRECU   EQU 1           ; bit 0 de l'état : un octet est arrivé
NLIBRE  EQU 2           ; bit 1 : place pour émettre
SIGN    EQU $4E         ; « N »
TDON    EQU 2           ; type DONNEES

; ---------- cartouche ----------
CARTE   EQU $F048
CARTEC  EQU $F049
CLAVBC  EQU $F047

; ---------- page directe (DP = 0) ----------
RDST    EQU $10
RSRC    EQU $11
RTYPE   EQU $12
RLH     EQU $13
RLB     EQU $14
RBUF    EQU $4000       ; tampon de charge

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
debut   LDA NSIG
        CMPA #SIGN
        BEQ boucle
nocarte BRA nocarte             ; pas de coupleur : on s'arrête là
boucle  JSR LIRE                ; une trame reçue
        JSR ECHO                ; renvoyée à l'expéditeur
        BRA boucle

; --- lit un octet reçu (attend NRECU) ---
RECOIS  LDA NETAT
        BITA #NRECU
        BEQ RECOIS
        LDA NDON
        RTS

; --- émet l'octet de A (attend NLIBRE) ---
ENVOIE  PSHS A
.w      LDA NETAT
        BITA #NLIBRE
        BEQ .w
        PULS A
        STA NDON
        RTS

; --- lit une trame : en-tête dans RDST..RLB, charge dans RBUF ---
LIRE    JSR RECOIS
        STA RDST
        JSR RECOIS
        STA RSRC
        JSR RECOIS
        STA RTYPE
        JSR RECOIS
        STA RLH
        JSR RECOIS
        STA RLB
        LDA RLH
        LDB RLB                 ; D = longueur de la charge
        TFR D,Y
        LDX #RBUF
.l      CMPY #0
        BEQ .f
        JSR RECOIS
        STA ,X+
        LEAY -1,Y
        BRA .l
.f      RTS

; --- renvoie la trame à son expéditeur (dst = src reçu, src = 0) ---
ECHO    LDA RSRC
        JSR ENVOIE              ; dst = expéditeur
        CLRA
        JSR ENVOIE              ; src = 0, réécrit par le maître
        LDA RTYPE
        JSR ENVOIE
        LDA RLH
        JSR ENVOIE
        LDA RLB
        JSR ENVOIE
        LDA RLH
        LDB RLB
        TFR D,Y
        LDX #RBUF
.e      CMPY #0
        BEQ .f
        LDA ,X+
        JSR ENVOIE
        LEAY -1,Y
        BRA .e
.f      RTS

fin     EQU *
