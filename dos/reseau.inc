; SPDX-License-Identifier: EUPL-1.2
; Auteur : bmarty
; N: : places partagées par NET et son pilote. NSIGNE change quand le système bouge une des places employées par le pilote.
NETAT   EQU $F0A0       ; carte Wi-Fi : état et commande
NDONNEE EQU $F0A1
NCARTE  EQU $F0A2       ; $50, puis $01
NSIGNE  EQU $CCFD       ; « SQ », puis version des places libres
NHOTE   EQU $CC96       ; hôte:port, fini par 0
LHOTE   EQU 42
NCHEMIN EQU $C71C       ; « GET », espace et chemin de l'image, fini par 0 ; C719 et C71B doivent rester nuls, C74C est touché par des programmes
LCHEMIN EQU 48
NPILOTE EQU $C74D
NPILE   EQU $CBF7
NRANG   EQU $CBF9
NBCD    EQU $CBFB
NFAUTE  EQU $CBFF
NPARP   EQU $CCF8       ; secteurs par piste, lus dans le SIR
