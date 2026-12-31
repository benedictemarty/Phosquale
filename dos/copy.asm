; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; COPY fichier,fichier ; COPY fichier,lecteur ; COPY lecteur,lecteur[,débuts de nom ou .extension]
        INCLUDE "equ.inc"

MAXFILT EQU 8

        ORG $C100
COPY    BRA DEPART
        FCB 1
VERS    FCB 0           ; lecteur de la copie, d'un disque à l'autre
DEPUIS  FCB 0
NBFILT  FCB 0           ; hors de la partie recouverte
COPIES  FDB 0           ; nombre de fichiers copiés
ICI     FDB 0           ; place dans le répertoire de départ : secteur,
ICIENR  FDB 0           ; rang du secteur,
ICIOCT  FCB 0           ; octet

; La lecture de la ligne ne sert qu'une fois : le tampon de FCB2 la recouvre ensuite. Elle doit faire 256 octets au moins, jusqu'à UN
FCB2    RMB 64
DEPART  CLR ERREUR
        JSR FINLIG
        LBEQ SYNTAXE
        JSR LECTEUR
        LBCC DISQUE
        LDX #FCBSYS
        JSR GETFIL
        LBCS SYNTAXE
        JSR FINLIG
        LBEQ SYNTAXE
        JSR LECTEUR
        BCS .nom
        STA FCB2+FLECT
        LDX #FCBSYS+FNOM
        LDY #FCB2+FNOM
        JSR ONZE
        BRA .lu
.nom    LDX #FCB2
        JSR GETFIL
        LBCS SYNTAXE
        TST FEXT,X
        BNE .lu
        LDD FCBSYS+FEXT
        STD FEXT,X
        LDA FCBSYS+FEXT+2
        STA FEXT+2,X
.lu     JSR FINLIG
        LBNE SYNTAXE
        LDX #FCBSYS
        LDA #1
        JSR APPELLE
        LBNE ECHEC
        LDA FCB2+FLECT
        BPL .un
        CLR FCB2+FLECT
.un     LDY #FCB2+FLECT ; le même fichier ?
        LEAX FLECT,X
        LDB #12
.m      LDA ,X+
        CMPA ,Y+
        LBNE UN
        DECB
        BNE .m
        LDX #FCBSYS
        LDB #3
        STB FERR,X
        JMP ECHEC

DISQUE  STA DEPUIS
        JSR FINLIG
        LBEQ SYNTAXE
        BSR LECTEUR
        LBCS SYNTAXE
        STA VERS
        CMPA DEPUIS
        LBEQ SYNTAXE
.f      JSR FINLIG
        LBEQ TOUS
        JSR NXTCH
        CMPA #',
        BEQ .f
        CMPA #$20
        BEQ .f
        JSR FILTRE
        LBCS SYNTAXE
        BRA .f

; Un chiffre seul est un lecteur : C = 0 et A = lecteur, ligne avancée
LECTEUR LDX PTR
        LDD ,X
        ANDA #$DF       ; « N: » seul est le lecteur 3
        CMPD #$4E3A
        BNE .lu
        LDA 2,X
        CMPA #',
        BHI .lu         ; un nom suit
        LDD #$3320
        STD ,X
.lu     LDD ,X
        CMPA #'0
        BLO .non
        CMPA #'3
        BHI .non
        CMPB #',
        BEQ .oui
        CMPB #$20
        BEQ .oui
        CMPB #CR
        BEQ .oui
        CMPB SEPAR
        BNE .non
.oui    JSR INDEC
        TFR X,D
        TFR B,A
        ANDCC #$FE
        RTS
.non    ORCC #1
        RTS

        INCLUDE "filtres.inc"

UN      JSR UNFICH
        LBNE ARRETE
        JMP WARMS

; D'un disque à l'autre. Le FCB du système sert au répertoire, puis à chaque fichier : la place dans le répertoire est gardée
TOUS    LDX #FCBSYS
        LDA DEPUIS
        STA FLECT,X
        LDA #6
        JSR APPELLE
        LBNE ECHEC
.e      LDX #FCBSYS
        LDA #7
        JSR APPELLE
        BNE .fin
        LDA FNOM,X
        BEQ .total
        BMI .e
        JSR VOULU
        BCS .e
        LDX #FCBSYS
        LDD FPS,X
        STD ICI
        LDD FENR,X
        STD ICIENR
        LDA FPLACE,X
        STA ICIOCT
        LEAX FNOM,X
        LDY #FCB2+FNOM
        JSR ONZE
        LDA VERS
        STA FCB2+FLECT
        LDX #FCBSYS
        LDA #1
        JSR APPELLE
        BEQ .copie
        JSR ECRNOM
        JSR RPTERR
        BRA .reprend
.copie  JSR UNFICH
        CMPB #2
        BEQ .total      ; la copie ne s'écrit plus : inutile d'insister
.reprend LDX #FCBSYS
        LDA DEPUIS
        STA FLECT,X
        LDD ICI
        STD FPS,X
        LDA #9
        JSR APPELLE
        LBNE ECHEC
        LDD ICIENR
        STD FENR,X
        LDA ICIOCT
        STA FPLACE,X
        BRA .e
.fin    CMPB #8
        BEQ .total
        JSR RPTERR
.total  JSR PCRLF
        LDX #COPIES
        CLRB
        JSR OUTDEC
        LDX #MTOTAL
        JSR DIRE
        LDA ERREUR
        LBNE ARRETE
        JMP WARMS

; Copie le fichier ouvert dans le FCB du système vers FCB2, et le ferme. B = 0 copié, 1 non copié, 2 la copie n'a pas pu s'écrire ; Z selon B
UNFICH  LDX #FCBSYS
        LDD FTAIL,X
        TST FCARTE,X
        BEQ .seq
        SUBD #2
.seq    CMPD #0
        BNE .plein
        JSR FERSRC      ; le système ne garde pas un fichier jamais écrit
        LDX #FCBSYS
        JSR ECRNOM
        LDX #MVIDE
        BRA .non
.plein  LDX #FCB2
        JSR OUVNEUF
        BEQ .ouvert
        PSHS B
        JSR FERSRC
        PULS B
        TSTB
        BEQ .refus
        LDX #FCB2
        JSR ECRNOM
        JSR RPTERR
        LDX #FCB2
        LDB FERR,X
        CMPB #12        ; ce fichier-là est protégé : les autres peuvent suivre
        BEQ .un
.b2     LDB #2
        RTS
.refus  LDX #MGARDE
.non    JSR DIRE
.un     LDB #1
        RTS
.ouvert LDA FCBSYS+FCARTE
        STA FCARTE,X
        LDA #$FF
        STA FCBSYS+FCOMP
.b      LDX #FCBSYS
        JSR FMS
        BNE .bout
        LDX #FCB2
        JSR FMS
        BEQ .b
.rate   JSR LAISSE      ; erreur du côté de la copie
        JSR RPTERR
        BSR INCOMP
        BSR FERSRC
        BRA .b2
.bout   LDB FERR,X
        CMPB #8
        BEQ .complet
        JSR RPTERR
        BSR FERSRC
        LDX #FCB2
        JSR LAISSE
        BSR INCOMP
        LDB #1
        RTS
.complet BSR FERSRC
        LDX #FCB2
        LDD FCBSYS+FDATE
        STD FDATE,X
        LDA FCBSYS+FDATE+2
        STA FDATE+2,X
        JSR FERNEUF
        BNE .rate
        LDA FCBSYS+FPROT
        BEQ .fait
        STA FPROT,X     ; en dernier : protégé, il n'aurait pas pu être renommé
        LDA #8
        JSR APPELLE
        BEQ .fait
        JSR RPTERR
        BRA .b2
.fait   LDX COPIES
        LEAX 1,X
        STX COPIES
        LDX #FCB2
        JSR ECRNOM
        LDX #MFAIT
        JSR DIRE
        CLRB
        RTS

FERSRC  LDX #FCBSYS
        LDA #4
        JMP APPELLE

INCOMP  LDX #FCB2
        JSR ECRNOM
        LDX #MINC
        LDA REMPL
        CMPA #2
        BNE .d
        LDX #MTRAV
.d      JMP DIRE

MFAIT   FCC " COPIE",FIN
MGARDE  FCC " GARDE",FIN
MVIDE   FCC " VIDE, NON COPIE",FIN
MINC    FCC " INCOMPLET, EFFACE",FIN
MTRAV   FCC " EST LA COPIE",FIN
MTOTAL  FCC " FICHIER(S) COPIE(S)",FIN
        INCLUDE "commun.inc"
        INCLUDE "nomme.inc"
        INCLUDE "remplace.inc"
        INCLUDE "voulu.inc"
FILTRES RMB 11*MAXFILT
