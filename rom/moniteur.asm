* SPDX-License-Identifier: EUPL-1.2
* SQLMON 2026.2, moniteur libre du Squale, écrit d'après SPEC.md et MATERIEL.md, sans connaître la ROM d'origine.
* Banque 0 : répartiteur, écran, clavier, démarrage, commandes. Banque 1 : graphiques, disques, son, cassette.
* Conventions : DP = page des variables ; U = registres de l'appelant, voir commun.inc.

        include "variables.inc"
        setdp   VARS/256

        bank    0
        org     $F100
C0      equ     *
        include "commun.inc"
attend  equ     C0.attend
couleur equ     C0.couleur
teinte  equ     C0.teinte
ecrreg1 equ     C0.reg1
pause   equ     C0.pause
rendz   equ     C0.rendz
        include "systeme.inc"
        include "texte.inc"
        include "texte64.inc"
        include "clavier.inc"
        include "commandes.inc"
        org     BANQUE
        fcb     $00,$FF
        fdb     C0.vswi3,C0.vswi2,C0.vfirq,C0.virq,C0.vswi,C0.vnmi,C0.froid

        bank    1
        org     $F100
C1      equ     *
        include "commun.inc"
        include "disque.inc"
        include "graphique.inc"
        include "divers.inc"
        include "police.inc"
        org     BANQUE
        fcb     $80,$FF
        fdb     C1.vswi3,C1.vswi2,C1.vfirq,C1.virq,C1.vswi,C1.vnmi,C1.froid
