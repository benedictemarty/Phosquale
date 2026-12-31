; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; NET.SYS : pilote de N:, lecteur 3, en lecture seule. Chaque secteur est un morceau de 256 octets d'une image rangée sur un serveur HTTP,
; demandé à travers la carte Wi-Fi picowifi2ext. Chargé et branché par NET, dans les places que le système laisse libres : voir JOURNAL.md.
        INCLUDE "equ.inc"
        INCLUDE "reseau.inc"
        INCLUDE "construction/places.inc"

        ORG NPILOTE
; Entrées qui remplacent celles de DE00 ; tout ce qui n'est pas le lecteur 3 va au système. Elles doivent rester en C7xx : GETFIL y reconnaît N:
HLIT    BSR ESTN
        BEQ NLIRE
        JMP DLIT
HECR    BSR ESTN
        BEQ .prot
        JMP DECR
.prot   LDB #$40        ; protégé contre l'écriture
        RTS
HUNITE  LDA FLECT,X
        CMPA #3
        BEQ .n
        JMP DUNITE
.n      STA UNITE
        CLRB
        RTS
HPIST0  LDA FLECT,X
        CMPA #3
        BEQ HUNITE.n    ; après une erreur, RATE a déjà raccroché : la lecture suivante rappellera
        JMP DPIST0
ESTN    PSHS A
        LDA UNITE
        CMPA #3
        PULS A,PC

; Lit piste A, secteur B vers X. C = 1 : serveur injoignable
NLIRE   PSHS A,B,X,Y
        STS NPILE
        LDB NPARP
        MUL
        ADDB 1,S
        ADCA #0
        SUBD #1
        STD NRANG
        LDA NETAT
        BITA #4         ; plus de ligne ?
        BEQ .ligne
        JSR APPEL
.ligne  LDA #$14
        STA NFAUTE
        LDX #NCHEMIN
        JSR CHAINE
        LDX #SHOTE
        JSR CHAINE
        LDX #NHOTE
        JSR CHAINE
        LDX #SPLAGE
        JSR CHAINE
        CLRB
        JSR NOMBRE8
        LDA #'-
        JSR ENVOIE
        LDB #$FF
        JSR NOMBRE8
        LDX #SFIN
        JSR CHAINE
.esp    JSR RECOIS      ; « HTTP/1.1 206 ... »
        CMPA #$20
        BNE .esp
        LDX #S206
.code   LDA ,X+
        BEQ .tetes
        PSHS A
        JSR RECOIS
        CMPA ,S+
        BNE RATE
        BRA .code
.tetes  LDY #4096       ; des en-têtes sans fin ne doivent pas bloquer
.pleine LDB #1
.car    LEAY -1,Y
        BEQ RATE
        JSR RECOIS
        CMPA #CR
        BEQ .car
        CMPA #LF
        BNE .pleine
        DECB
        BEQ .car        ; fin d'une ligne : la suivante est vide jusqu'ici
        LDX 2,S
        CLRB
.oct    JSR RECOIS
        STA ,X+
        DECB
        BNE .oct
        LDD ,S
        CMPD #3
        BNE .bon
        LDX 2,S         ; SIR : secteurs par piste
        LDA 39,X
        STA NPARP
.bon    CLRB
        LEAS 2,S
        PULS X,Y,PC

; Abandon, d'où que ce soit
RATE    LDS NPILE
        LDA #$43
        STA NETAT
        LDB NFAUTE      ; $21 donne $10 et C = 1, $14 donne $0A et C = 0
        LSRB
        LEAS 2,S
        PULS X,Y,PC

SPLAGE  FCB CR,LF
        FCC "Range: bytes=",0

        ORG $CC42
; Envoie le texte X, fini par 0 ; garde B
CHAINE  LDA ,X+
        BEQ .r
        JSR ENVOIE
        BRA CHAINE
.r      RTS

        ORG NHAUT
; Envoie A ; garde B, X, Y
ENVOIE  PSHS A,X        ; X mène toujours au-delà de C700 : une seconde d'attente au moins
.a      LDA NETAT
        BITA #2
        BNE .ok
        LEAX -1,X
        BNE .a
        BRA RECOIS.non
.ok     PULS A,X
        STA NDONNEE
        RTS

; A = octet reçu, attendu onze secondes au plus ; garde B, X, Y
RECOIS  PSHS B,X
        LDB #8
.a      LDA NETAT
        BITA #$F0       ; plus de carte
        BNE .non
        BITA #1
        BNE .ok
        BITA NFAUTE     ; ligne coupée, sauf pendant l'appel
        BNE .non
        LEAX -1,X
        BNE .a
        DECB
        BNE .a
.non    JMP RATE
.ok     LDA NDONNEE
        PULS B,X,PC

        ORG $D721
; Appelle le serveur. Tout échec ici : lecteur absent
APPEL   LDA #$21
        STA NFAUTE
        LDA #$43
        STA NETAT
        LDX #SATE
        JSR CHAINE
.k      JSR RECOIS      ; « OK »
        CMPA #'K
        BNE .k
        LDX #SATDT
        JSR CHAINE
        LDX #NHOTE
        JSR CHAINE
        LDA #CR
        JMP APPELB
SATE    FCC "ATE0",CR,0

        ORG $DFE7
APPELB  JSR ENVOIE
.l      JSR RECOIS
        CMPA #'A
        BLO .l
        CMPA #'C        ; CONNECT ; sinon NO CARRIER, ERROR
        BNE .non
        JMP APPELC
.non    JMP RATE

        ORG $DDE6
APPELC  JSR RECOIS
        CMPA #LF
        BNE APPELC
        RTS
SFIN    FCB CR,LF,CR,LF,0

        ORG $D417
; Envoie NRANG x 256 + B, huit chiffres
NOMBRE8 PSHS B
        LDD NRANG
        PSHS A,B
        LDD #0
        STD NBCD
        STD NBCD+2
        LDY #24
        JMP NOMB2
S206    FCC "206",0

        ORG $DD88
NOMB2   ASL 2,S
        ROL 1,S
        ROL ,S
        LDX #NBCD+4
        LDB #4
.c      LDA ,-X
        ADCA ,X
        DAA
        STA ,X
        DECB
        BNE .c
        JMP NOMB3

        ORG NSUITE
NOMB3   LEAY -1,Y
        LBNE NOMB2
        LEAS 3,S
        LDB #4          ; X = NBCD
.d      LDA ,X
        LSRA
        LSRA
        LSRA
        LSRA
        BSR CHIFFRE
        LDA ,X+
        BSR CHIFFRE
        DECB
        BNE .d
        RTS
CHIFFRE ANDA #$0F
        ORA #'0
        JMP ENVOIE

        ORG $C700       ; C719 et C71B doivent rester nuls
SHOTE   FCC " HTTP/1.1",CR,LF,"Host: ",0
SATDT   FCC "ATDT ",0
