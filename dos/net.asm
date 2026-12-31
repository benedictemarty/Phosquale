; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; NET [hôte[:port]/chemin] : branche N:, lecteur 3, sur une image de disquette rangée sur un serveur. NET OFF : le débranche.
        INCLUDE "equ.inc"
        INCLUDE "reseau.inc"
        INCLUDE "construction/places.inc"
        INCLUDE "construction/entrees.inc"

        ORG $C100
NET     BRA DEPART
        FCB 1
FICHIER FCC "NET",0,0,0,0,0,"SYS"

DEPART  LDD NSIGNE      ; un autre système, ou une autre version : ne toucher à rien
        CMPD #$5351
        BNE .autre
        LDA NSIGNE+2
        CMPA #1
        BNE .autre
        LDX DLIRE+1     ; adresses de ce système, ou déjà celles du pilote
        CMPX #DLIT
        BEQ .ligne
        CMPX #HLIT
        BEQ .ligne
.autre  LDX #MAUTRE
        JMP REFUS

; La ligne est lue ici telle quelle : une adresse contient « : », qui sépare les commandes
.ligne  LDX PTR
        LDA #CR         ; tout le reste de la ligne est pour NET
        PSHS X
.fin    CMPA ,X+
        BNE .fin
        LEAX -1,X
        STX PTR
        CLR DERNSEP
        PULS X
.b      LDA ,X+
        CMPA #$20
        BEQ .b
        CMPA #',
        BEQ .b
        LEAX -1,X
        CMPA #CR
        BNE .donnee
        LDA DLIRE+1     ; rien : l'adresse en service, sinon celle de départ
        CMPA #$C7
        BNE .depart
        LDX #NHOTE
        LDY #HOTE
        JSR COPIE
        LDX #NCHEMIN
        LDY #CHEMIN
        JSR COPIE
        BRA .pret
.depart LDX #DEFAUT
.donnee JSR ESTOFF
        LBEQ ARRET3
        JSR ADRES
        BCC .pret
        LDX #MADR
        JMP REFUS

.pret   LDY #0          ; carte : elle démarre en même temps que le Squale
.c      LDD NCARTE
        CMPD #$5001
        BEQ .carte
        LEAY -1,Y
        BNE .c
        LDX #MCARTE
        JMP REFUS

.carte  JSR DEBRAN
        LDX #FICHIER
        LDY #FCBSYS+FNOM
        LDB #11
.n      LDA ,X+
        STA ,Y+
        DECB
        BNE .n
        LDX #FCBSYS
        LDA LSYS
        STA FLECT,X
        LDA #1
        JSR APPELLE
        LBNE ECHEC
        JSR LOAD
        LDX #HOTE
        LDY #NHOTE
        JSR COPIE
        LDX #CHEMIN
        LDY #NCHEMIN
        JSR COPIE
        CLR NPARP
        LDA #$FF
        STA DENS+3
        LDX #TABLE      ; brancher
        JSR POSE
        LDX #FCBSYS
        LDA #3
        STA FLECT,X
        LDA #16
        JSR APPELLE
        BNE .rate
        LDA FTAMP+39,X
        BEQ .image
        LDA FTAMP+38,X
        BEQ .image
        LDX #MVOL
        JSR PSTRNG
        LDX #FCBSYS+FTAMP+16
        LDB #11
.v      LDA ,X+
        CMPA #$20
        BLO .dit
        JSR PUTCHR
        DECB
        BNE .v
.dit    JMP WARMS
.image  LDX #MIMAGE
        BRA .ote
.rate   LDX #MSERV
        CMPB #16
        BEQ .ote
        LDX #MIMAGE
.ote    PSHS X
        JSR DEBRAN
        PULS X
REFUS   JSR PSTRNG
        JMP ARRETE

; Copie un texte X vers Y, zéro compris
COPIE   LDA ,X+
        STA ,Y+
        BNE COPIE
        RTS

; X mène-t-il à OFF, seul ? Z = 1 si oui ; garde X
ESTOFF  PSHS X
        LDY #OFF
.b      LDB ,Y+
        BEQ .fin
        LDA ,X+
        ANDA #$DF
        PSHS B
        CMPA ,S+
        BEQ .b
.r      PULS X,PC
.fin    LDA ,X
        CMPA #$20
        BEQ .r
        CMPA #CR
        PULS X,PC
OFF     FCC "OFF",0

ARRET3  JSR DEBRAN
        LDX #MOFF
        JSR PSTRNG
        JMP WARMS

; Remet les entrées du système ; les lecteurs de travail et des commandes ne peuvent plus être N:
DEBRAN  LDX DLIRE+1
        CMPX #HLIT
        BNE .r
        LDX #ORIGINE
        BSR POSE
        LDA #$43        ; raccroche
        STA NETAT
        LDA #3
        CMPA LSYS
        BNE .t
        CLR LSYS
.t      CMPA LTRAV
        BNE .r
        CLR LTRAV
.r      RTS

; Pose cinq adresses, table X, dans les JMP de DE00 à DE12
POSE    LDY #PLACES
.b      LDU ,Y++
        BEQ .r
        LDD ,X++
        STD ,U
        BRA .b
.r      RTS
PLACES  FDB DLIRE+1,DECRIRE+1,DRETOUR+1,DCHOIX+1,DPRET+1,DPRET+4,0
TABLE   FDB HLIT,HECR,HPIST0,HUNITE,HUNITE,HUNITE
ORIGINE FDB DLIT,DECR,DPIST0,DUNITE,DPRETE,DPRETE

; Adresse en X, [http://]hôte[:port]/chemin, vers HOTE et CHEMIN ; sans port : 80. C = 1 si elle est fausse
ADRES   LDY #HTTP
        PSHS X
.h      LDB ,Y+
        BEQ .avec
        LDA ,X+
        CMPA #'A
        BLO .cmp
        ORA #$20
.cmp    PSHS B
        CMPA ,S+
        BEQ .h
        PULS X          ; pas de http:// devant
        BRA .hote
.avec   LEAS 2,S
.hote   LDY #HOTE
        CLR PORT
        LDB #LHOTE-4    ; garder la place de « :80 »
.a      LDA ,X+
        CMPA #'/
        BEQ .chem
        CMPA #$20
        BLS .faux
        CMPA #':
        BNE .met
        INC PORT
.met    STA ,Y+
        DECB
        BNE .a
.faux   ORCC #1
        RTS
.chem   CMPB #LHOTE-4
        BEQ .faux
        TST PORT
        BNE .avecp
        LDD #$3A38      ; :80
        STD ,Y++
        LDA #'0
        STA ,Y+
.avecp  CLR ,Y
        LDY #CHEMIN
        LDU #$4745      ; « GET »
        STU ,Y++
        LDU #$5420
        STU ,Y++
        LDB #LCHEMIN-5
.p      STA ,Y+         ; d'abord le « / »
        LDA ,X+
        CMPA #$20
        BLS .bout
        DECB
        BNE .p
        BRA .faux
.bout   CLR ,Y
        ANDCC #$FE
        RTS
HTTP    FCC "http://",0
PORT    FCB 0
        INCLUDE "commun.inc"

DEFAUT  FCC "prophet.3617.fr:8998/files/n-squale/2",CR
MVOL    FCC "N: ",FIN
MOFF    FCC "N: DEBRANCHE",FIN
MAUTRE  FCC "NET N'EST PAS DE CETTE VERSION DE SQLDOS",FIN
MADR    FCC "ADRESSE ATTENDUE : HOTE[:PORT]/CHEMIN",FIN
MCARTE  FCC "PAS DE CARTE WI-FI",FIN
MSERV   FCC "SERVEUR INJOIGNABLE",FIN
MIMAGE  FCC "PAS D'IMAGE DE DISQUETTE A CETTE ADRESSE",FIN
HOTE    RMB LHOTE
CHEMIN  RMB LCHEMIN
