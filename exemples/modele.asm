; SPDX-License-Identifier: EUPL-1.2
; Modèle pour un nouveau programme : make nouveau NOM=essai le copie.
        INCLUDE "depart.inc"

debut   JSR prepare             ; écran noir, clavier et son prêts
        LDA #CYAN
        STA couleur
        LDX #titre
        LDA #60                 ; x
        LDB #130                ; y
        JSR ecris

boucle  JSR trame               ; 50 fois par seconde
        JSR touches
        ; votre programme ici
        BRA boucle

titre   FCC "MON PROGRAMME",0

        INCLUDE "outils.inc"
