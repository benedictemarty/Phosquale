; SPDX-License-Identifier: EUPL-1.2
; Exemple 1 : afficher un texte avec le moniteur.
        INCLUDE "depart.inc"

debut   LDX #texte              ; X désigne le texte
        SWI                     ; appelle le moniteur...
        FCB $40                 ; ... service $40 : afficher un message
        SWI
        FCB $00                 ; attendre une touche
        SWI
        FCB $09                 ; rendre la main au moniteur

texte   FCB $0C                 ; efface l'écran
        FCC "BONJOUR LE SQUALE !"
        FCB 13,10,10            ; à la ligne
        FCC "TAPEZ UNE TOUCHE."
        FCB $04                 ; fin du message

        INCLUDE "outils.inc"
