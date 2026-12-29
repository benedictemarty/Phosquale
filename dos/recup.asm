; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; RECUP lecteur : rend à la place libre les secteurs qui ne sont ni libres, ni dans un fichier. Une place libre abîmée est refaite.
; Tout est lu avant d'écrire ; un seul fichier abîmé, et rien n'est fait. La carte des secteurs et un FCB occupent la mémoire des
; programmes, de 0100 à 043F.
        INCLUDE "equ.inc"
OUVERTS EQU $D409       ; premier FCB ouvert
CARTE   EQU $0100       ; un bit par secteur, à partir de la piste 1
LCARTE  EQU 512
FCB2    EQU $0300
SEC2    EQU FCB2+FTAMP

        ORG $C100
RECUP   BRA DEPART
        FCB 1
ADR     FDB 0           ; secteur en cours
PREC    FDB 0           ; le précédent
NB      FDB 0           ; chaîne à suivre : nombre de secteurs,
BOUT    FDB 0           ;   dernier,
VUS     FDB 0           ;   secteurs marqués
REP     FDB 0           ; secteur du répertoire en cours
PERDUS  FDB 0
RENDUS  FDB 0
SUIV    FDB 0           ; tête de la chaîne des secteurs rendus
DERN    FDB 0           ; son dernier secteur
REFAIRE FCB 0           ; non nul : place libre abîmée
; Octets 16 à 39 du SIR, tel qu'il était
VOLUME  RMB 13
TETE    RMB 2
QUEUE   RMB 2
LIBRES  RMB 2
        RMB 3
DERPIST RMB 1
PARPIST RMB 1

DEPART  LDX OUVERTS     ; appelée par un programme qui a des fichiers ouverts : la place libre n'est pas à jour
        BEQ .seule
        LDB #2
        BRA FAUTE
.seule  JSR INDEC
        LBCS SYNTAXE
        TSTB
        LBEQ SYNTAXE
        CMPX #3
        LBHI SYNTAXE
        TFR X,D
        STB FCBSYS+FLECT
        STB FCB2+FLECT
        JSR FINLIG
        LBNE SYNTAXE
        LDX #FCBSYS
        LDA #16
        JSR APPELLE
        LBNE ECHEC
        LEAX FTAMP+16,X
        LDY #VOLUME
.c      LDA ,X+
        STA ,Y+
        CMPY #VOLUME+24
        BNE .c
        LDA DERPIST
        LDB PARPIST
        MUL
        BEQ .taille
        CMPD #8*LCARTE
        BLS .zero
.taille LDX #MTAILLE
        JSR PSTRNG
        JMP ARRETE
.zero   LDX #MLECT
        JSR PSTRNG
        LDX #CARTE
.z      CLR ,X+
        CMPX #CARTE+LCARTE
        BNE .z
        BRA FICHIERS

FAUTE   LDX #FCBSYS
        STB FERR,X
        JMP ECHEC

; Marque les secteurs du répertoire et de chaque fichier
FICHIERS LDX #FCBSYS
        LDA #6
        JSR APPELLE
        LBNE ECHEC
.e      LDX #FCBSYS
        LDA #7
        JSR APPELLE
        BEQ .la
        CMPB #8
        BEQ LIBRE
        JMP ECHEC
.la     LDD FREP,X
        CMPD REP
        BEQ .vu
        STD REP
        TSTA
        BEQ .vu         ; la piste 0 n'est pas dans la carte
        JSR MARQUE
        LDB #25
        BCS FAUTE
.vu     LDX #FCBSYS
        LDA FNOM,X
        BEQ .e          ; jamais servie : le répertoire peut continuer
        BMI .e
        LDD FDEB,X
        STD ADR
        LDD FFIN,X
        STD BOUT
        LDD FTAIL,X
        STD NB
        BEQ .vide
        JSR SUIVRE
        BCS .abime
.vide   LDD ADR         ; vide, ou fini : plus de suivant
        BEQ .e
.abime  LDX #FCBSYS
        JSR ECRNOM
        LDX #MABIME
        JSR DIRE
RIEN    LDX #MRIEN
        JSR PSTRNG
        JMP ARRETE

; La place libre. Abîmée : ses secteurs sont démarqués, donc comptés comme perdus
LIBRE   LDD LIBRES
        STD NB
        BEQ COMPTE
        LDD TETE
        STD ADR
        LDD QUEUE
        STD BOUT
        JSR SUIVRE
        BCC COMPTE
        INC REFAIRE
        LDD TETE
.b      STD ADR
        LDX VUS
        BEQ COMPTE
        LEAX -1,X
        STX VUS
        LDD ADR
        JSR CASE
        EORA ,X
        STA ,X
        LDD ADR
        JSR LIRE        ; seul le dernier peut être illisible
        LDD SEC2
        BRA .b

COMPTE  LDD #$0101
.b      STD ADR
        JSR CASE
        BITA ,X
        BNE .pris
        LDX PERDUS
        LEAX 1,X
        STX PERDUS
.pris   LDD ADR
        INCB
        CMPB PARPIST
        BLS .b
        LDB #1
        INCA
        CMPA DERPIST
        BLS .b
        LDX #MREFAIRE
        TST REFAIRE
        BNE .dit
        LDD PERDUS
        BNE .q
        LDX #MAUCUN
        JSR PSTRNG
        JMP WARMS
.dit    JSR PSTRNG
.q      JSR PCRLF
        LDX #PERDUS
        CLRB
        JSR OUTDEC
        LDX #MQUEST
        JSR DIRE
        JSR GETCHR
        ANDA #$DF
        CMPA #'O
        LBNE RIEN
        JSR MEMESIR
        TST REFAIRE
        BEQ RENDRE
        CLRA            ; plus rien ne mène aux secteurs qui vont être récrits
        CLRB
        STD TETE
        STD QUEUE
        STD LIBRES
        JSR ECRISIR

; De la dernière piste à la première : chaque secteur perdu mène au précédent rendu. La place libre n'est touchée qu'ensuite
RENDRE  LDA DERPIST
.piste  LDB PARPIST
.lit    STD ADR         ; un secteur illisible : la piste entière est laissée, comme le fait FORMAT
        JSR CASE
        BITA ,X
        BNE .lu
        LDD ADR
        JSR LIRE
        BEQ .lu
        CMPB #9
        LBNE ECHEC
        BRA .suite
.lu     LDD ADR
        DECB
        BNE .lit
        LDB PARPIST
.ecr    STD ADR
        JSR CASE
        BITA ,X
        BNE .fait
        LDX #SEC2
        CLRB
.z      CLR ,X+
        DECB
        BNE .z
        LDD SUIV
        STD SEC2
        LDD ADR
        JSR ECRIRE
        BEQ .bon
        CMPB #10
        LBNE ECHEC
        BRA .fait
.bon    LDD ADR
        STD SUIV
        LDX DERN
        BNE .n
        STD DERN
.n      LDX RENDUS
        LEAX 1,X
        STX RENDUS
.fait   LDD ADR
        DECB
        BNE .ecr
.suite  LDA ADR
        DECA
        BNE .piste

        LDD RENDUS
        BEQ .dit
        JSR MEMESIR
        LDD LIBRES
        BEQ .tete
        LDD QUEUE
        BSR LIRE
        LBNE ECHEC
        LDD SUIV
        STD SEC2
        LDD QUEUE
        BSR ECRIRE
        LBNE ECHEC
        BRA .sir
.tete   LDD SUIV
        STD TETE
.sir    LDD DERN
        STD QUEUE
        LDD LIBRES
        ADDD RENDUS
        STD LIBRES
        BSR ECRISIR
.dit    JSR PCRLF
        LDX #RENDUS
        CLRB
        JSR OUTDEC
        LDX #MRENDUS
        JSR DIRE
        LDX #LIBRES
        CLRB
        JSR OUTDEC
        LDX #MLIBRES
        JSR DIRE
        LDD PERDUS
        SUBD RENDUS
        BEQ .fin
        STD PERDUS
        JSR PCRLF
        LDX #PERDUS
        CLRB
        JSR OUTDEC
        LDX #MLAISSE
        JSR DIRE
.fin    JMP WARMS

; Lit ou écrit le secteur D dans SEC2 ; Z = 1 si bon, sinon X = FCB et B = erreur
LIRE    LDX #FCB2
        STD FPS,X
        LDA #9
        JMP APPELLE
ECRIRE  LDX #FCB2
        STD FPS,X
        LDA #10
        JMP APPELLE

; Relit le SIR ; erreur 10 si ce n'est plus la même disquette
MEMESIR LDX #FCBSYS
        LDA #16
        JSR APPELLE
        LBNE ECHEC
        LEAX FTAMP+16,X
        LDY #VOLUME
.b      LDA ,X+
        CMPA ,Y+
        BNE .autre
        CMPY #VOLUME+24
        BNE .b
        RTS
.autre  LDB #10
        JMP FAUTE

; Range la place libre dans le SIR, qui vient d'être relu
ECRISIR LDX #FCBSYS
        LDD TETE
        STD FTAMP+29,X
        LDD QUEUE
        STD FTAMP+31,X
        LDD LIBRES
        STD FTAMP+33,X
        LDA #10
        JSR APPELLE
        LBNE ECHEC
        RTS

; Suit NB secteurs depuis ADR et les marque ; C = 1 si l'un est impossible, déjà pris ou illisible, ou si le dernier n'est pas BOUT.
; ADR = ce qui suit le dernier
SUIVRE  CLRA
        CLRB
        STD VUS
.b      LDD ADR
        STD PREC
        BSR MARQUE
        BCS .r
        LDX VUS
        LEAX 1,X
        STX VUS
        LDD ADR
        BSR LIRE
        BNE .non
        LDD SEC2
        STD ADR
        LDX VUS
        CMPX NB
        BNE .b
        LDD PREC
        CMPD BOUT
        BNE .non
        ANDCC #$FE
.r      RTS
.non    ORCC #1
        RTS

; Marque le secteur D ; C = 1 s'il est impossible ou déjà marqué
MARQUE  BSR CASE
        BCS .r
        BITA ,X
        BNE SUIVRE.non
        ORA ,X
        STA ,X
        ANDCC #$FE
.r      RTS

; X = octet de la carte pour le secteur D, A = son bit ; C = 1 s'il est hors de la disquette ou en piste 0
CASE    TSTA
        BEQ SUIVRE.non
        TSTB
        BEQ SUIVRE.non
        CMPA DERPIST
        BHI SUIVRE.non
        CMPB PARPIST
        BHI SUIVRE.non
        PSHS B
        DECA
        LDB PARPIST
        MUL
        ADDB ,S+
        ADCA #0
        SUBD #1
        PSHS B
        LSRA
        RORB
        LSRA
        RORB
        LSRA
        RORB
        LDX #CARTE
        LEAX D,X
        PULS B
        ANDB #7
        LDA #1
.d      DECB
        BMI .r
        ASLA
        BRA .d
.r      ANDCC #$FE
        RTS

MLECT   FCC "CONTROLE DE LA DISQUETTE...",FIN
MTAILLE FCC "DISQUETTE INCONNUE",FIN
MABIME  FCC " : FICHIER ABIME",FIN
MRIEN   FCC "RIEN N'EST FAIT",FIN
MREFAIRE FCC "PLACE LIBRE ABIMEE, A REFAIRE",FIN
MAUCUN  FCC "AUCUN SECTEUR PERDU",FIN
MQUEST  FCC " PERDU(S) : RENDRE LIBRES (O/N) ? ",FIN
MRENDUS FCC " RENDU(S), ",FIN
MLIBRES FCC " SECTEUR(S) LIBRE(S)",FIN
MLAISSE FCC " ILLISIBLE(S), LAISSE(S)",FIN
        INCLUDE "commun.inc"
        INCLUDE "nomme.inc"
