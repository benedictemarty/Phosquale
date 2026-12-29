# Journal de SQLMON, le moniteur libre

## Fichiers lus

- `SPEC.md` (cinq versions ; la troisième et la quatrième précisent SWI 20, 36, 39, 3B et le code 01, puis corrigent les durées de la musique ; la dernière ajoute les 64 colonnes, section 6.1), `MATERIEL.md`, `exemple.c`, `asm6809.c`.
- `src/machine.c`, `src/video/ef9365.c`, `src/io/` : `keyboard.c`, `wd1770.c`, `acia6850.c`, `pia6821.c`, le début de `printer.c` ; `src/audio/ay8910.c`, `src/storage/` : `disk.c`, `tape.c`, la fin de `state.c` ; le début de `src/cpu/m6809.c`.
- `include/` : les en-têtes de ces fichiers, `squale.h`, `modem.h`, le début de `font5x7.h`.
- Pas lus : `src/bootrom.c`, l'interface, le débogueur. Rien hors du dossier.

## Organisation

- `moniteur.asm` inclut : `variables.inc`, `commun.inc` (assemblé dans les deux banques), puis en banque 0 `systeme.inc`, `texte.inc`, `texte64.inc`, `clavier.inc`, `commandes.inc`, et en banque 1 `disque.inc`, `graphique.inc`, `divers.inc`, `police.inc`.
- **64 colonnes** : `texte64.inc` tient les cases et les couleurs, `police.inc` dessine (trois octets par caractère, un par colonne). Un pavé de 4 x 4 agrandi deux fois en hauteur efface la case, puis un vecteur vertical trace chaque suite de points. La banque 0 appelle la banque 1 par `.vers1`, dans le bloc commun.
- RAM en 64 colonnes, à la place des cases du 40 : trois octets par ligne (deux jeux de couleurs, un état), puis 1 600 cases d'un octet, code sur 7 bits et jeu au bit 7.
- Bloc commun en $F100 : entrées directes, répartiteur, changement de banque, interruptions. $FFF0 vaut $00 ou $80 : c'est ainsi que le code sait dans quelle banque il est. Un SWI rend la banque trouvée à l'entrée.
- Les entrées directes bâtissent la même pile qu'un SWI et ne passent pas par le vecteur $EFFC.
- RAM : pile $E600-$E707 (S de départ $E6C8), cases de l'écran $E708-$EED7 (code et couleurs), graines du remplissage et zone de travail $EED8-$EF5F, variables $EF60-$EFBE.
- Un appel se sert de moins de 100 octets de la pile de l'appelant. Les masques de l'appelant sont rétablis pendant le SWI.

## Octets libres

Banque 0 : 1. Banque 1 : 0. Pour loger les 64 colonnes, du code a été resserré sans changer d'effet (accents aux fins communes, SWI 47 passé en banque 1, petites réécritures). Toute addition demandera d'abord de la place.

## Choix faits quand la spécification se tait

- **SWI 03** ne balaie pas le clavier tant qu'un caractère attend ; un seul caractère du clavier est gardé, en plus des 8 de SWI 43.
- **F103** garde le verrouillage, les unités et la date ; il remet le jaune sur bleu sombre et coupe l'imprimante de son dernier acquittement.
- **F100** masque IRQ et FIRQ, remet le vecteur SWI, les puces et la fenêtre entière, garde l'écran.
- **06** impossible (zéro, bornes inversées, plus de 25 ou 40) : ignoré.
- **09** en fin de dernière ligne : fait défiler, comme un caractère. **0B** en haut : dernière ligne, même colonne.
- **SWI 24 et 25** écrivent aussi tout de suite REG1 et CTRL2. Couleur graphique de départ : jaune.
- **SWI 29** : la fenêtre graphique n'est rangée nulle part, puisque rien ne permet de la relire.
- **SWI 10** avec B = 0 : défait l'unité. B de 3 à 8 : lecteur (2 - B) modulo 4.
- **SWI 12** : un échec laisse l'unité courante inchangée ; un pilote inconnu (ni 1 ni 3) est un échec.
- **SWI 13 à 1F et F113** : B = 0 en cas de succès (2026.3 ; gardé auparavant). En cas d'erreur, B = état du WD1770 limité aux bits 6, 4, 3 et 2 : le bit 7 (moteur) n'est pas une erreur. $0F : pas d'unité ou de carte. Quatre essais, en repassant par la piste 0 ; un seul si la disquette est protégée ou si le temps limite de trois secondes est dépassé.
- **SWI 17** : la face n'est pas un paramètre ; elle vient du premier numéro de secteur trouvé dans l'image (après $FE), comparé au nombre de secteurs par face.
- **Lecteurs** : `MATERIEL.md` ne dit pas quel bit du port B va à quel lecteur ; suivi de `machine.c`, bit 3 pour le lecteur 0.
- **SWI 32** : les points qui ont déjà la couleur courante arrêtent aussi le remplissage.
- **SWI 35** : les codes hors de $20-$7F avancent sans rien dessiner. **35 et 36** ne changent pas le point courant.
- **Segments coupés** : tracés point par point, aux mêmes places que l'EF9365, pointillé compris.
- **SWI 3B**, B = 4, ajouté : fin d'émission, une demi-seconde, RTS au repos. Le premier octet est attendu dix secondes et non deux, car trois secondes de porteuse le précèdent.
- **SWI 3B** : Z et C toujours contraires au retour, B = 4 compris.
- **SWI 20 et 21** : les cases effacées ont le noir pour fond ; un texte écrit ensuite sans effacer pose ses pavés dans la couleur de fond du texte.
- **01 dans une fenêtre** : ligne avant la fenêtre ou colonne après : rien ; ligne après : la colonne seule ; colonne avant : la première de la fenêtre.
- **SWI 36** : lettre et chiffres pris modulo 8 et 4, donc aucun caractère n'arrête la chaîne ; seul un groupe incomplet, à la fin, est laissé.
- **Musique** : durées de la section 4.4, à 3 % ou 2 ms près : son proportionnel au tempo, silence final fixe, tables `parts` de `divers.inc`. Un réglage hors limites est ignoré.
- **Air d'essai** : 1,70 s mesurée, pour 1,7 s demandée. La contradiction de la version précédente de la spécification est levée.
- **Commande M** : la page $F000-$F0FF est montrée à $FF sans être lue.
- **Cartouche vue comme un disque** (2026.3) : trois écarts, trouvés avec des cartouches FLEX qui n'exécutaient pas leur `STARTUP.TXT` : l'ordre des unités, la place des secteurs dans la cartouche, et B après une réussite. Les règles viennent de mesures faites sur l'original exécuté comme une boîte noire (SWI 11 à 1F, cartouche dont chaque bloc porte son numéro), sans lecture de son code.
- **Vitesse des lectures** (2026.4) : deux retards sur l'original, mesurés de l'extérieur. La cartouche repartait du début à chaque secteur : 66 000 à 100 000 cycles en moyenne par secteur dans les cartouches SQpix, contre 6 000 environ pour un secteur qui suit. Le démarrage sur disquette attendait le moteur : 1 164 330 cycles, 114 365 maintenant, 257 587 pour l'original. **Jamais essayé avec un vrai lecteur** : si le disque n'a pas pris sa vitesse, la première lecture peut échouer ; elle est refaite, quatre fois en tout.
- **D** : le message d'échec est « Disquette illisible ».
- **$1F en 64 colonnes** : le code qui suit un autre `$1F` est traité comme le premier, donc `$1F $1F $36` change la largeur. Demander la largeur déjà en service efface l'écran.
- **06 en 40 colonnes** : une colonne nulle reste une fenêtre impossible.
- **Couleurs en 64 colonnes** : quand le curseur passe sur une case, elle est redessinée dans les couleurs que sa ligne a gardées. Un défilement de fenêtre plus étroite que l'écran redessine toute la fenêtre et mêle les jeux de la ligne qui monte à ceux de la ligne qui la reçoit.
- **Police** : 0 rond, O carré, Q carré à queue ; N en forme de porte, la moins réussie des lettres, mais distincte de M, H et W.

## Écarts et limites connus

- **Accents** : LF prend jusqu'à 2 604 cycles quand le curseur quitte ou couvre un accent (723 sur du vide, 993 sur du texte, pour 1 000 permis). Un écran fait seulement d'accents défile en 800 000 cycles ; avec un accent sur 25 caractères, 193 000 (200 000 permis).
- **Durées en 64 colonnes** (cycles) : **deux limites ne sont pas toujours tenues.** Caractère : 1 381 en moyenne sur une case vide, mais 1 806 au pire, pour 1 500 permis ; jusqu'à 2 636 devant un caractère, car le curseur oblige à redessiner la case voisine. LF : 1 311 sur du vide, mais 2 452 quand le curseur quitte et couvre du texte, pour 1 500 permis. L'essai `durees64` contrôle donc la moyenne et un plafond de 1 900 pour le caractère, et le LF sur du vide ; il affiche le reste. L'attente de la puce compte pour moins d'un cinquième : le reste est la préparation et la recherche des suites de points. Une police rangée par suites de points irait plus vite, mais elle ne tient pas dans la place qui reste.
- Tenues : défilement d'un listage de 349 773 à 350 053 selon l'instant du démarrage (351 000 permis, marge presque nulle), page pleine de 1 003 687 à 1 052 666 (1 200 000), effacement 90 107 (130 000).
- **Durées en 40 colonnes**, avant et après cet ajout : caractère 1 708 et 1 735 ; LF sur du vide 718 et 723, sur du texte 988 et 993 ; défilement 192 763 et 192 076 ; effacement 80 044 et 80 000.
- **Remplissages** : 2,5 s pour l'écran entier, 51 s pour un peigne de 128 dents. Environ 1 070 graines tiennent en RAM ; les graines périmées sont retirées quand la place manque. Au-delà, le remplissage est incomplet : constaté sur des semis de points au hasard (de 78 à 98 % de la zone) et sur une grille d'un point sur deux (53 %). Il finit toujours et ne déborde pas.
- **Remplissage et texte, en 64 colonnes** : les cases prises par un gros remplissage sont remises à espace à la fin.
- **Remplissage et texte, en 40 colonnes** : un très gros remplissage prend la place des cases du bas de l'écran ; elles redeviennent des espaces quand elles sont redessinées, et deux cases voisines dans cet état ne sont pas repeintes par un défilement.
- **Arcs** : segments de trois degrés, à 1,25 point près (plus 0,08 % du rayon).
- **Cloche et Shift** : tout ce qui touche au clavier demande qu'un programme lise ou teste ; une touche appuyée et relâchée pendant un long calcul est perdue.
- **Imprimante absente** : SWI 04 la dit prête et SWI 02 revient jusqu'au premier octet parti ; l'original la dit occupée et attend.
- **Essais et description** : les essais suivent SPEC.md ; une erreur de celle-ci leur échappe, comme la place des secteurs de la cartouche jusqu'à la version 2026.2.
- Rien n'a été essayé sur une vraie machine.

## Outils

- Aucun défaut trouvé dans l'assembleur ni dans l'émulateur ; aucun des deux n'a été modifié.
- `exemple.c` : après son SWI 01, le processeur reste dans la boucle de $2002 ; la frappe qui suit n'est donc lue par personne et `page.ppm` ne montre pas la commande M.
- Une carte de disquettes branchée après le démarrage (`fdc_on` mis plus tard) n'est pas initialisée : il faut un RESET ou F103.

## Essais

`essai.c` : 20 groupes, 48 375 711 contrôles (surtout le mélangeur, à chaque instruction pendant les notes). Un nom de groupe en second paramètre n'exécute que lui, avec quelques mesures. Contre-épreuve pour Shift : sans la relecture de l'AY après les rebonds, les essais du clavier échouent. De même, en remettant une à une les anciennes versions de SWI 3B, de la musique, de SWI 20, de 01 et de SWI 36, `essai` échoue à chaque fois.

Les groupes `colonnes` et `durees64` couvrent les 64 colonnes : l'écran est comparé point par point à un modèle, sur des suites choisies puis au hasard. `police.png` est une copie d'écran, agrandie trois fois.
