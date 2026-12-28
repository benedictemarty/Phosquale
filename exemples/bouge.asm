; SPDX-License-Identifier: EUPL-1.2
; Exemple 3 : déplacer un carré avec les flèches ou la manette.
        INCLUDE "depart.inc"

debut   JSR prepare
        LDA #124
        STA x
        STA y
boucle  JSR trame               ; 50 tours par seconde
        LDA #NOIR               ; efface l'ancien carré
        STA couleur
        LDA x
        LDB y
        JSR carre
        JSR touches
        STA appui
        BITA #T_GAUCHE
        BEQ pas_g
        LDB x                   ; déjà au bord ?
        BEQ pas_g
        DEC x
pas_g   LDA appui
        BITA #T_DROITE
        BEQ pas_d
        LDB x
        CMPB #248
        BEQ pas_d
        INC x
pas_d   LDA appui
        BITA #T_HAUT
        BEQ pas_h
        LDB y
        CMPB #248
        BEQ pas_h
        INC y
pas_h   LDA appui
        BITA #T_BAS
        BEQ pas_b
        LDB y
        BEQ pas_b
        DEC y
pas_b   LDA #JAUNE              ; dessine le nouveau
        STA couleur
        LDA x
        LDB y
        JSR carre
        BRA boucle

x       RMB 1
y       RMB 1
appui   RMB 1
        INCLUDE "outils.inc"
