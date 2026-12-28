; SPDX-License-Identifier: EUPL-1.2
; Invasion en fichier de disquette. Le système occupe C100-DFFF, la place du jeu : le fichier se charge en 1000, puis se recopie par-dessus.
        INCLUDE "../../build/invasion.equ"
        ORG $1000
        ORCC #$50
        LDS #$BF00
        LDX #jeu
        LDU #$C100
.c      LDD ,X++
        STD ,U++
        CMPX #jeufin
        BLO .c
        JMP lance
jeu
        INCLUDE "../../build/invasion.fcb"
jeufin
; l'image du titre se charge directement à sa place
        ORG $4000
        INCLUDE "../../build/titre.fcb"
