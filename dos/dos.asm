; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; SQDOS, système de disquettes du Squale, compatible avec les disquettes et les programmes FLEX 9.
; Étape 1 : lire. Les fonctions d'écriture ont leur entrée et leur place, et rendent une erreur.
;
; Carte :  C200 démarrage à froid, recouvert ensuite par les commandes
;          CC00 variables et tables, CD00 DOS
;          D400 gestion des fichiers
;          DE00 accès aux disques
        INCLUDE "equ.inc"
        INCLUDE "variables.inc"
        INCLUDE "noyau.inc"
        INCLUDE "fms.inc"
        INCLUDE "disques.inc"
        INCLUDE "froid.inc"
