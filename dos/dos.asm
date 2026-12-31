; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; SQLDOS, système de disquettes du Squale, compatible avec les disquettes et les programmes FLEX 9.
;
; Carte :  C200 démarrage à froid, recouvert ensuite par les commandes
;          CC00 variables et tables, CD00 DOS
;          D400 gestion des fichiers
;          DE00 accès aux disques, fin de l'écriture des fichiers
;          E000 marques des secteurs pris (E000-E27F), effacer et renommer
        INCLUDE "equ.inc"
        INCLUDE "variables.inc"
        INCLUDE "noyau.inc"
        INCLUDE "fms.inc"
        INCLUDE "ecriture.inc"
        INCLUDE "disques.inc"
        INCLUDE "fermer.inc"
        INCLUDE "effacer.inc"
        INCLUDE "prolonge.inc"
        INCLUDE "froid.inc"
