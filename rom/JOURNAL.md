# Journal de SQLMON, le moniteur libre

## Fichiers lus

- `SPEC.md` (cinq versions ; la troisième et la quatrième précisent SWI 20, 36, 39, 3B et le code 01, puis corrigent les durées de la musique), `MATERIEL.md`, `exemple.c`, `asm6809.c`.
- `src/machine.c`, `src/video/ef9365.c`, `src/io/` : `keyboard.c`, `wd1770.c`, `acia6850.c`, `pia6821.c`, le début de `printer.c` ; `src/audio/ay8910.c`, `src/storage/` : `disk.c`, `tape.c`, la fin de `state.c` ; le début de `src/cpu/m6809.c`.
- `include/` : les en-têtes de ces fichiers, `squale.h`, `modem.h`, le début de `font5x7.h`.
- Pas lus : `src/bootrom.c`, l'interface, le débogueur. Rien hors du dossier.

## Organisation

- `moniteur.asm` inclut : `variables.inc`, `commun.inc` (assemblé dans les deux banques), puis en banque 0 `systeme.inc`, `texte.inc`, `clavier.inc`, `commandes.inc`, et en banque 1 `disque.inc`, `graphique.inc`, `divers.inc`.
- Bloc commun en $F100 : entrées directes, répartiteur, changement de banque, interruptions. $FFF0 vaut $00 ou $80 : c'est ainsi que le code sait dans quelle banque il est. Un SWI rend la banque trouvée à l'entrée.
- Les entrées directes bâtissent la même pile qu'un SWI et ne passent pas par le vecteur $EFFC.
- RAM : pile $E600-$E707 (S de départ $E6C8), cases de l'écran $E708-$EED7 (code et couleurs), graines du remplissage et zone de travail $EED8-$EF5F, variables $EF60-$EFBE.
- Un appel se sert de moins de 100 octets de la pile de l'appelant. Les masques de l'appelant sont rétablis pendant le SWI.

## Octets libres

Banque 0 : 253. Banque 1 : 104. Le mode 64 colonnes (2026.2 à 2026.4), absent de l'original, a été retiré en 2026.5 pour rendre cette place ; son code reste dans l'historique du dépôt.

## Choix faits quand la spécification se tait

- **SWI 03** ne balaie pas le clavier tant qu'un caractère attend ; un seul caractère du clavier est gardé, en plus des 8 de SWI 43.
- **F103** garde le verrouillage, les unités et la date ; il remet le jaune sur bleu sombre et coupe l'imprimante de son dernier acquittement.
- **F100** masque IRQ et FIRQ, remet le vecteur SWI, les puces et la fenêtre entière, garde l'écran.
- **09** en fin de dernière ligne : fait défiler, comme un caractère. **0B** en haut : dernière ligne, même colonne.
- **SWI 24 et 25** écrivent aussi tout de suite REG1 et CTRL2. Couleur graphique de départ : jaune.
- **SWI 29** : la fenêtre graphique n'est rangée nulle part, puisque rien ne permet de la relire.
- **SWI 12** : un échec laisse l'unité courante inchangée ; un pilote inconnu (ni 1 ni 3) est un échec.
- **SWI 13 à 1F et F113** : B = 0 en cas de succès (2026.3 ; gardé auparavant). En cas d'erreur, B = état du WD1770 limité aux bits 6, 4, 3 et 2 : le bit 7 (moteur) n'est pas une erreur. $0F : pas d'unité ou de carte. Quatre essais, en repassant par la piste 0 ; un seul si la disquette est protégée ou si le temps limite de trois secondes est dépassé.
- **SWI 17** : la face n'est pas un paramètre ; elle vient du premier numéro de secteur trouvé dans l'image (après $FE), comparé au nombre de secteurs par face.
- **Lecteurs** : `MATERIEL.md` ne dit pas quel bit du port B va à quel lecteur ; suivi de `machine.c`, bit 3 pour le lecteur 0.
- **SWI 32** : les points qui ont déjà la couleur courante arrêtent aussi le remplissage.
- **SWI 35** : les codes hors de $20-$7F avancent sans rien dessiner.- **Segments coupés** : tracés point par point, aux mêmes places que l'EF9365, pointillé compris.
- **SWI 3B**, B = 4, ajouté : fin d'émission, une demi-seconde, RTS au repos. Le premier octet est attendu dix secondes et non deux, car trois secondes de porteuse le précèdent.
- **SWI 3B** : Z et C toujours contraires au retour, B = 4 compris.
- **SWI 20 et 21** : les cases effacées ont le noir pour fond ; un texte écrit ensuite sans effacer pose ses pavés dans la couleur de fond du texte.
- **SWI 36** : lettre et chiffres pris modulo 8 et 4, donc aucun caractère n'arrête la chaîne ; seul un groupe incomplet, à la fin, est laissé.
- **Musique** : durées de la section 4.4, à 3 % ou 2 ms près : son proportionnel au tempo, silence final fixe, tables `parts` de `divers.inc`. Un réglage hors limites est ignoré.
- **Air d'essai** : 1,70 s mesurée, pour 1,7 s demandée. La contradiction de la version précédente de la spécification est levée.
- **Commande M** : la page $F000-$F0FF est montrée à $FF sans être lue.
- **Cartouche vue comme un disque** (2026.3) : trois écarts, trouvés avec des cartouches FLEX qui n'exécutaient pas leur `STARTUP.TXT` : l'ordre des unités, la place des secteurs dans la cartouche, et B après une réussite. Les règles viennent de mesures faites sur l'original exécuté comme une boîte noire (SWI 11 à 1F, cartouche dont chaque bloc porte son numéro), sans lecture de son code.
- **Vitesse des lectures** (2026.4) : deux retards sur l'original, mesurés de l'extérieur. La cartouche repartait du début à chaque secteur : 66 000 à 100 000 cycles en moyenne par secteur dans les cartouches SQpix, contre 6 000 environ pour un secteur qui suit. Le démarrage sur disquette attendait le moteur : 1 164 330 cycles, 114 365 maintenant, 257 587 pour l'original. **Jamais essayé avec un vrai lecteur** : si le disque n'a pas pris sa vitesse, la première lecture peut échouer ; elle est refaite, quatre fois en tout.
- **D** : le message d'échec est « Disquette illisible ».

## Comparaison automatique avec l'original (2026.5)

`make comparaison [GROUPE=texte]` fait exécuter les mêmes suites d'appels tirées au hasard aux deux moniteurs, vus de l'extérieur : registres, écran, puces. `tests/comparaison.c`, douze groupes ; un sixième argument réduit chaque suite fautive au plus court. Il faut `roms/sqmon_2r1.bin`, non fourni.

Corrigé d'après elle : les codes 12 et 1F, jusque-là ignorés ; 01, 06, 0A, 0C, 0F, 10 et 1E ; la couleur et le point courant partagés entre texte et tracés ; SWI 10, 11, 13, 16, 1F, 20, 22, 24, 2F, 35, 36, 43 et 47. SWI 11 avec B nul change la densité : la documentation et les versions précédentes disaient l'inverse, et FORMAT de SQLDOS s'y trompait.

Écarts gardés :

- le fond de chaque case est retenu, F103 remet tout à zéro ;
- ce qui sort de l'écran est coupé (2A, 2B, 2C, 2F, 35), les arcs sont plus justes ;
- colonne 0 dans 01 : colonne 1 ; l'original met le curseur hors de l'écran ;
- masques d'interruption rendus intacts ; imprimante absente : SWI 04 et 02 reviennent ;
- secteur introuvable : quatre essais, donc plus long ; cartouche au-delà du bloc 255 : erreur ;
- 16 ou 1F juste après un changement d'unité ou de densité : l'original garde l'ancien lecteur ;
- SWI 12 refuse un pilote inconnu ;
- SWI 32 s'arrête aux points déjà de la couleur courante : l'original ne finit pas, 33 fois sur 34 ; SWI 31 remplit juste, l'original se trompe 22 fois sur 26 ;
- 0A après un 0F lancé de dehors en ligne 25 : reste en ligne 25, l'original sort de l'écran ;
- octet d'option de SWI 11 sur cartouche.

**Effacements (2026.9).** Écart gardé jusque-là par le comparateur, qui effaçait en mode page, sans qu'il figure dans la liste : sur la dernière ligne, l'original défile. Vu avec Dynastar. Mesuré en envoyant les mêmes octets aux deux moniteurs ; règles dans la spécification. Le comparateur efface maintenant dans tous les modes. Restent, comme avant, quelques points au bord des accents.

## Écarts et limites connus

- **Accents** : LF dépasse les 1 200 cycles permis quand le curseur quitte ou couvre un accent, et un écran fait seulement d'accents défile bien au-delà des 200 000 permis (chiffres ci-dessous).
- **Durées** (cycles, au pire) : caractère 2 076 ; LF 871 sur du vide, 1 141 sur du texte, 2 752 sur un accent ; défilement 194 209, tout en accents 801 933 ; effacement 107 439. En moyenne, un caractère prend 952 cycles (original : 1 465), un accent 1 602 (3 106).
- **Remplissages** : 2,5 s pour l'écran entier, 51 s pour un peigne de 128 dents. Environ 1 070 graines tiennent en RAM ; les graines périmées sont retirées quand la place manque. Au-delà, le remplissage est incomplet : constaté sur des semis de points au hasard (de 78 à 98 % de la zone) et sur une grille d'un point sur deux (53 %). Il finit toujours et ne déborde pas.
- **Remplissage et texte** : un très gros remplissage prend la place des cases du bas de l'écran ; elles redeviennent des espaces quand elles sont redessinées, et deux cases voisines dans cet état ne sont pas repeintes par un défilement.
- **Arcs** (2026.6) : segments de 5,6, 11,25 ou 22,5 degrés selon le rayon, 2,8 au-delà de 255 points, à 1,25 point près (plus 0,08 % du rayon). Un quart de tour est calculé d'avance, le reste s'en déduit.
- **Vitesse des tracés** (2026.6), en cycles, l'original entre parenthèses : point 312 (260), segment 500 (569), cercle 9 300 à 36 300 selon le rayon et le départ (59 000 à 62 000 ; 223 000 en 2026.5), couleur d'un point 359 (281), motif de un à six traits 792 en moyenne (813 ; 1 427 avant 2026.8). Une bonne moitié d'un point est le passage par SWI, à travers les deux banques.
- **Cloche et Shift** : tout ce qui touche au clavier demande qu'un programme lise ou teste ; une touche appuyée et relâchée pendant un long calcul est perdue.
- **SWI 36** (2026.8) : un trait est un vecteur court de l'EF9365, en une commande ; la puce tient la position et coupe aux bords. Cent traits : 8 400 cycles au plus, 58 600 auparavant. Un bloc de 85 traits qui part à plus de 256 points de l'écran est suivi plume levée, sinon les 12 bits de la puce le ramèneraient sur l'écran. Suppose que X et Y se relisent sur une vraie puce comme dans l'émulateur.
- **SWI 03 à l'appui et au relâchement d'une touche** (2026.7) : 5 000 cycles, 12 000 auparavant, plus qu'un caractère du modem (7 291), qui se perdait. La touche est surveillée en continu pendant 5 ms ; relâchée seulement si elle est restée ouverte tout ce temps. L'original répond en 222 cycles, et c'est son SWI 00 qui attend, jusqu'à 321 000.
- **Imprimante absente** : SWI 04 la dit prête et SWI 02 revient jusqu'au premier octet parti ; l'original la dit occupée et attend.
- **Essais et description** : les essais suivent SPEC.md ; une erreur de celle-ci leur échappe, comme la place des secteurs de la cartouche jusqu'à la version 2026.2.
- Rien n'a été essayé sur une vraie machine.

## Outils

- Aucun défaut trouvé dans l'assembleur ni dans l'émulateur ; aucun des deux n'a été modifié.
- `exemple.c` : après son SWI 01, le processeur reste dans la boucle de $2002 ; la frappe qui suit n'est donc lue par personne et `page.ppm` ne montre pas la commande M.
- Une carte de disquettes branchée après le démarrage (`fdc_on` mis plus tard) n'est pas initialisée : il faut un RESET ou F103.

## Essais

`tests/test_rom_libre.c` : 19 groupes, 48 249 884 contrôles (surtout le mélangeur, à chaque instruction pendant les notes). Un nom de groupe en second paramètre n'exécute que lui, avec quelques mesures. Contre-épreuve pour Shift : sans la relecture de l'AY après les rebonds, les essais du clavier échouent. De même, en remettant une à une les anciennes versions de SWI 3B, de la musique, de SWI 20, de 01 et de SWI 36, `essai` échoue à chaque fois.
