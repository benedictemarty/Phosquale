; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Pilote Nano-Réseau en cartouche (épopée E21, étape 8) : du vrai code 6809 qui
; conduit le contrôleur MC6854 du coupleur ($F0B0) pour demander un logiciel à la
; tête de réseau, recevoir la réponse et la ranger en RAM.
;
; Déroulé : lire son numéro de station ($F0B4), émettre une requête de chargement
;   en-tête Nanoréseau  [ destinataire=0 (tête) | mot de contrôle=INIT (0) | expéditeur=station ]
;   suivi du nom du logiciel demandé « JEU ».
; La dernière écriture se fait dans le registre « fin de trame » ($F0B3) : le MC6854
; ajoute le FCS et émet la trame sur le bus. On attend ensuite la réponse : une trame
; d'information porte l'en-tête (3 octets) puis la charge du logiciel ; une trame de
; service (en-tête seul) vaut refus. On saute l'en-tête et on range la charge.
;
; Résultat observable (pour l'essai) : en $0400 la longueur de la charge reçue, puis
; la charge à partir de $0401.

; ---------- MC6854 du coupleur ($F0B0-$F0BF) ----------
SR1     EQU $F0B0       ; lecture : état 1 (bit 0 = octet reçu disponible)
FIFO    EQU $F0B2       ; lecture : FIFO Rx ; écriture : FIFO Tx « suite de trame »
FIFOE   EQU $F0B3       ; écriture : FIFO Tx « fin de trame » (ajoute le FCS et émet)
STAT    EQU $F0B4       ; lecture : numéro de station de ce coupleur
RDA     EQU $01         ; bit « octet reçu disponible » de SR1

; ---------- protocole Nanoréseau ----------
DSTTETE EQU 0           ; destinataire : la tête de réseau (station 0)
CTRINIT EQU 0           ; mot de contrôle : initialisation (demande de chargement)
ENTETE  EQU 3           ; longueur de l'en-tête (dst, mot de contrôle, exp)

; ---------- résultat en RAM ----------
NCHARGE EQU $0400       ; longueur de la charge reçue
RXBUF   EQU $0401       ; charge reçue (octets du logiciel)

; ---------- cartouche ----------
CARTE   EQU $F048
CARTEC  EQU $F049
CLAVBC  EQU $F047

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
debut
; --- émission de la requête de chargement ---
        LDB STAT                ; B = numéro de ma station
        LDA #DSTTETE
        STA FIFO                ; destinataire = tête (0)
        LDA #CTRINIT
        STA FIFO                ; mot de contrôle = initialisation (0)
        STB FIFO                ; expéditeur = ma station
        LDA #'J
        STA FIFO
        LDA #'E
        STA FIFO
        LDA #'U
        STA FIFOE               ; dernier octet du nom : fin de trame -> émission

; --- attente et lecture de la réponse ---
        LDX #RXBUF              ; où ranger la charge
        CLR NCHARGE             ; aucune charge reçue pour l'instant
        LDB #ENTETE             ; octets d'en-tête restant à sauter
        LDY #$FFFF              ; délai de garde (pas de réponse : on renonce)
attend  LDA SR1
        ANDA #RDA
        BNE lire                ; un octet est arrivé
        LEAY -1,Y
        BNE attend
        BRA fini                ; délai dépassé : NCHARGE reste à 0
lire    LDA SR1
        ANDA #RDA
        BEQ fini                ; plus d'octet : fin de la trame
        LDA FIFO                ; lit un octet de la FIFO Rx
        TSTB
        BEQ charge              ; en-tête déjà entièrement sauté
        DECB                    ; un octet d'en-tête de moins
        BRA lire
charge  STA ,X+                 ; range un octet de charge
        INC NCHARGE
        BRA lire
fini    BRA fini                ; terminé : on boucle sur place

; ---------- repère de fin (recopie par l'amorce) ----------
fin
