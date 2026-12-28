; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Partagé par les commandes qui écrivent.

; Fonction A du FMS sur le FCB X ; Z = 1 si bon, sinon B = erreur
APPELLE STA FFCT,X
        JSR FMS
        BEQ .r
        LDB FERR,X      ; jamais nul : Z = 0
.r      RTS

; Ligne mal écrite : erreur 26, rien n'est touché
SYNTAXE LDX #FCBSYS
        LDB #26
        STB FERR,X
; Annonce l'erreur du FCB X et abandonne le reste de la ligne : ce qui suit comptait sans doute sur cette commande
ECHEC   JSR RPTERR
ARRETE  CLR DERNSEP
        JMP WARMS

; Z = 1 à la fin des paramètres
FINLIG  LDA [PTR]
        CMPA #CR
        BEQ .r
        CMPA SEPAR
.r      RTS

; Affiche le message X à la suite ; garde B
DIRE    LDA ,X+
        CMPA #FIN
        BEQ .r
        JSR PUTCHR
        BRA DIRE
.r      RTS
