# Matériel

## Mémoire ✔

| Adresses | Rôle |
|---|---|
| 0000-EFFF | RAM, 60 Ko ; le moniteur se réserve E600-EFFF |
| F000-F00F | EF9365 |
| F010 | REG1, écriture seule : couleur (bits 0-3, IRVB actifs à 0), 4 modem ou cassette, 5 ligne, 6 voyant Lock, 7 banque de ROM |
| F020, F030 | relecture de quatre points d'écran, deux par octet |
| F044-F047 | PIA U75 : clavier ; CB2 remet à zéro le compteur de cartouche |
| F048-F04B | PIA U72 : cartouche (port A, CA2 avance) et imprimante (port B, CB2 validation, CB1 acquittement) |
| F050-F051 | ACIA EF6850 : modem et cassette |
| F060-F061 | AY-3-8910A : son, manettes, Shift, Ctrl, Lock |
| F080-F087 | WD1770, si la carte contrôleur est présente |
| F088-F08F | PIA de la carte contrôleur |
| F090 | carte de conversion analogique, d'après la documentation du moniteur ; aucun schéma connu |
| F0A0-F0AF | carte Wi-Fi picowifi2ext, si elle est présente : quatre registres répétés ; projet de 2026, pas d'époque |
| F100-FFFF | ROM, deux banques de 4 Ko avec SQMON V2 |

Les bits d'adresse bas ne sont pas tous décodés : les registres se répètent dans leur plage de 16 octets. F04C-F04F est interdite en lecture, car les deux
PIA y répondent ensemble (p=277075, p=277618).

## Horloge et vidéo

- 14 MHz / 4 = 3,5 MHz, soit 875 000 cycles par seconde ✔. Une carte porterait un quartz de 3,58 MHz (p=271086).
- EF9365 : 256 x 256, 312 lignes. Il ne dessine que hors de la zone visible ✔ (notice, confirmé par p=279823).
- **Demi-intensité : 0,59 de la pleine intensité**, mesurée à l'oscilloscope sur un vrai Squale, 506 à 516 mV pour 860 à 870 mV (p=278750). Soit 150 sur 255 ;
  MAME utilise 127.
- Proportions de l'image : carrée d'après des photos d'époque (p=279793) ; MAME affiche en 4:3. Non tranché.
- Panne fréquente : mémoires vidéo 4116 et tampons 74LS245 (p=270834, p=155142).

## Cartouche ✔

- Pas dans l'espace mémoire : lue octet par octet par F048, avec un compteur de 16 bits (U73, U74). 64 Ko au plus sans commutation.
- À l'envers, elle peut détruire ses EPROM (p=270841).

## Disquettes

- Carte SS30 : WD1770 à 8 MHz et PIA 6821. Port B : bits 3 à 0 lecteurs 1 à 4, bit 4 face, bit 5 simple densité. DRQ, INTRQ et changement de disquette non reliés ✔.
- Sans disquette dans le lecteur, la machine reste bloquée (p=277619). Phosquale fait de même.
- MAME 0.28 ne gérait que deux lecteurs et ne répétait pas les adresses (p=277577).

## Clavier

- Cherry G80-0451, 55 touches AZERTY, circuit 601-1239, nappe de 22 fils (p=272042) ; introuvable aujourd'hui.
- La table du moniteur prévoit 8 colonnes, le clavier en a 7 (p=274659). Ctrl+R répète la dernière commande (p=275585).

## Modem, cassette, imprimante

- EFB7510 (V23), remplaçable par un EFB7512 avec un petit adaptateur (p=274633). Filtres conformes à la note d'application NA038A (p=274382).
- Prise de ligne : bit 5 de REG1, vers CONMODEM. Sonnerie sur IOA6 de l'AY. Porteuse et RTS vont à l'ACIA. Aucun circuit de numérotation sur le schéma.
- Crayon lumineux : prise DIN 5 broches ; broche 5 vers LPCK de l'EF9365, broche 3 (interrupteur) vers IOA5 de l'AY. La sortie WHITE efface les registres
  à décalage : écran blanc. SBASIC et le moniteur 2R1 ne lisent pas l'interrupteur ✔.
- Liaison imprimante ✔ : données sur PB0-PB7 (D1-D8), validation CB2, acquittement CB1 au front montant. Commande `$3E` au repos, `$36` puis `$3E` pour envoyer ;
  l'octet suivant attend le bit 7 de `$F04B`, effacé en lisant `$F04A`. SBASIC ajoute un octet nul après chaque fin de ligne.
- Imprimante d'origine : Mannesmann Tally MT-80, compatible Epson FX-80 (p=276063, p=276384).

## Connecteurs

D'après la [documentation technique](https://www.vieuxordis.com/musee/squale/Documentation_technique_du_Squale.html) de Didier Cugy, comparée au schéma `Squale.net` du dépôt Apollo_7_Squale :
mêmes signaux partout, sauf la prise d'extension (voir plus bas). Rien n'a été mesuré sur une vraie machine. `*` : actif à 0 ; « -- » : non relié. Prises vues côté Squale.

| Broche | Péritel, DB15 femelle | Imprimante, DB15 mâle | Manettes, 2 x DB9 mâle | Modem, DB9 femelle |
|---|---|---|---|---|
| 1 | bleu Péritel | -- | avant* | prise de ligne, sortie TTL |
| 2 | vert Péritel | masse | arrière* | sonnerie, entrée TTL |
| 3 | synchro TTL* | masse | gauche* | +5 V, 100 mA |
| 4 | vert TTL | D8 | droite* | signal analogique, vers le transformateur de ligne |
| 5 | intensité TTL | acquittement* | -- | masse analogique |
| 6 | +12 V, 100 mA | validation* | bouton | -- |
| 7 | commutation Péritel | -- | +5 V, 50 mA | -- |
| 8 | son | -- | masse | masse |
| 9 | synchro Péritel | D7 | -- | -- |
| 10 | rouge Péritel | D6 | | |
| 11 | bleu TTL | D5 | | |
| 12 | rouge TTL | D4 | | |
| 13 | +5 V, 100 mA | D3 | | |
| 14 | masse | D2 | | |
| 15 | masse | D1 | | |

La documentation nomme la broche 2 du modem « indicateur de sortie » ; sur le schéma, c'est la sonnerie, vers IOA6 de l'AY.

| Broche | Cassette, DIN 5 femelle | Crayon, DIN 5 femelle |
|---|---|---|
| 1 | sortie 50 mV crête à crête | +5 V, 50 mA |
| 2 | masse | masse |
| 3 | entrée | interrupteur |
| 4 | sortie 1 V crête à crête | -- |
| 5 | seconde entrée, d'après le schéma seul | signal du crayon |

Extension SS30, DB25 mâle :

| Broches | Signaux |
|---|---|
| 1 à 13 | +5 V, NMI*, A6, A4, A2, A0, **R/W**, CSS30*, D1, D3, D5, D7, masse |
| 14 à 25 | +5 V, IRQ*, A5, A3, A1, **E**, RESET*, D0, D2, D4, D6, masse |

**Désaccord non tranché** : la documentation met R/W en 7 et E en 19 ; le schéma, l'inverse. À mesurer avant de brancher une carte.

## Extensions annoncées par Apollo 7

Fiches commerciales reproduites par Vieux Ordis (pages 6 à 8). Des annonces : seule la carte disquettes est attestée par un schéma.

| Extension | Ce qu'en dit Apollo 7 |
|---|---|
| Boîtier d'extension | jusqu'à huit cartes (page 6) ou six (page 7), et l'alimentation de deux lecteurs de disquettes |
| Carte disquettes | deux lecteurs de 13 cm, simple ou double densité ; livrée avec le système de disque et un BASIC compatible avec celui sur cassette |
| Lecteur 13 cm double face | 320 Ko ; le simple face de 160 Ko est rayé |
| Carte horloge | date et heure, sur batterie ; prévue par la fonction `$3A` du moniteur, qui rend alors `JJ/MM/AA HH:MM:SS` au lieu de `JJ/MM/AA` ; adresse inconnue |
| Carte RS 232 C | imprimante ou modem |
| Carte entrée analogique | seize tensions ; ce sont les canaux 4 à 19 de la fonction `$38`, en `$F090` |
| Carte IEEE 488 | appareils de mesure, table traçante |
| Carte RAM 256 K | simule un lecteur de disquettes |
| Adaptateur téléphonique avec logiciel | terminal Minitel, sans doute SQTEL |

## Fiche commerciale de l'unité centrale

Pages 1 à 4 des mêmes fiches. ROM de 4 Ko, donc antérieures à SQMON V2.

- 6809, « 1 MHz » (875 kHz d'après le schéma), 96 Ko dont 32 pour l'écran, corrigé à la main sur un autre nombre ; modem 1200/75 ajouté à la main.
- Clavier : 55 touches, répétition automatique, bip de frappe, codes de couleur. Son : trois voies, cinq octaves, bruit.
- Cassette à 1 200 bauds. Disquettes de 5 pouces, 160 ou 320 Ko, 40 pistes, « /80 » ajouté à la main, 250 Kbit/s.
- SBASIC : entiers de -32768 à 32767, réels de 10^-155 à 10^155, 15 chiffres, 125 fonctions et opérateurs.
- 500 x 175 x 30 à 95 mm, 3 kg, ABS, alimentation intégrée. 3 450 F TTC avec cordon Péritel, une cassette de jeux, une cassette SBASIC et sa documentation.

## Refaire la carte

- Schéma et circuit imprimé KiCad : dépôt de J.-F. Del Nero. Une copie d'après scans fonctionne, après correction d'une dizaine d'erreurs de recopie (p=272660).
- PROM TBP18S030 : remplaçable par une GAL16V8, table et équations dans p=274626. Mémoires 4116 : remplaçables par des 4416, au prix d'un nouveau tracé (p=274632).
