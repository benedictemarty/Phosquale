; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Montrer le nom d'un fichier, poser une question. Demande commun.inc.

; Va à la ligne et affiche « lecteur.NOM.EXT » du FCB X ; garde X
ECRNOM  JSR PCRLF
        LDA FLECT,X
        ADDA #'0
        CMPA #'3
        BHI .nom        ; tous les lecteurs
        JSR PUTCHR
        LDA #'.
        JSR PUTCHR
.nom    PSHS X
        LEAX FNOM,X
        LDB #8
        BSR .champ
        LDX ,S
        LEAX FEXT,X
        LDA ,X
        BEQ .fin
        LDA #'.
        JSR PUTCHR
        LDB #3
        BSR .champ
.fin    PULS X,PC
.champ  LDA ,X+
        BEQ .r
        JSR PUTCHR
        DECB
        BNE .champ
.r      RTS

; Montre le nom du FCB X, puis la question Y ; Z = 1 si la réponse est O
DEMANDE BSR ECRNOM
        PSHS X
        TFR Y,X
        BSR DIRE
        JSR GETCHR
        ANDA #$DF
        CMPA #'O
        PULS X,PC
