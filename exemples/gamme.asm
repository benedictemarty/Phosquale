; SPDX-License-Identifier: EUPL-1.2
; Exemple 4 : jouer une gamme, encore et encore.
        INCLUDE "depart.inc"

debut   JSR prepare
encore  LDU #gamme
joue    LDX ,U++                ; période de la note suivante
        BEQ encore              ; 0 : fin de la liste
        LDB #15                 ; le plus fort
        STB volume
baisse  LDB volume
        JSR note
        JSR trame
        JSR trame
        DEC volume              ; la note s'éteint peu à peu
        BNE baisse
        BRA joue

; do ré mi fa sol la si do : 109375 / fréquence
gamme   FDB 418,372,332,313,279,249,221,209,0
volume  RMB 1
        INCLUDE "outils.inc"
