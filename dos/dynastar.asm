; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; Module d'écran de Dynastar 2.2 pour le Squale : écran de 40 colonnes. Se range en 0.GOTOXY.SYS.
; Dynastar le charge où il veut : le code ne doit contenir aucune adresse à lui.
OUTCH   EQU $CD0F
        ORG $0100
DEBUT   FDB FIN-ENTREE  ; format des .SYS de Dynastar : longueur, puis le code
ENTREE  BRA PLACE
        FCB 25          ; lignes
        FCB 40          ; colonnes
        FCB 1           ; l'écran défile
        FCB 3,$17,$0E,$16 ; effacer jusqu'à la fin de la ligne, en mode page : sur la dernière ligne, le moniteur
                        ; d'origine fait sinon défiler l'écran
        FCB 0           ; rien à envoyer au départ
        FCB "H",0       ; touches jouées au départ : H masque l'aide, faite pour 64 colonnes
; X = colonne, B = ligne, depuis 1 : code 01, ligne + $40, colonne + $40
PLACE   PSHS B,X
        LDA #1
        JSR OUTCH
        LDA ,S
        ORA #$40
        JSR OUTCH
        LDA 2,S
        ORA #$40
        JSR OUTCH
        PULS B,X,PC
FIN     EQU *
