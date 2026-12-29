; SPDX-License-Identifier: EUPL-1.2
; Exemple 7 : plusieurs sprites qui rebondissent, par glissements d'un point : rien ne clignote.
        INCLUDE "depart.inc"

NOMBRE  EQU 5

debut   JSR prepare
        LDX #objets             ; première image : dessins entiers
        LDB #NOMBRE
        STB reste
pose_l  PSHS X
        LDD ,X
        LDX #vaisseau
        JSR sprite
        PULS X
        LEAX 3,X
        DEC reste
        BNE pose_l

boucle  JSR trame
        LDY #objets
        LDB #NOMBRE
        STB reste
avance  LDB 2,Y                 ; sens : bit 0 à gauche, bit 1 vers le bas
        LDA ,Y
        BITB #1
        BNE gauche
        INCA
        CMPA #256-vaisseau_l
        BNE vert
        BRA retx
gauche  DECA
        BNE vert
retx    EORB #1                 ; au bord : repart dans l'autre sens au tour suivant
vert    STA ,Y
        LDA 1,Y
        PSHS B
        LDB 2,Y
        BITB #2
        BNE bas
        PULS B
        INCA
        CMPA #255
        BNE range
        BRA rety
bas     PULS B
        DECA
        CMPA #vaisseau_h-1
        BNE range
rety    EORB #2
range   STA 1,Y
        LDA 2,Y                 ; le glissement du sens suivi
        STB 2,Y
        ASLA
        LDX #sens
        LDX A,X
        LDD ,Y
        JSR sprite
        LEAY 3,Y
        DEC reste
        BNE avance
        LDB repare              ; deux vaisseaux qui se croisent se trouent : un dessin entier par image, chacun son tour
        ADDB #3
        CMPB #3*NOMBRE
        BNE suivant
        CLRB
suivant STB repare
        LDX #objets
        ABX
        LDD ,X
        LDX #vaisseau
        JSR sprite
        INC tours
        JMP boucle

sens    FDB vaisseau_g0,vaisseau_g1,vaisseau_g2,vaisseau_g3
; x, y du haut, sens
objets  FCB 10,200,0
        FCB 60,100,1
        FCB 110,240,2
        FCB 160,60,3
        FCB 210,150,0
reste   RMB 1
tours   RMB 1
repare  FCB 0
        INCLUDE "../build/exemples/flotte.inc"
        INCLUDE "sprites.inc"
        INCLUDE "outils.inc"
