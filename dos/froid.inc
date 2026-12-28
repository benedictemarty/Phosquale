; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Démarrage à froid. Il ne sert qu'une fois : il loge dans la zone des commandes, au-dessus du secteur d'amorçage.

        ORG $C200
FROID   LDS #PILE
        LDX #$C700      ; file d'impression vide
.z      CLR ,X+
        CMPX #$C840
        BNE .z
        LDX #WARMS      ; ce code va disparaître
        STX COLDS+1
        JSR FMSINI
        JSR RSTRIO
        LDA #$0C
        JSR PUTCHR
        LDX #TITRE
        JSR PSTRNG
        JSR PCRLF
.dem    LDX #QDATE
        JSR PSTRNG
        JSR INBUFF
        LDA LIGCMD
        CMPA #CR
        BEQ .monit
        BSR LISDATE
        BCS .dem
        BRA .start
.monit  SWI             ; date gardée par le moniteur ?
        FCB MDATE
        LDD -2,X
        BEQ .start
        LDY #LIGCMD
        LDB #8
.c      LDA ,X+
        STA ,Y+
        DECB
        BNE .c
        LDA #CR
        STA ,Y
        BSR LISDATE

.start  CLR DERNSEP
        LDX #FCBMES
        LDY #NOMST
        LDB #11
.n      LDA ,Y+
        STA FNOM,X
        LEAX 1,X
        DECB
        BNE .n
        LDX #FCBMES
        LDA LSYS
        STA FLECT,X
        LDA #1
        STA FFCT,X
        JSR FMS
        BNE .sans
        STX FCBENT      ; la ligne est lue comme si elle était tapée
        LDX #INVITE
        JSR PSTRNG
        JSR INBUFF
        LDX #0
        STX FCBENT
        LDX #FCBMES
        LDA #4
        STA FFCT,X
        JSR FMS
        JMP RENTER
.sans   LDB FERR,X
        CMPB #4
        BEQ .fin
        JSR RPTERR
.fin    JMP WARMS

; Date JJ/MM/AA de la ligne ; C = 1 si fausse
LISDATE LDX #LIGCMD
        STX PTR
        BSR TROISNB
        BCS .r
        LDD DNB
        BSR JUSTE
        BCS .r
        LDD DNB
        JSR RANGE
        ANDCC #$FE
.r      RTS

        INCLUDE "titre.inc"
QDATE   FCC "DATE (JJ/MM/AA), OU RET : ",FIN
NOMST   FCC "STARTUP",0,"TXT"
        INCLUDE "date.inc"
