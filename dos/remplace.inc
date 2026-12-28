; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Écrire un fichier entier, qui peut en remplacer un autre : le nouveau est écrit sous un nom de travail, puis l'ancien effacé, puis le nouveau
; renommé. Une coupure ou une disquette pleine laisse toujours l'un des deux entier. Demande commun.inc.

REMPL   FCB 0           ; 0 fichier neuf, 1 remplacement, 2 ancien déjà effacé
VRAINOM RMB 11
TRAVAIL FCC "SQTEMP",0,0,"TMP"
QREMPL  FCC " EXISTE DEJA. REMPLACER (O/N) ? ",FIN

; Ouvre en écriture binaire le FCB X. Z = 1 si bon ; sinon B = erreur, ou 0 si la personne refuse
OUVNEUF CLR REMPL
        LDA FLECT,X
        BPL .un
        CLR FLECT,X
.un     LDA #1
        JSR APPELLE
        BEQ .existe
        CMPB #4
        BNE .r
.cree   LDA #2
        JSR APPELLE
        BNE .r
        LDA #$FF
        STA FCOMP,X
        CLRA
.r      RTS
.existe LDA #4
        JSR APPELLE
        LDB #12
        LDA FPROT,X
        ANDA #$C0
        BNE .faute
        LDY #QREMPL
        JSR DEMANDE
        BEQ .oui
        CLRB
        LDA #1          ; Z = 0
        RTS
.faute  STB FERR,X
        TSTB
        RTS
.oui    PSHS X
        LEAX FNOM,X
        LDY #VRAINOM
        BSR ONZE
        LDX ,S
        BSR NOMTRAV
        LDA #12         ; reste d'une copie interrompue
        JSR APPELLE
        INC REMPL
        PULS X
        BSR NOMTRAV
        BRA .cree

; Ferme le fichier écrit et lui donne son nom. Z = 1 si bon, sinon B = erreur
FERNEUF LDA #4
        JSR APPELLE
        BNE .r
        LDA REMPL
        BEQ .r
        PSHS X
        LEAY FNOM,X
        LDX #VRAINOM
        BSR ONZE
        LDX ,S
        LDA #12
        JSR APPELLE
        PULS X
        BNE .r
        INC REMPL
        BSR NOMTRAV
        PSHS X
        LEAY FNOUV,X
        LDX #VRAINOM
        BSR ONZE
        PULS X
        LDA #13
        JMP APPELLE
.r      RTS

; Efface le fichier incomplet du FCB X. L'erreur à annoncer reste dans le FCB
LAISSE  LDB FERR,X
        PSHS B
        LDA #4
        JSR APPELLE
        LDA REMPL
        BEQ .eff
        CMPA #2
        BEQ .r          ; l'ancien n'existe plus : garder le nouveau sous son nom de travail
        BSR NOMTRAV
.eff    LDA #12
        JSR APPELLE
.r      PULS B
        STB FERR,X
        RTS

; Nom de travail dans le FCB X ; garde X
NOMTRAV PSHS X
        LEAY FNOM,X
        LDX #TRAVAIL
        BSR ONZE
        PULS X,PC

; Copie un nom de X vers Y
ONZE    LDB #11
.b      LDA ,X+
        STA ,Y+
        DECB
        BNE .b
        RTS
