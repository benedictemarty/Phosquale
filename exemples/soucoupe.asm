; SPDX-License-Identifier: EUPL-1.2
; Exemple 5 : dessiner une soucoupe, point par point, et la faire traverser l'écran.
        INCLUDE "depart.inc"

debut   JSR prepare
        CLR x
boucle  JSR trame
        LDA #NOIR               ; repeint l'ancienne en noir
        BSR peint
        INC x                   ; après 255, x revient à 0
        LDA x
        CMPA #248
        BLO visible
        CLR x
visible LDA #CYAN
        BSR peint
        BRA boucle

peint   STA couleur
        LDX #image
        LDA x
        LDB #150
        JMP dessin

; un 1 est un point allumé
image   FCB %00011000
        FCB %00111100
        FCB %01111110
        FCB %11011011
        FCB %11111111
        FCB %00100100
        FCB %01000010
        FCB %10000001
x       RMB 1
        INCLUDE "outils.inc"
