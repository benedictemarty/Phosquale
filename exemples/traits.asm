; SPDX-License-Identifier: EUPL-1.2
; Exemple 2 : tracer sept traits de couleur en éventail.
        INCLUDE "depart.inc"

debut   JSR prepare
        CLR numero
suivant JSR attente             ; le trait précédent est-il fini ?
        LDA numero
        ADDA #BLANC             ; blanc, jaune, rose, rouge, cyan, vert, bleu
        STA REG1
        CLR XL                  ; départ en bas à gauche
        CLR YL
        LDA #250                ; 250 points vers la droite
        STA DELTAX
        LDA numero
        LDB #40
        MUL                     ; et numero x 40 vers le haut
        STB DELTAY
        LDA #$11                ; commande : trait vers la droite et le haut
        STA EF
        INC numero
        LDA numero
        CMPA #7
        BNE suivant
stop    BRA stop                ; reste là

numero  RMB 1
        INCLUDE "outils.inc"
