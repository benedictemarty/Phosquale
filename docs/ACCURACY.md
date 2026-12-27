# Matériel et exactitude

## D'après le schéma (`Squale.net`, dépôt Apollo_7_Squale)

- 6809 : 3,5 MHz sur EXTAL (14 MHz / 4), soit 875 000 cycles par seconde.
- /IRQ : EF9365 et port d'extension seulement. /FIRQ n'est reliée à rien d'autre que son rappel ; les sorties d'interruption des PIA et de l'ACIA sont en l'air.
- AY-3-8910A à 1,75 MHz, ses trois voies reliées ensemble. Port A : manette 1, crayon, sonnerie du modem. Port B : manette 2, Shift, Ctrl, Lock.
- Cartouche : lue par le port A de U72 ; CA2 fait avancer l'adresse, CB2 de U75 la remet à zéro.

## Écrans comparés à MAME 0.277, avec les mêmes fichiers

- Accueil du moniteur (image 150) et commande `M F100` (image 400) : aucun pixel de différence. Vérifié par `tests/test_rom.sh`.
- Squale Intro et Squale Technical Demo : mêmes écrans, mais pas au même instant. À l'image 600, 900 et 249 pixels diffèrent.
  L'écart de la démo technique tombe à 31 pixels à l'image 599 et croît de part et d'autre : c'est surtout un décalage d'environ une image,
  l'écran étant en cours de tracé. Le reste n'est pas expliqué. L'intro affiche un compteur, que ce décalage change.

## Écarts choisis avec MAME

- Droites : tracées du point de départ vers l'arrivée. MAME trace toujours dans le sens croissant, ce qui peut déplacer des points.
- Vecteurs hors de l'écran : coupés, sauf si le bit 3 de CTRL1 (écran cyclique) est à 1. MAME les replie toujours.
- Manettes : contacts à la masse, donc actifs à 0 d'après le schéma. MAME les lit actifs à 1. À vérifier avec un jeu.

## Non vérifié ou absent

- Image de 312 lignes, retour de trame à la ligne 256 : valeurs supposées. MAME le place à la ligne 250.
- Durée des commandes de l'EF9365 : un point par période, comme MAME ; jamais mesurée sur une vraie puce.
- Bits 2 et 3 de CTRL1, à contrôler dans la notice de l'EF9365. L'écriture rapide (bit 2) est sans effet.
- `charset_ef9365.rom` de 2015 (CRC `22be2908`) n'est pas celui que MAME attend (`8d3053be`). Le « 1 » y ressemble à un « j ».
- PIA : entrées CA1 et CB1 sans effet. ACIA : lue comme prête, sans porteuse. Crayon lumineux, modem, imprimante, disquette : absents.
- Son : jamais comparé à une vraie machine.
