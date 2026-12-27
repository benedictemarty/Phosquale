# Matériel et exactitude

## D'après le schéma (`Squale.net`, dépôt Apollo_7_Squale)

- 6809 : 3,5 MHz sur EXTAL (14 MHz / 4), soit 875 000 cycles par seconde.
- /IRQ : EF9365 et port d'extension seulement. /FIRQ n'est reliée à rien d'autre que son rappel ; les sorties d'interruption des PIA et de l'ACIA sont en l'air.
- AY-3-8910A à 1,75 MHz, ses trois voies reliées ensemble. Port A : manette 1, crayon, sonnerie du modem. Port B : manette 2, Shift, Ctrl, Lock.
- Cartouche : lue par le port A de U72 ; CA2 fait avancer l'adresse, CB2 de U75 la remet à zéro.

## Cassette

- Horloges de l'ACIA d'après le schéma : 19 200 Hz en réception ; en émission, 19 200 Hz si le bit 4 de REG1 est à 1, 1 200 Hz sinon.
- D'après le moniteur V2R1 : 1 200 bauds, 8 bits, 2 bits d'arrêt. Un bloc contient début, fin et lancement (6 octets, poids fort d'abord), les données
  jusqu'à la fin non comprise, puis un octet : 0 termine, toute autre valeur annonce un autre bloc. Il n'y a pas de somme de contrôle.
- 1 300 Hz pour 1 et 2 100 Hz pour 0, d'après le générateur de bandes du dépôt Apollo_7_Squale.
- Essayé : les trois WAV de J.-F. Del Nero (Hello World, Intro, Technical Demo) par la commande E ; bande faite par S, relue par C et E.
- Démodulateur propre à l'émulateur, qui ne copie pas les filtres de l'EFB7510 : seuils et délai de porteuse (10 ms) sont supposés.
- L'EFB7510 est supposé recevoir la voie à 1 200 bauds quel que soit le bit 4 de REG1. Le bit 5 (ligne téléphonique) est sans effet.
- Le départ automatique de la bande est une commodité, absente de la vraie machine.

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

- Image de 312 lignes, dont 256 visibles : confirmé par la notice. MAME place le retour de trame à la ligne 250.
- Durée des commandes de l'EF9365 : un point par période, sans arrêt. D'après la notice, le tracé s'arrête pendant l'affichage et le rafraîchissement
  (64 périodes sur 112), et un effacement attend l'image suivante : le tracé est donc trop rapide ici, environ du simple au double.
- Bits 2 et 3 de CTRL1 : rôles confirmés par la notice. L'écriture rapide (bit 2) est sans effet ici.
- `charset_ef9365.rom` : le fichier de 2015 (CRC `22be2908`) est faux, 18 caractères y ont trois points parasites en bas à gauche.
  Le dessin de la notice Thomson (page 23), relevé point par point, donne le CRC `8d3053be`, celui que MAME attend.
- PIA : entrées CA1 et CB1 sans effet. Crayon lumineux, modem, imprimante, disquette : absents.
- Son : jamais comparé à une vraie machine.
