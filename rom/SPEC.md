# Moniteur libre du Squale : spécification

Sert à écrire, **sans avoir vu l'original**, une ROM de 8 Kio qui remplace le moniteur SQMON V2R1. Elle décrit ce qu'un programme peut constater, jamais comment
l'original s'y prend. Origine de chaque point :

- **[D]** documentation technique publiée par Didier Cugy (Lettre Micro n° 1, reprise par vieuxordis.com) ;
- **[O]** observé de l'extérieur, en appelant l'original comme une boîte noire : registres, écran, puces ;
- **[S]** schéma de la machine ;
- **[C]** choix fait ici.

Celui qui écrit cette spécification a lu l'original ; il n'écrit donc pas le code. Celui qui programme ne reçoit que ce fichier, `MATERIEL.md` et l'émulateur.

## 1. Image ROM

- 8192 octets : banque 0 puis banque 1, 4 Kio chacune, vues de $F000 à $FFFF. $F000-$F0FF est masqué par les entrées-sorties : inutilisable. [S]
- Bit 7 de REG1 ($F010, écriture seule) : 0 banque 0, 1 banque 1. À la mise sous tension, REG1 vaut 0. Les vecteurs $FFF2-$FFFF doivent être bons dans les deux banques. [S]
- REG1 porte aussi la couleur, le modem et le voyant Lock : en garder une copie en RAM. Un programme peut écrire lui-même dans $F010. [S]
- RAM du système : $E600-$EFFF. Ne rien écrire ailleurs, sauf $C100-$C1FF au démarrage et là où l'appelant le demande. [D]

## 2. Vecteurs et date en RAM [D]

| Adresse | Contenu |
|---|---|
| EFE0-EFE1 | drapeau de date, mis à 0 au démarrage à froid ; les programmes le lisent et l'écrivent |
| EFE2-EFF3 | date `JJ/MM/AA` terminée par $04 ; écrite par les programmes |
| EFF4, EFF6, EFF8, EFFA, EFFC, EFFE | SWI3, SWI2, FIRQ, IRQ, SWI, NMI : adresse du traitement |

Chaque vecteur matériel saute par la case correspondante, sans rien empiler de plus. Par défaut, SWI mène au répartiteur, les autres à un simple RTI [C]. Les programmes
remplacent IRQ, NMI et SWI3 [O].

## 3. Entrées directes [D]

Appelées par JSR. Toutes gardent B, X, Y, U, S et DP, quel que soit DP à l'appel [O].

| Adresse | Rôle | Retour [O] |
|---|---|---|
| F100 | entrée à chaud : invite du moniteur | aucun |
| F103 | initialise les entrées et sorties, efface l'écran | A gardé |
| F106 | attend un caractère, sans écho | A = code |
| F109 | attend un caractère, avec écho | A = code |
| F10C | teste le clavier | Z = 0 si un caractère attend ; A gardé |
| F10F | affiche A | A gardé |
| F113 | lit un secteur : A piste, B secteur, X destination | comme SWI $14 |

## 4. SWI

`SWI` suivi d'un octet de numéro ; au retour, l'exécution reprend après cet octet. Doit marcher avec un S quelconque en RAM, un DP quelconque, interruptions permises ou
non. Registres et CC sont tous rendus intacts, sauf ce qui est indiqué. Un numéro sans fonction ne fait rien. Un programme peut appeler un SWI depuis sa routine d'interruption
seulement s'il n'en a pas interrompu un autre [C].

### 4.1 Base

| N° | Rôle |
|---|---|
| 00 | attend un caractère, dans A |
| 01 | affiche A |
| 02 | imprime A ; attend l'imprimante |
| 03 | Z = 0 si un caractère attend au clavier |
| 04 | Z = 0 si l'imprimante est prête |
| 09 | retour au moniteur |
| 40 | affiche le message en X, terminé par $04 (non affiché) |
| 41 | saut de ligne : CR et LF |
| 42 | affiche A en deux chiffres hexadécimaux, majuscules |
| 43 | ajoute A aux caractères à lire, avant ceux du clavier ; au moins 2 en attente [O], 8 souhaités [C] ; file pleine : perdu |

### 4.2 Disques

Quatre unités logiques, 0 à 3. Chacune a un bloc de cinq octets : [D]

| Octet | Disquette | Cartouche (« rom pack ») |
|---|---|---|
| 0 | type du pilote : 1 [O] | type 3 [O] |
| 1 | bit 6 densité de la piste 0 (1 = double) ; bit 5 pas simple (1) ou double (0, lecteur 80 pistes, disquette 40) ; bit 3 densité courante (1 = double) ; bits 1-0 lecteur | 0 |
| 2 | bits 7-6 vitesse de déplacement (0 à 3, bits 1-0 des commandes du WD1770) ; bits 5-0 secteurs par face en simple densité | 0 |
| 3 | secteurs par face en double densité | 0 |
| 4 | piste courante du lecteur | piste courante |

Type 0 : unité non configurée.

L'ordre des unités dépend du démarrage [O]. Sur cartouche : 0 cartouche, 1 et 2 lecteurs 0 et 1. Sur disquette, ou à l'invite faute de programme : 0 et 1 lecteurs 0 et 1, 2 cartouche. L'unité 3 n'est jamais configurée.
Des programmes en dépendent : FLEX, lancé d'une cartouche, cherche `STARTUP.TXT` sur l'unité 0.

| N° | Entrée | Effet et retour |
|---|---|---|
| 10 | A unité, B unité physique, X et Y | associe. B de 1 à 8 : disquettes par défaut (1 : lecteur 1, 2 : lecteur 0) ; 9 : cartouche ; au-delà de 9, ou bit 7 à 1 : X et Y deviennent les octets 0 à 3. [D, bit 7 : C] |
| 11 | A unité, B | A = type du pilote, B = numéro physique ; type 1 et B non nul : la densité courante est inversée. Si B était nul, X et Y = octets 0 à 3 [D] |
| 12 | A unité | sélectionne. C = 0 si bon (Z = 1, B = 0) ; C = 1 (B = $0F, Z = 0) si l'unité n'existe pas, n'est pas configurée ou si la carte est absente. A gardé |
| 13 | A unité | sélectionne et revient en piste 0 |
| 14 | A piste, B secteur, X | lit 256 octets vers X, sur l'unité courante |
| 15 | A piste, B secteur, X | écrit 256 octets depuis X |
| 16 | | relit le dernier secteur utilisé, sans rien ranger |
| 17 | A piste, B premier secteur de la face (moniteur d'origine), X | formate la piste A : X désigne l'image complète de la piste, envoyée au WD1770 (commande d'écriture de piste) |
| 18 | A piste, B secteur | place la tête |
| 1F | X | lit le secteur courant vers X |

De 13 à 1F : Z = 1 et B = 0 si tout va bien [O, FLEX en dépend], sinon Z = 0 et B = état du WD1770 (bits 7 protégée, 6 : écriture protégée, 4 introuvable, 3 somme, 2 octet perdu). A et X gardés. Essayer plusieurs
fois avant d'échouer. Secteurs numérotés à partir de 1. Un secteur plus grand que le nombre par face est sur la face 1 et **garde son numéro** : 11 à 20 en simple
densité avec 10 secteurs par face. [O] Il y a exception : le secteur 0 de la piste 0 est lu tel quel.

Valeurs par défaut : piste 0 en simple densité, pas simple, densité courante simple, vitesse 1, 10 secteurs par face en simple densité, 16 en double. La densité de la piste 0 vient du bit 6, celle des autres du bit 3. [O]

Cartouche : blocs de 256 octets, lecture seule. Piste 0 : bloc = secteur / 2, arrondi en dessous, donc 1 donne le bloc 0, 3 le bloc 1, 5 le bloc 2. Autres pistes : bloc = 10 x piste + secteur - 8, donc piste 1 secteur 1
donne le bloc 3 ; le numéro de secteur n'est pas borné. [O, mesuré avec une cartouche dont chaque bloc porte son numéro ; la règle donnée ici jusqu'à la version 2026.2, 10 secteurs pleins dès la piste 0, était fausse.] Lire le bloc qui suit le dernier lu par SWI 14 ne remet pas le compteur à zéro ; tout autre bloc, si, car un programme peut avoir déplacé
le compteur (l'amorce de FLEX le fait) [O : l'original se fie au compteur dans tous les cas où SQLMON le fait, et dans quelques autres]. Au-delà du bloc 255 : erreur [C : l'original
reprend au bloc 0]. L'original rend l'erreur $90 quand les 256 octets lus ont tous le bit 7 à 1, comme sans cartouche [O] ; facultatif.

Moteur arrêté : lire et se déplacer pour lire n'attendent pas les six tours du WD1770 (bit 3 de la commande), une lecture ratée étant refaite [O pour le démarrage]. Écrire et formater les attendent, comme 13 et 18, qu'une écriture peut suivre [C].

Tout lecteur sélectionné reste choisi. L'absence de disquette se traduit par une attente sans fin du WD1770 sur certaines commandes : prévoir une durée limite [C].

### 4.3 Graphisme

256 x 256 points, origine en **bas** à gauche, coordonnées signées de 16 bits dans un bloc pointé par X, jamais modifié (sauf par 2E). Un « point courant » est gardé.

| N° | Bloc | Rôle |
|---|---|---|
| 20, 21 | | mode graphique : curseur éteint, écran effacé en noir ($F), trait continu ; les couleurs du texte et la couleur courante ne changent pas [O] |
| 22 | | mode texte : comme après F103 pour l'écran (fenêtre entière, effacée), couleurs du texte gardées |
| 23 | | remplit l'écran de la couleur courante |
| 24 | | couleur courante = A, bits 3-0, code de REG1 (0 blanc, 1 jaune, 2 magenta, 3 rouge, 4 cyan, 5 vert, 6 bleu, 7 noir, plus 8 : sombre) |
| 25 | | trait = A : 0 continu, 1 pointillé, 2 tirets, 3 mixte ; ce sont les bits 1-0 de CTRL2 de l'EF9365 |
| 29 | x0 y0 x1 y1 | fenêtre graphique : retenue, sans effet visible sur les tracés [O] |
| 2A | x y | point ; devient le point courant |
| 2B | x0 y0 x1 y1 | segment, extrémités comprises ; l'arrivée devient le point courant |
| 2C | x y | segment depuis le point courant |
| 2D | x y | déplace le point courant |
| 2E | x y | **écrit** le point courant dans le bloc |
| 2F | x y | A = couleur du point, 0 à 15 |
| 30 | x y | crayon : voir plus bas |
| 31 | x y | remplit de la couleur courante la zone de couleur uniforme qui contient le point (4 voisins) |
| 32 | x y, octet couleur | remplit depuis le point, jusqu'à la limite de la couleur donnée |
| 33 | xc yc angle xd yd | arc autour du centre depuis le point de départ, angle signé en dixièmes de degré, positif dans le sens inverse des aiguilles d'une montre ; 3600 : cercle. L'arrivée devient le point courant |
| 34 | xc yc angle | de même, depuis le point courant |
| 35 | x y, octets largeur, hauteur, direction, puis adresse et longueur (mots) | écrit une chaîne avec les caractères de l'EF9365 : largeur et hauteur 1 à 15 (P et Q de CSIZE, 0 vaut 16), direction 0 horizontale, 1 horizontale penchée, 2 verticale, 3 verticale penchée ; (x, y) : bas gauche du premier caractère ; avance de 6 x largeur. [O pour le bloc] |
| 36 | x y, adresse, longueur | motif : suite de traits de trois caractères, une lettre de direction puis deux chiffres de 0 à 3, **d'abord |dy|, ensuite |dx|** : `A03` trace trois pas à droite, `A30` ne bouge pas, `B12` monte d'un pas et avance de deux [O]. A droite, B droite-haut, C haut, D gauche-haut, E bas, F droite-bas, G gauche, H gauche-bas. Une chaîne mal formée s'arrête là [C] |

Ce qui sort de l'écran est coupé, sans jamais réapparaître de l'autre côté [C], y compris pour les segments très longs (jusqu'à ± 32767). 2F hors de l'écran rend la couleur
de fond [C]. Quand tout le segment est visible, employer les vecteurs de l'EF9365 : ils sont rapides, et le pointillé en dépend. Plus de 255 points dans une direction : en plusieurs vecteurs. Les
deux remplissages doivent finir quelle que soit la forme, au besoin de façon incomplète si la RAM du système ne suffit pas, et sans jamais rien déborder. Remplir une zone qui a déjà la bonne couleur ne fait rien.

Crayon (30), séquence dans `MATERIEL.md` : A = 0 attend que le crayon voie un point, 1 mesure une fois, 2 mesure une fois avec l'écran blanc (commande $08). Rend x et y en
mots dans le bloc, -1 et -1 si rien n'est vu [O]. x est la vraie colonne, au pas près de 4 points [C : l'original rend le double plus 4].

### 4.4 Divers

| N° | Rôle |
|---|---|
| 38 | A = canal. 0 et 2 : manette 1 et 2, bits 3-0 lus tels quels, actifs à 0 (repos 15, haut 7, bas 11, gauche 13, droite 14). 1 et 3 : bouton, A = $80 au repos, 0 enfoncé [O ; la documentation dit l'inverse]. 4 à 19 : carte de conversion, absente : 0 |
| 39 | bloc : adresse, longueur. Joue la chaîne et rend la main à la fin, voir plus bas |
| 3A | X = adresse de la date, $EFE2 |
| 3B | cassette, B = 0 prépare l'écriture, 1 prépare la lecture, 2 écrit A, 3 lit dans A. Si tout va bien Z = 1 et C = 0, et **des programmes testent Z** ; en cas d'erreur Z = 0 et C = 1 [O]. A et B gardés, sauf A en lecture |

Musique [D], minuscules acceptées [O] : notes A do, B do dièse, C ré, D mi bémol, E mi, F fa, G fa dièse, H sol, I sol dièse, J la, K si bémol, L si, 0 silence ; O1 à O8 octave
(la de l'octave 4 : 440 Hz) ; N0 à N9 durée : la documentation annonce de la double croche à la ronde pointée, mais **l'original ne connaît que deux durées, et les logiciels ont été réglés sur elles** : la longue pour N2, N4, N6 et N8, la courte (deux tiers) pour N3, N5, N7 et N9 [O] ; N0 et N1, inutilisables sur l'original : un quart et trois huitièmes de la longue [C] ; S0
normal, S1 détaché, S2 lié ; T1 à T9 tempo ; V0 à V9 puis `:`, `;`, `=`, `?` amplitude, 0 à 15 (`:` 10, `;` 11, `=` 13, `?` 15). Voie 1 de l'AY, mélangeur $3E pendant la note, $3F
après. Durées longues, T de 1 à 9 [O] : S0, son 32,2 x T ms puis silence fixe de 113 ms ; S1, son 28,7 x T ms puis silence fixe de 226 ms ; S2, son 35,8 x T ms sans silence. Le silence ne dépend pas du tempo. Durées courtes : son et silence multipliés par 0,672. Un silence noté 0 dure comme une note, silence de fin compris. Tolérance 3 %. Air d'essai : `o5n7s2t2v9` suivi de 35 notes dure 1,7 s. Réglages au départ : O4 N4 S0 T5 V9 [C], gardés d'un appel à l'autre. Caractère inconnu : ignoré.

### 4.5 Port série [D]

| N° | Rôle |
|---|---|
| 44 | attend un octet de l'ACIA, dans A |
| 45 | émet A, après avoir attendu que l'émission soit libre |
| 46 | Z = 0 si un octet est arrivé |
| 47 | A = $2m : mode (0 7E2, 1 7O2, 2 7E1, 3 7O1, 4 8N2, 5 8N1, 6 8E1, 7 8O1), diviseur par 16, RTS actif. A = $40, $41 : raccroche ; $42, $43 : prend la ligne. Bit 0 de la commande : bit 4 de REG1, bit 1 : bit 5 de REG1. A = 0 au retour. Le reste ne fait rien |
| 48 | Z = 0 si l'émission est libre |

## 5. Clavier

Matrice de 8 rangées lue par le PIA U75, voir `MATERIEL.md`. Rebonds filtrés (10 à 20 ms). Shift et Ctrl comptent s'ils sont tenus quand la touche s'enfonce, même s'ils arrivent au même instant qu'elle et sont relâchés avec elle, même si la touche n'est lue
qu'après son relâchement ; une touche tenue 60 ms ne doit jamais être perdue pendant qu'un programme scrute F10C ou SWI 03. Shift, Ctrl et Lock sont lus par l'AY.

- **Verrouillage** : au démarrage, clavier verrouillé, voyant allumé (bit 6 de REG1 à 0). La touche Lock le verrouille ; un appui sur Shift le déverrouille. [O pour Shift]
- Verrouillé, tout se passe comme si Shift était tenu.
- Ctrl et lettre : $01 à $1A.
- Touche tenue : répétition après 0,5 s environ, puis 10 à 15 fois par seconde [C]. SWI 03 et F10C ne consomment pas la touche ; un appui vu par ces tests est rendu par la lecture suivante.
- Table observée, en hexadécimal, « -- » rien. Rangée = bit de PB, bit = bit de PA. Les trois premières colonnes sont pour le clavier libre ; verrouillé, Ctrl donne la quatrième.

| rangée.bit | seul | Shift | Ctrl | Ctrl+Shift |
|---|---|---|---|---|
| 0.2 | 65 | 45 | 05 | 05 |
| 0.3 | 74 | 54 | 14 | 14 |
| 0.4 | 79 | 59 | 19 | 19 |
| 0.5 | 69 | 49 | 09 | 09 |
| 0.6 | 70 | 50 | 10 | 10 |
| 0.7 | 0B | 0B | 5E | 5E |
| 1.1 | 61 | 41 | 01 | 01 |
| 1.2 | 7A | 5A | 1A | 1A |
| 1.3 | 72 | 52 | 12 | 12 |
| 1.4 | 75 | 55 | 15 | 15 |
| 1.5 | 6F | 4F | 0F | 0F |
| 1.6 | 7F | 7F | FF | FF |
| 1.7 | 3B | 2B | 1B | 1B |
| 2.1 | 1B | 1B | FE | FE |
| 2.2 | 33 | 23 | 7E | 81 |
| 2.3 | 35 | 25 | 7D | 83 |
| 2.4 | 36 | 26 | 40 | 84 |
| 2.5 | 39 | 29 | 5D | 87 |
| 2.6 | 30 | 30 | 60 | 88 |
| 2.7 | 0D | 0D | 0D | 0D |
| 3.1 | 31 | 21 | 5C | mort |
| 3.2 | 32 | 22 | 5E | 80 |
| 3.3 | 34 | 24 | 7B | 82 |
| 3.4 | 37 | 27 | 7C | 85 |
| 3.5 | 38 | 28 | 5B | 86 |
| 3.6 | 3A | 2A | 3A | 89 |
| 3.7 | 2D | 3D | 2D | mort |
| 4.2 | 78 | 58 | 18 | 18 |
| 4.3 | 76 | 56 | 16 | 16 |
| 4.4 | 20 | 20 | -- | -- |
| 4.5 | 2C | 3C | 1C | 1C |
| 4.6 | 2E | 3E | 1E | 1E |
| 5.2 | 73 | 53 | 13 | 13 |
| 5.3 | 66 | 46 | 06 | 06 |
| 5.4 | 68 | 48 | 08 | 08 |
| 5.5 | 6B | 4B | 0B | 0B |
| 5.6 | 6C | 4C | 0C | 0C |
| 5.7 | 08 | 08 | 5F | 5F |
| 6.2 | 71 | 51 | 11 | 11 |
| 6.3 | 64 | 44 | 04 | 04 |
| 6.4 | 67 | 47 | 07 | 07 |
| 6.5 | 6A | 4A | 0A | 0A |
| 6.6 | 6D | 4D | 0D | 0D |
| 6.7 | 09 | 09 | 1D | 1D |
| 7.2 | 77 | 57 | 17 | 17 |
| 7.3 | 63 | 43 | 03 | 03 |
| 7.4 | 62 | 42 | 02 | 02 |
| 7.5 | 6E | 4E | 0E | 0E |
| 7.6 | 2F | 3F | 1F | 1F |
| 7.7 | 0A | 0A | 0A | 0A |

Ctrl+Shift+1 et Ctrl+Shift+- n'envoient rien, mais le a, e, i, o ou u qui suit devient $8A à $8E (tréma) ou $8F à $93 (accent circonflexe) [D]. Autre touche ensuite : elle passe telle quelle.

## 6. Écran texte

25 lignes de 40 colonnes, numérotées depuis 1. Case de 6 x 9 points. Le caractère occupe 5 x 8 points ; son coin haut gauche, compté depuis le haut gauche de l'écran, est en x = 6 x colonne + 2,
y = 9 x ligne - 1. [O] Écrire un caractère repeint ce pavé de 5 x 8 dans la couleur de fond, puis dessine. Curseur : pavé de 5 x 8 dans la couleur du texte, fixe ; le
caractère qu'il couvre y reste lisible, dans la couleur de fond [O], et reprend ses couleurs quand il part. Effacer une ligne, un bout de ligne ou une petite fenêtre repeint des pavés de 5 x 8, sans
toucher aux points qui les séparent ; seul l'effacement d'une fenêtre qui couvre tout l'écran le remplit en entier [O].

Couleurs au démarrage : jaune ($1) sur bleu sombre ($E). Écran entier de la couleur de fond, bords compris. [O]

$20-$7E : caractères de la puce. $80-$93 : é, ñ, ¿, §, è, ù, ç, à, °, ¡, ä, ë, ï, ö, ü, â, ê, î, ô, û, à dessiner point par point, un dessin original [C]. $7F : pavé grisé. $94-$FF : espace.

| Code | Effet |
|---|---|
| 01 l c | place le curseur ; l et c acceptés tels quels ou plus $40 ; les deux sont prises modulo 64. Colonne au-delà de 40, ou ligne nulle : toute la commande est ignorée. Ligne trop grande : seule la colonne s'applique. Colonne 0 : comme 1 [C]. Mêmes règles avec les bords d'une fenêtre [C] [O pour le reste]. Coordonnées de l'écran, même avec une fenêtre |
| 02 | met dans les caractères à lire la ligne + $40, puis la colonne + $40 |
| 04 c, 05 c | couleur du texte, du fond |
| 06 l0 c0 l1 c1 | fenêtre de texte, modulo 64 ; curseur en haut à gauche de la fenêtre |
| 07 | son bref (cloche), sans attendre la fin : enveloppe de l'AY |
| 08, 09, 0A, 0B | gauche, droite, bas, haut. À gauche de la première colonne : dernière de la ligne précédente ; à droite de la dernière : première de la suivante. En haut, 0B passe à la dernière ligne |
| 0C | efface la fenêtre dans la couleur de fond, curseur en haut à gauche |
| 0D | début de ligne |
| 0E, 18 | efface du curseur à la fin de la ligne ; le curseur ne bouge pas |
| 0F | efface du curseur à la fin de la fenêtre |
| 10 | efface toute la ligne ; le curseur ne bouge pas |
| 14, 15 | montre, cache le curseur |
| 16 | mode rouleau, celui du démarrage : au bas de la fenêtre, le texte monte d'une ligne |
| 17 | mode page : au bas de la fenêtre, le curseur revient en première ligne, sans effacer |
| autres | ignorés |

Après la dernière colonne, le curseur passe tout de suite au début de la ligne suivante (et fait défiler s'il le faut).

Durées à ne pas dépasser, en cycles, trois fois celles de l'original [O] : caractère 1 900, LF simple 1 000, défilement de tout l'écran 200 000, effacement 130 000. **Le défilement doit garder les
couleurs de chaque caractère** : le plus simple est de garder en RAM le code et les couleurs des 1 000 cases et de redessiner celles qui changent.

### 6.1 Mode 64 colonnes [C, n'existe pas sur l'original]

25 lignes de 64 colonnes, cases de 4 x 9 points : x = 4 x (colonne - 1), y comme en 40 colonnes (haut du caractère à 9 x ligne - 1). Le dessin occupe 3 points de large, 7 de haut, plus une rangée pour les
jambages (g j p q y et la virgule) ; le quatrième point reste au fond. Police propre à cette ROM, pour $20 à $7E, majuscules et minuscules distinctes ; les confusions à éviter en
priorité : 0 O, 1 l I, 5 S, 8 B, 2 Z, u v, M N H W. $7F : pavé grisé. $80-$93 : la lettre sans accent (¿ donne ?, ¡ donne !, ° et § au mieux).

| Entrée | Effet |
|---|---|
| `$1F` puis `$36` (« 6 ») | passe en 64 colonnes : fenêtre entière, écran effacé dans la couleur de fond, curseur en haut à gauche ; couleurs, mode rouleau ou page et curseur visible ou non gardés |
| `$1F` puis `$34` (« 4 ») | revient en 40 colonnes, de même |
| `$1F` puis autre chose | `$1F` est ignoré et l'autre code est traité normalement, comme sur l'original |
| commande `W` à l'invite | passe de 40 à 64 colonnes et inversement, puis remontre l'invite |

RESET et la commande R reviennent en 40 colonnes. F103, F100, SWI 09, 20, 21, 22 et le lancement d'un programme (G, E, D) gardent la largeur : `W` puis `D` lance donc FLEX en 64 colonnes.

En 64 colonnes, tout le reste de la section 6 vaut, avec 64 au lieu de 40. Particularités :

- 01 : colonne prise modulo 64, 0 valant 64 (`$40` et `$80` : colonne 64) ; 02 rend la colonne + $40, donc $41 à $80 ; 06 : colonne de gauche 0 comme 1, de droite 0 comme 64.
- Couleurs : chaque ligne garde deux jeux (texte et fond) au plus. Un troisième jeu sur la même ligne remplace le plus anciennement introduit des deux : les caractères qui l'avaient restent
  tels quels à l'écran, et prennent la nouvelle couleur quand un défilement les redessine. Un défilement garde les deux jeux de chaque ligne.
- Curseur : pavé de 3 x 8 (le caractère reste lisible dessous), effacements en pavés de 4 x 8 au moins ou de toute la ligne, au choix, sans déborder d'une ligne sur l'autre.
- Durées en cycles, à ne pas dépasser : caractère 1 500 en moyenne sur du vide (constaté : 1 381, 2 636 au pire devant du texte) ; LF simple 1 500 sur du vide (constaté : 2 452 sur du texte) ; effacement de l'écran 130 000 ; défilement d'un listage courant (25 lignes de 20 caractères différents) 351 000 (350 000 jusqu'à la version 2026.2 ; la mesure varie de 280 cycles avec l'instant du démarrage), d'un écran plein de texte 1 200 000.
- Aucun octet de RAM système en plus de la zone actuelle, et rien ne change en 40 colonnes, durées comprises (à 3 % près).

## 7. Démarrage

1. À froid (RESET) : ORCC #$50, piles, RAM du système, vecteurs, puces ; unités : voir 4.2, l'ordre suit ce qui est lancé.
2. Un titre, propre à cette ROM : `SQLMON`, sa version, son auteur et sa licence [C]. Pas de marque ni de texte de l'original.
3. Cartouche : lire ses 256 premiers octets vers $C100. S'ils ne valent pas tous $FF, sauter en $C100 [C].
4. Sinon, si la carte contrôleur répond (écrire puis relire $F08A), lire piste 0, secteur 1 de l'unité 0 vers $C100 ; si la lecture réussit, sauter en $C100. Le secteur est exécuté sans contrôle de son contenu.
5. Sinon l'invite `*`.

En $C100 : A = 0, B = 0, X = $C100, Y = 0, U = 0, DP = 0, interruptions masquées, S dans la RAM du système avec au moins 200 octets libres dessous et 64 au-dessus, qui n'appartiennent qu'au programme [O]. Le
compteur de la cartouche en est à 256. Le programme lancé change ensuite S, DP et les masques à son gré.

## 8. Commandes, à l'invite [D]

Une lettre, minuscule ou majuscule, puis des nombres de quatre chiffres hexadécimaux. La commande part **dès le dernier chiffre**, sans Ret [O]. Échap abandonne. Autre touche : cloche.

| Commande | Effet |
|---|---|
| C | charge une cassette |
| E | charge et lance (JSR) à l'adresse de lancement |
| Sxxxxyyyyzzzz | enregistre de xxxx à yyyy non compris, lancement en zzzz |
| Gxxxx | lance par JSR ; un RTS revient à l'invite |
| Mxxxx | montre 128 octets, 16 lignes de 8 en hexadécimal et en caractères ; flèches pour s'y déplacer, chiffres pour modifier, N page suivante, P page précédente, Q ou Échap pour sortir. Présentation libre [C] |
| D | démarre sur la disquette, étape 4 ci-dessus ; en cas d'échec, message et invite. Après un démarrage sur cartouche, les unités reprennent l'ordre de la disquette ; sinon elles gardent leurs réglages, densité comprise [C : l'original refait tout le démarrage, cartouche d'abord] |
| R | redémarre à froid |
| W | 40 ou 64 colonnes, voir 6.1 [C] |

Cassette : ACIA en 8N2, diviseur 16, soit 1 200 bauds avec le bit 4 de REG1 à 1 en écriture. Écriture : RTS actif, 3 s de porteuse, les octets, attendre la fin de l'émission et 0,5 s, RTS au repos. Lecture : attendre
la porteuse (bit DCD à 0) au plus 60 s, puis les octets ; Échap abandonne. Une perte de porteuse, une erreur de format ou 2 s sans octet : erreur. Le format : début, fin, lancement (6 octets, poids fort d'abord), données
de début à fin non comprise, puis un octet ; 0 termine, tout autre annonce un nouvel enregistrement avec son propre en-tête. Pas de somme de contrôle. [O]
