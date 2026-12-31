# Matériel et exactitude

## D'après le schéma (`Squale.net`, dépôt Apollo_7_Squale)

- 6809 : 3,5 MHz sur EXTAL (14 MHz / 4), soit 875 000 cycles par seconde.
- /IRQ : EF9365 et port d'extension seulement. /FIRQ n'est reliée à rien d'autre que son rappel ; les sorties d'interruption des PIA et de l'ACIA sont en l'air.
- Affichage : chaque ligne est montrée telle qu'au passage du faisceau, d'après les lignes et périodes de la notice ; ce qui est dessiné après attend l'image suivante.
- AY-3-8910A à 1,75 MHz, ses trois voies reliées ensemble. Port A : manette 1, crayon, sonnerie du modem. Port B : manette 2, Shift, Ctrl, Lock.
- Cartouche : lue par le port A de U72 ; CA2 fait avancer l'adresse, CB2 de U75 la remet à zéro.

## Cassette

- Horloges de l'ACIA d'après le schéma : 19 200 Hz en réception ; en émission, 19 200 Hz si le bit 4 de REG1 est à 1, 1 200 Hz sinon.
- D'après le moniteur V2R1 : 1 200 bauds, 8 bits, 2 bits d'arrêt. Un bloc contient début, fin et lancement (6 octets, poids fort d'abord), les données
  jusqu'à la fin non comprise, puis un octet : 0 termine, toute autre valeur annonce un autre bloc. Il n'y a pas de somme de contrôle.
- 1 300 Hz pour 1 et 2 100 Hz pour 0, d'après le générateur de bandes du dépôt Apollo_7_Squale.
- Essayé : les trois WAV de J.-F. Del Nero (Hello World, Intro, Technical Demo) par la commande E ; bande faite par S, relue par C et E.
- Démodulateur propre à l'émulateur, qui ne copie pas les filtres de l'EFB7510 : seuils et délai de porteuse (10 ms) sont supposés.
- L'EFB7510 est supposé recevoir la voie à 1 200 bauds quel que soit le bit 4 de REG1.
- Le départ automatique de la bande est une commodité, absente de la vraie machine.

## Disquettes

- Carte d'après son schéma (dépôt Apollo_7_Squale, encore en brouillon) : WD1770 à 8 MHz sur F080-F087, PIA 6821 sur F088-F08F. Port B : bits 3 à 0
  lecteurs 1 à 4, bit 4 face, bit 5 simple densité. DRQ et INTRQ ne sont pas reliés : tout programme doit scruter l'état.
- D'après le moniteur V2R1 : la présence de la carte est vérifiée en relisant F08A. À l'allumage comme par `D`, il lit piste 0, secteur 1 en $C100 et l'exécute.
  Par défaut, 10 secteurs par face en simple densité et 16 en double ; un numéro plus grand désigne la face 1.
- Essayé avec les fonctions du moniteur : formatage, écriture, vérification et lecture, en simple et en double densité, puis démarrage.
- FLEX et Forth-83 (`OS_FORTH.imd`) : démarrage, calcul, `CAT`, et `O,ESSAI,CAT` dont les sept secteurs, leur chaînage et l'entrée du catalogue ont été
  relus dans l'image. Une seule disquette essayée ; `COPY`, `RENAME`, `LIST` et `CAT` sur le second lecteur l'ont été avec une disquette de SQLDOS (`make test-sqldos-origine`), pas `FORMAT`.
- Débit réel : un octet toutes les 28 ou 56 cycles, octets perdus compris. Secteurs répartis également sur le tour, dans l'ordre du fichier.
- Sans disquette dans le lecteur, une lecture ne se termine jamais, faute d'impulsion d'index ; l'auteur du schéma de la carte
  arrive à la même conclusion pour la vraie machine.
- Absent : lecture de piste ($E0), somme de contrôle rendue par la lecture d'adresse. Déduit et non mesuré : délais avant le premier octet.

## Écrans comparés à MAME 0.277, avec les mêmes fichiers

- Accueil du moniteur (image 150) et commande `M F100` (image 400) : aucun pixel de différence. Vérifié par `tests/test_rom.sh`.
- Squale Intro et Squale Technical Demo : mêmes écrans, mais pas au même instant. À l'image 600, 900 et 249 pixels diffèrent.
  L'écart de la démo technique tombe à 31 pixels à l'image 599 et croît de part et d'autre : c'est surtout un décalage d'environ une image,
  l'écran étant en cours de tracé. Le reste n'est pas expliqué. L'intro affiche un compteur, que ce décalage change.

## Écarts choisis avec MAME

- Demi-intensité : 150 sur 255, d'après une mesure à l'oscilloscope sur un vrai Squale (rapport 0,59). MAME utilise 127. Les comparaisons
  d'écrans ci-dessus restent exactes, à cette valeur près.
- SBASIC 2.37 : mêmes lignes tapées ici et dans MAME 0.277. `DRAW` : aucun point de différence ; cercle par `ARC` : 62 points, dus au sens de tracé ci-dessous.
- Droites : tracées du point de départ vers l'arrivée. MAME trace toujours dans le sens croissant, ce qui peut déplacer des points.
- Vecteurs hors de l'écran : coupés, sauf si le bit 3 de CTRL1 (écran cyclique) est à 1. MAME les replie toujours.
- Manettes : contacts à la masse, donc actifs à 0 d'après le schéma. MAME les lit actifs à 1. À vérifier avec un jeu.

## Non vérifié ou absent

- Image de 312 lignes, dont 256 visibles : confirmé par la notice. MAME place le retour de trame à la ligne 250.
- Durées de l'EF9365 : celles de la notice, arrêts pendant l'affichage et le rafraîchissement compris ; jamais mesurées sur une vraie puce.
  Les points s'écrivent un par un, X et Y avancent avec eux, dans la couleur que REG1 contient à cet instant ; MAME et Phosquale avant 0.30.0 tracent tout d'un coup.
  Effacement et remplissage suivent le balayage : changer la couleur en route fait des bandes. Déduit de la notice, qui décrit une puce sans couleur, et de la
  note NA-035A, où le registre de couleur alimente directement la mémoire ; jamais vu sur un vrai Squale.
  Supposés : l'ordre des points d'un caractère, par colonnes, en montant puis en descendant ; une commande donnée trop tôt, que la notice interdit, termine
  d'un coup le tracé en cours.
  À observer sur un vrai Squale : le moniteur V2R1 change parfois la couleur avant la fin d'un caractère tracé dans la couleur du fond ; quand l'affichage
  retarde la puce, ses derniers points prennent la couleur suivante. Vu dans 22 des 600 suites tirées au hasard de `make comparaison` ; SQLMON attend toujours.
- Confirmés par la notice : avance de 4 colonnes après un pavé 4 x 4 (MAME : 5), vecteurs spéciaux à la plus grande des deux longueurs (MAME : DELTAX).
- Bits 2 et 3 de CTRL1 : rôles confirmés par la notice. L'écriture rapide (bit 2) supprime l'affichage : lignes noires, et tracés qui ne s'arrêtent plus que pour le rafraîchissement.
- `charset_ef9365.rom` : le fichier de 2015 (CRC `22be2908`) est faux, 18 caractères y ont trois points parasites en bas à gauche.
  Le dessin de la notice Thomson (page 23), relevé point par point, donne le CRC `8d3053be`, celui que MAME attend.
- PIA : CB1 de U72 (acquittement de l'imprimante) lève son indicateur ; les autres entrées C1 sont sans effet.
- Modem : le bit 5 de REG1 prend la ligne et lance l'appel TCP, le remettre à 0 raccroche. Horloges du schéma : réception à 1 200 bauds, émission à 75 si le
  bit 4 est à 0. Supposés : porteuse une demi-seconde après la connexion, ligne en 7 bits, parité paire. Le bit 8 reçu est ignoré ; les commandes Telnet sont
  retirées sans réponse. Absents : numérotation, sonnerie, appels entrants, émission à 1 200 bauds vers le réseau. Essayé avec un serveur local
  (`tests/test_modem.c`) et le terminal maison ; jamais avec un vrai service Minitel, ni avec SQTEL.
- Imprimante : brochage du schéma KiCad, protocole de la source du moniteur 1.2B (octet pris au front descendant de CB2). Essayée avec SBASIC (`PLIST`),
  FLEX (`P,CAT`) et le Forth. Acquittement en 100 µs environ, choisi et non mesuré : jamais occupée, la vitesse réelle n'est pas rendue. Une imprimante
  branchée pendant qu'un programme attend le libère (supposé).
- Pages Epson : modèle repris de Phosphector, jamais comparé à une vraie feuille de MT-80 ; dessin des caractères différent. Non rendus : chasse
  proportionnelle, caractères redéfinis. RC avance d'une ligne, un LF qui le suit est absorbé. Aucun programme graphique du Squale n'a été essayé.
- Crayon lumineux : séquence de la notice (p. 18 et 19) : image suivante, front du crayon ou fin d'affichage, cycle de retard dans XLP, bit 0 de XLP
  et de l'état, interruption. Le moniteur 2R1 retranche ce retard, ce qui le confirme. Supposés : le seuil de luminosité (blanc, jaune, cyan, vert, rouge et
  magenta vus, bleu et noir non), la tache de deux points, l'interrupteur actif à la masse. L'écran blanc de la commande `$08` agit sur la mesure,
  mais n'est pas dessiné : répété, il ferait clignoter tout l'écran.
- XPEN doublé : le moniteur 2R1 calcule `(XLP - 2) x 2`, juste pour 512 points par ligne. FMAT est à la masse sur le schéma, soit 256 points. Écart
  attribué au moniteur d'après la notice ; à vérifier sur un vrai Squale.
- Son : jamais comparé à une vraie machine.
