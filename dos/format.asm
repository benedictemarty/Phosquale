; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; FORMAT lecteur[,nom][,numéro] : disquette neuve, 40 pistes et 2 faces, piste 0 en simple densité, les autres en double.
; La place libre est chaînée par le formatage lui-même. L'image des pistes occupe la mémoire des programmes, de 0100 à 1BFF.
        INCLUDE "equ.inc"
IMAGE   EQU $0100       ; image d'une piste, une face
SECTEUR EQU $1B00
DERPISTE EQU 39
PARPISTE EQU 32
PARPIS0 EQU 20

        ORG $C100
FORMAT  BRA DEPART
        FCB 1
ORIGINE FCB 0           ; lecteur d'où vient la commande
LECT    FCB 0
PIST    FCB 0           ; piste et face en cours
FACE    FCB 0
BONNE   FCB 0           ; dernière piste bonne, 0 : aucune
TETE    FDB 0           ; place libre
LIBRES  FDB 0
MAUV    FDB 0           ; nombre de pistes mauvaises
NUMERO  FDB 1
VOLUME  FCC "SANSNOM",0,0,0,0

DEPART  LDA FCBSYS+FLECT
        STA ORIGINE
        JSR INDEC
        LBCS SYNTAXE
        TSTB
        LBEQ SYNTAXE
        CMPX #3
        LBHI SYNTAXE
        TFR X,D
        STB LECT
        JSR FINLIG
        BEQ .lu
        LDA [PTR]
        CMPA #'9
        BLS .num
        LDX #VOLUME
        LDB #11
.z      CLR ,X+
        DECB
        BNE .z
        LDX #VOLUME
        LDB #11
.c      JSR NXTCH
        BCC .met
        CMPA #'-
        BEQ .met
        CMPA #'_
        BNE .sep
.met    CMPA #'a
        BLO .maj
        SUBA #$20
.maj    TSTB
        LBEQ SYNTAXE
        STA ,X+
        DECB
        BRA .c
.sep    JSR FINLIG
        BEQ .lu
        LDA CAR
        CMPA #',
        BEQ .num
        CMPA #$20
        LBNE SYNTAXE
.num    JSR INDEC
        LBCS SYNTAXE
        TSTB
        LBEQ SYNTAXE
        STX NUMERO
        JSR FINLIG
        LBNE SYNTAXE
.lu     LDX #FCBSYS
        LDA LECT
        STA FLECT,X
        CMPA ORIGINE
        BNE .choix
        LDX #MORIG
.refus  JSR PSTRNG
        JMP ARRETE
.choix  JSR DCHOIX
        BNE .absent
        LDA LECT
        LDB #$80        ; bit 7 : dit le type sans changer la densité
        SWI
        FCB MUNITE
        LDX #FCBSYS
        CMPA #1         ; ni cartouche, ni unité sans pilote
        BEQ .vol
.absent LDB #16
        STB FERR,X
        JMP ECHEC

.vol    LDA #16         ; volume qui va disparaître
        JSR APPELLE
        BEQ .montre
        LDX #MAUCUN
        JSR PSTRNG
        BRA .q
.montre LDX #MVOL
        JSR PSTRNG
        LDX #FCBSYS+FTAMP+16
        LDB #11
.v      LDA ,X+
        CMPA #$20
        BLO .vn
        JSR PUTCHR
        DECB
        BNE .v
.vn     LDX #MNUM
        JSR DIRE
        LDX #FCBSYS+FTAMP+27
        CLRB
        JSR OUTDEC
.q      LDX #Q1
        JSR PSTRNG
        LDA LECT
        ADDA #'0
        JSR PUTCHR
        LDX #Q1B
        JSR DIRE
        JSR GETCHR
        ANDA #$DF
        CMPA #'O
        BNE .non
        LDX #Q2
        JSR PSTRNG
        LDY #MOTCLE     ; mot lu touche par touche : la suite de la ligne de commande reste en place
        CLR ,-S
.k      JSR GETCHR
        CMPA #CR
        BEQ .kfin
        ANDA #$DF
        CMPA ,Y+
        BEQ .k
        LDY #MOTCLE+6   ; faute : aller au bout de ce qui est tapé
        INC ,S
        BRA .k
.kfin   LDA ,S+
        BNE .non
        CMPY #MOTCLE+6
        BEQ .va
.non    LDX #MRIEN
        LBRA .refus

.va     JSR PCRLF

PISTES  JSR UNEPISTE
        BNE .faute
.reussie LDA PIST
        BEQ .suite
        LDX LIBRES
        LEAX PARPISTE,X
        STX LIBRES
        LDB BONNE
        BNE .relie
        LDB #1          ; première piste bonne : tête de la place libre
        STD TETE
        BRA .bonne
.relie  INCB
        CMPB PIST
        BEQ .bonne      ; la précédente est bonne : le formatage l'a déjà reliée
        LDB #1
        JSR RELIE
.bonne  LDA PIST
        STA BONNE
.suite  LDA #'.
        BRA .p
.faute  BITB #$40
        LBNE .prot
        LDA PIST
        LBEQ ZERO0
        LDA BONNE
        BNE .mauv
        LDA LECT        ; pas encore de piste bonne : la densité en cours est peut-être la simple
        LDB #1
        SWI
        FCB MUNITE
        JSR UNEPISTE
        BEQ .reussie
.mauv   LDX MAUV
        LEAX 1,X
        STX MAUV
        LDA #'X
.p      JSR PUTCHR
        INC PIST
        LDA PIST
        CMPA #DERPISTE
        BLS PISTES
        LDA BONNE
        BEQ .amorce
        CMPA #DERPISTE
        BEQ .amorce
        CLRA            ; les dernières sont mauvaises : fin de la chaîne
        CLRB
        JSR RELIE
.amorce LDX #AMORCE
        LDD #1
        JSR ECRISEC
        JSR VIDESEC
        LDX #VOLUME
        LDY #SECTEUR+16
        LDB #11
.n      LDA ,X+
        STA ,Y+
        DECB
        BNE .n
        LDD NUMERO
        STD SECTEUR+27
        LDD TETE
        STD SECTEUR+29
        BEQ .date
        LDA BONNE
        LDB #PARPISTE
        STD SECTEUR+31
.date   LDD LIBRES
        STD SECTEUR+33
        LDD DATMOIS
        STD SECTEUR+35
        LDA DATAN
        STA SECTEUR+37
        LDD #DERPISTE*256+PARPISTE
        STD SECTEUR+38
        LDX #SECTEUR
        LDD #3
        BSR ECRISEC
        LDD MAUV
        BEQ .fin
        JSR PCRLF
        LDX #MAUV
        CLRB
        JSR OUTDEC
        LDX #MMAUV
        JSR DIRE
.fin    LDX #MFAIT
        JSR PSTRNG
        LDX #LIBRES
        CLRB
        JSR OUTDEC
        LDX #MLIB
        JSR DIRE
        JMP WARMS
.prot   LDA #11
        STA ERREUR
        LDX #MPROT
        JSR PSTRNG
        JMP ARRETE
FAUTE   LDX #FCBSYS
        STB FERR,X
        JMP ECHEC
ZERO0   LDX #MZERO
        JSR PSTRNG
        JMP ARRETE

; Le dernier secteur de la dernière piste bonne mène à l'adresse D
RELIE   PSHS A,B
        BSR VIDESEC
        PULS A,B
        STD SECTEUR
        LDX #SECTEUR
        LDA BONNE
        LDB #PARPISTE
; Écrit le secteur D depuis X et le vérifie
ECRISEC JSR DECRIRE
        BNE .faux
        JSR DVERIF
        BNE .faux
        RTS
.faux   LDB #10
        BRA FAUTE

VIDESEC LDX #SECTEUR
        CLRB
.b      CLR ,X+
        DECB
        BNE .b
        RTS

; Formate les deux faces de la piste PIST, puis relit tous ses secteurs. Z = 1 si tout est bon, sinon B = état du contrôleur
UNEPISTE CLR FACE
.f      BSR FAITIMAGE
        JSR FAITIMAGE.numero ; U est au bout de l'ordre : B = secteurs des faces d'avant
        INCB            ; premier secteur de la face : le moniteur d'origine la choisit d'après lui
        LDX #IMAGE
        LDA PIST
        SWI
        FCB MPISTE
        BNE .r
        INC FACE
        LDA FACE
        CMPA #2
        BNE .f
        LDB #1
.s      PSHS B
        LDA PIST
        LDX #SECTEUR
        SWI
        FCB MSECT
        PULS A
        BNE .r
        LDB #PARPISTE
        TST PIST
        BNE .n
        LDB #PARPIS0
.n      PSHS B
        TFR A,B
        INCB
        CMPB ,S+
        BLS .s
        CLRB
.r      RTS

; Image d'une face, d'après les tables : nombre et valeur ; nombre nul : 1 identification, 2 données, 3 fin du secteur
FAITIMAGE LDX #IMAGE
        LDU #ORDRE16
        LDD #$3C4E
        TST PIST
        BNE .deb
        LDU #ORDRE10
        LDB #$FF
.deb    BSR REPETE
.sect   LDY #TABDD
        TST PIST
        BNE .elem
        LDY #TABSD
.elem   LDD ,Y++
        TSTA
        BEQ .code
        BSR REPETE
        BRA .elem
.code   DECB
        BEQ .ident
        DECB
        BEQ .donnees
        LDA ,U          ; fin du secteur : en reste-t-il ?
        BNE .sect
        LDA #$4E        ; intervalle final, plus long que la piste
        LDY #IMAGE+6500
        TST PIST
        BNE .bout
        LDA #$FF
        LDY #IMAGE+3300
.bout   PSHS Y
.b      STA ,X+
        CMPX ,S
        BNE .b
        PULS Y,PC
.ident  LDA PIST
        LDB FACE
        STD ,X++
        BSR .numero
        STB ,X+
        LDA #1          ; 256 octets
        STA ,X+
        BRA .elem
.donnees BSR .numero
        LEAU 1,U
        BSR LIEN
        STD ,X++
        LDD #$FE00
        BSR REPETE
        BRA .elem
; B = numéro du secteur en U
.numero LDB ,U
        TST FACE
        BEQ .r
        ADDB #16
        TST PIST
        BNE .r
        SUBB #6         ; dix secteurs par face en piste 0
.r      RTS

; A octets B vers X
REPETE  STB ,X+
        DECA
        BNE REPETE
        RTS

; D = adresse qui suit le secteur B de la piste en cours
LIEN    LDA PIST
        BEQ .zero
        INCB
        CMPB #PARPISTE
        BLS .r
        LDB #1
        INCA
        CMPA #DERPISTE
        BLS .r
        BRA .nul
.zero   CMPB #5         ; amorçage, SIR et secteur 4 : hors du répertoire
        BLO .nul
        INCB
        CMPB #PARPIS0
        BLS .r
.nul    CLRA
        CLRB
.r      RTS

TABDD   FCB 12,0,3,$F5,1,$FE,0,1,1,$F7,22,$4E,12,0,3,$F5,1,$FB,0,2,1,$F7,54,$4E,0,3
TABSD   FCB 6,0,1,$FE,0,1,1,$F7,11,$FF,6,0,1,$FB,0,2,1,$F7,16,$FF,0,3
ORDRE16 FCB 1,14,11,8,5,2,15,12,9,6,3,16,13,10,7,4,0
ORDRE10 FCB 1,8,5,2,9,6,3,10,7,4,0

MORIG   FCC "LECTEUR DE LA COMMANDE : REFUSE",FIN
MAUCUN  FCC "PAS DE VOLUME LISIBLE",FIN
MVOL    FCC "VOLUME ACTUEL : ",FIN
MNUM    FCC "  NUMERO ",FIN
Q1      FCC "TOUT EFFACER SUR LE LECTEUR ",FIN
Q1B     FCC " (O/N) ? ",FIN
Q2      FCC "TAPEZ FORMAT : ",FIN
MOTCLE  FCC "FORMAT",FIN
MRIEN   FCC "RIEN N'EST FAIT",FIN
MZERO   FCC "PISTE 0 MAUVAISE",FIN
MPROT   FCC "DISQUETTE PROTEGEE OU ABSENTE",FIN
MMAUV   FCC " PISTE(S) MAUVAISE(S)",FIN
MFAIT   FCC "FORMATE, ",FIN
MLIB    FCC " SECTEUR(S) LIBRE(S)",FIN
        INCLUDE "commun.inc"
AMORCE
        INCLUDE "construction/amorce.inc"
