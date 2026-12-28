; SPDX-License-Identifier: EUPL-1.2
; Exemple 6 : un petit jeu. Attraper les étoiles avec le panier ; trois ratées et c'est fini.
        INCLUDE "depart.inc"

YPANIER EQU 16

debut   JSR prepare
partie  JSR efface
        LDA #120
        STA panier
        CLR score
        LDA #3
        STA vies
        LDA #1
        STA vitesse
        JSR montre
        JSR nouvelle

boucle  JSR trame
        INC hasard              ; change tout le temps : sert de hasard
        CLRB
        LDX #0
        JSR note                ; coupe le bip précédent
        LDA #NOIR
        JSR peint_p             ; efface le panier, puis l'étoile
        LDA #NOIR
        JSR peint_e
        JSR touches             ; déplacer le panier
        STA appui
        BITA #T_GAUCHE
        BEQ pas_g
        LDB panier
        CMPB #4
        BLO pas_g
        SUBB #4
        STB panier
pas_g   LDA appui
        BITA #T_DROITE
        BEQ pas_d
        LDB panier
        CMPB #236
        BHI pas_d
        ADDB #4
        STB panier
pas_d   LDA etoiley             ; faire tomber l'étoile
        SUBA vitesse
        STA etoiley
        CMPA #YPANIER+8
        BHI tombe
        LDA etoilex             ; au niveau du panier : est-elle dedans ?
        ADDA #7
        SUBA panier
        CMPA #23
        BHS rate
        INC score
        LDA score               ; plus vite toutes les cinq étoiles, quatre points au plus
        LDB #1
niveau  SUBA #5
        BLO regle
        INCB
        BRA niveau
regle   CMPB #4                 ; mais jamais trop vite pour être attrapée
        BLS possible
        LDB #4
possible STB vitesse
        LDX #120                ; bip aigu
        LDB #13
        JSR note
        JSR montre
        JSR nouvelle
        BRA tombe
rate    LDX #1500               ; son grave
        LDB #13
        JSR note
        JSR montre
        DEC vies
        BEQ perdu
        JSR montre
        JSR nouvelle
tombe   LDA #VERT
        JSR peint_p
        LDA #JAUNE
        JSR peint_e
        JMP boucle

perdu   JSR montre
        LDA #ROUGE
        STA couleur
        LDX #tperdu
        LDA #70
        LDB #130
        JSR ecris
        LDB #30                 ; une demi-seconde
pause   JSR trame
        DECB
        BNE pause
        JSR silence
attends JSR trame
        JSR touches
        BITA #T_TIR
        BEQ attends
        JMP partie

; étoile en haut, à une place au hasard
nouvelle LDA hasard
        LDB #73
        MUL
        ADDB hasard
        CMPB #240
        BLO place
        SUBB #100
place   STB etoilex
        LDA #220
        STA etoiley
        RTS

peint_p STA couleur             ; panier : deux carrés côte à côte
        LDA panier
        LDB #YPANIER
        JSR carre
        ADDA #8
        JMP carre
peint_e STA couleur
        LDA etoilex
        LDB etoiley
        JMP carre

; score et vies en haut ; efface d'abord dessous
montre  LDA #NOIR
        STA couleur
        LDA #64
efface1 LDB #240
        JSR carre
        ADDA #8
        CMPA #240
        BNE efface1
        LDA score               ; deux chiffres : dizaines et unités
        LDB #'0
dizaine SUBA #10
        BLO unite
        INCB
        BRA dizaine
unite   ADDA #10+'0
        STB tscore+8
        STA tscore+9
        LDA vies
        ADDA #'0
        STA tscore+19
        LDA #BLANC
        STA couleur
        LDX #tscore
        LDA #16
        LDB #240
        JMP ecris

tscore  FCC "SCORE : 00  VIES : 3",0
tperdu  FCC "PERDU !  TIREZ...",0
panier  RMB 1
etoilex RMB 1
etoiley RMB 1
vitesse RMB 1
score   RMB 1
vies    RMB 1
hasard  RMB 1
appui   RMB 1
        INCLUDE "outils.inc"
