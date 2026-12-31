# Manuel de développement pour le Squale

Fait par Béné.

Ce manuel part de zéro : installer les outils, lancer un premier programme, le modifier, puis arriver à un petit jeu. Tous les exemples sont dans `exemples/` et sont
essayés dans l'émulateur par `make test_exemples`. **Aucun n'a encore tourné sur un vrai Squale.**

1. [Les outils](#1-les-outils)
2. [Premier programme en cinq minutes](#2-premier-programme-en-cinq-minutes)
3. [Commencer en BASIC](#3-commencer-en-basic)
4. [Comprendre l'assembleur](#4-comprendre-lassembleur)
5. [Les huit exemples](#5-les-huit-exemples)
6. [Écrire son programme](#6-écrire-son-programme)
7. [Trouver une erreur](#7-trouver-une-erreur)
8. [Aide-mémoire de la machine](#8-aide-mémoire-de-la-machine)
9. [Cartouche, cassette, disquette](#9-cartouche-cassette-disquette)
10. [Aller plus loin](#10-aller-plus-loin)

## 1. Les outils

On écrit le programme sur un PC, un outil le traduit pour le Squale, et l'émulateur le montre aussitôt. Pas besoin de posséder la machine.

| Outil | À quoi il sert | D'où il vient |
|---|---|---|
| Linux (Ubuntu ou Debian) | le système du PC | |
| Terminal | là où l'on tape les commandes `make …` | fourni avec Linux |
| Éditeur de texte | écrire le programme, un simple fichier `.asm` | celui du système convient ; Geany ou VS Code sont plus confortables |
| `make` et `cc` | construire les outils et l'émulateur | paquet `build-essential` |
| SDL2 | la fenêtre, le son et les manettes de l'émulateur | paquet `libsdl2-dev` |
| **Assembleur** `tools/asmram.c` | traduit le `.asm` en octets pour le Squale | dans ce projet |
| **Émulateur** Phosquale | fait tourner le programme | dans ce projet |
| **Débogueur** | arrête le programme et montre la mémoire | dans l'émulateur, option `-d` |
| `git` | garder toutes les versions de son travail (facultatif) | paquet `git` |

### Installer

Une seule fois, dans un terminal :

```sh
sudo apt-get install build-essential libsdl2-dev git
cd Phosquale        # le dossier du projet
make                # construit l'émulateur et les outils
make run            # le Squale s'ouvre : l'invite * attend une commande
```

Aucune ROM n'est nécessaire : un moniteur libre, SQLMON, est intégré.

## 2. Premier programme en cinq minutes

```sh
make exemple                    # lance exemples/bonjour.asm
```

« BONJOUR LE SQUALE ! » s'affiche. Fermer la fenêtre, puis :

1. ouvrir `exemples/bonjour.asm` dans l'éditeur ;
2. remplacer `BONJOUR LE SQUALE !` par votre phrase, entre les guillemets, en majuscules sans accents ;
3. enregistrer, et relancer `make exemple`.

C'est tout le cycle de travail : **modifier, enregistrer, relancer**. Les autres exemples se lancent par leur nom :

```sh
make exemple NOM=attrape
```

![Les exemples : bonjour, traits, bouge, soucoupe, attrape et le modèle](exemples.png)

## 3. Commencer en BASIC

Le BASIC est plus simple, mais trop lent pour un jeu d'action. Celui du Squale, SBASIC, est sur une cartouche qui n'est pas fournie ici ; si vous avez son fichier dans `roms/` :

```sh
make run CART=roms/sbasic_237.bin
```

Il demande la date : taper `15/01/85` puis Entrée. Ensuite, une ligne à la fois :

```basic
10 color 4
20 gr
30 clrg
40 color 3
50 arc 128,128,,228,128
run
```

Fond cyan (couleur 4), cercle rouge (couleur 3) de centre 128,128. Un autre, qui compte :

```basic
10 for i=1 to 5
20 print i,i*i
30 next i
run
```

## 4. Comprendre l'assembleur

Le processeur du Squale est un **6809**. Il ne sait faire que des choses très simples, mais 875 000 petits pas par seconde. Une ligne s'écrit ainsi :

```asm
nom     LDA #5          ; commentaire, ignoré
```

`nom` est une étiquette, facultative, collée à gauche ; `LDA` est l'instruction ; `#5` est ce sur quoi elle agit. Les instructions sont décalées d'au moins une espace.

**Les cases du processeur** : A et B contiennent un nombre de 0 à 255 ; X, Y et U contiennent une adresse ou un nombre jusqu'à 65535 ; D est A et B mis bout à bout ; S est la pile.

| Écriture | Sens |
|---|---|
| `#5` | le nombre 5 |
| `score` | le contenu de la case mémoire nommée score |
| `#score` | l'adresse de cette case |
| `$1F` | un nombre en base 16 ; `%00011111` en base 2 |
| `,X` | le contenu de la case désignée par X ; `,X+` avance ensuite X |

**Les instructions qui suffisent pour commencer**

| Instruction | Effet |
|---|---|
| `LDA` `LDB` `LDX` | charger |
| `STA` `STB` `STX` | ranger en mémoire |
| `ADDA` `SUBA` | ajouter, enlever |
| `INC` `DEC` `CLR` | plus un, moins un, zéro |
| `CMPA #10` | comparer A à 10, puis décider : |
| `BEQ` `BNE` | aller à l'étiquette si égal, si différent |
| `BLO` `BHS` `BHI` `BLS` | si plus petit ; plus grand ou égal ; plus grand ; plus petit ou égal |
| `BITA #4` | tester un bit ; `BNE` si présent, `BEQ` si absent |
| `BRA` `JMP` | aller à l'étiquette, toujours ; `JMP` va aussi loin que voulu |
| `JSR` `RTS` | appeler un sous-programme, en revenir |
| `PSHS` `PULS` | mettre de côté, reprendre |

**Les directives**, pour l'assembleur et non pour le processeur : `FCB` range des octets, `FDB` des nombres de deux octets, `FCC "TEXTE"` des lettres, `RMB 1` réserve une case,
`NOM EQU 5` donne un nom à une valeur, `INCLUDE "fichier"` insère un autre fichier.

## 5. Les huit exemples

À lire dans l'ordre : chacun ajoute une idée.

| Exemple | Ce qu'on y apprend | À essayer ensuite |
|---|---|---|
| `bonjour` | appeler le moniteur : `SWI` suivi d'un numéro | ajouter une troisième ligne |
| `traits` | tracer un trait, changer de couleur, faire une boucle | remplacer 40 par 20 : l'éventail se resserre |
| `bouge` | lire les touches, animer 50 fois par seconde | commencer à une autre place ; changer `JAUNE` en `ROSE` |
| `gamme` | le son, une liste de notes | écrire un air avec le tableau de la partie 8 |
| `soucoupe` | son propre dessin, en 8 lignes de 8 points | dessiner un visage avec des 0 et des 1 |
| `attrape` | un vrai petit jeu : hasard, collision, score, vies | quatre vies ; une étoile rouge |
| `flotte` | plusieurs [sprites](sprites.md) en couleurs, sans clignotement | changer un dessin dans `flotte.txt` |
| `vitrine` | la [cartouche de démonstration](sprites.md#la-cartouche-de-démonstration) : durées, effets de couleur, petites lettres | remplacer un texte ; changer les couleurs de `arc` |

### La recette d'une animation

```asm
boucle  JSR trame       ; attendre l'image suivante
        ...             ; effacer l'objet : le redessiner en NOIR
        ...             ; lire les touches, calculer sa nouvelle place
        ...             ; le dessiner en couleur
        BRA boucle
```

L'ordre compte : juste après `trame`, l'écran n'est pas encore affiché, donc l'effacement ne se voit pas. Si tout est calculé trop lentement, l'objet clignote.

### La recette d'une collision

Dans `attrape`, l'étoile (8 points de large) touche le panier (16 points) si l'écart entre leurs bords gauches est assez petit :

```asm
        LDA etoilex
        ADDA #7
        SUBA panier
        CMPA #23
        BHS rate        ; trop loin
```

## 6. Écrire son programme

```sh
make nouveau NOM=monjeu         # crée exemples/monjeu.asm à partir du modèle
make exemple NOM=monjeu         # le construit et le lance
```

Le programme commence à l'étiquette `debut`. Les variables se déclarent à la fin par `RMB`. La première ligne, `INCLUDE "depart.inc"`, charge le programme et nomme les adresses ;
la dernière, `INCLUDE "outils.inc"`, apporte ces sous-programmes :

| Appel | Avant l'appel | Effet |
|---|---|---|
| `JSR prepare` | | prépare écran, clavier et son ; une fois, au début |
| `JSR efface` | | écran noir |
| `JSR trame` | | attend l'image suivante, 50 par seconde |
| `JSR attente` | | attend la fin du tracé en cours ; à faire avant d'écrire soi-même dans `EF`, `XL`, `YL` ou `REG1` |
| `JSR carre` | A = x, B = y, `couleur` | carré de 8 points de côté |
| `JSR dessin` | X = dessin, A = x, B = y du haut, `couleur` | dessin de 8 x 8 points |
| `JSR ecris` | X = texte fini par 0, A = x, B = y, `couleur` | texte, 6 points par lettre |
| `JSR touches` | | A contient `T_GAUCHE`, `T_DROITE`, `T_HAUT`, `T_BAS`, `T_TIR` : flèches et espace, ou manette 1 |
| `JSR note` | X = période, B = volume 0 à 15 | note sur la première voie |
| `JSR silence` | | coupe le son |

Pour des dessins en plusieurs couleurs, des disques, des polygones ou des copies de zones : [sprites.md](sprites.md).

Les noms de `depart.inc`, d'`outils.inc` et de `sprites.inc` sont déjà pris : l'assembleur dit « déjà défini » si vous en réutilisez un.

## 7. Trouver une erreur

### L'assembleur refuse

Il donne le fichier, la ligne et la raison :

```
exemples/faute.asm:6 : CIAN : non défini
```

| Message | Cause habituelle |
|---|---|
| non défini | faute de frappe dans un nom |
| déjà défini | deux étiquettes identiques |
| branchement hors de portée | `BRA` trop loin (128 octets environ) : écrire `JMP` ; `BSR` devient `JSR` ; `BEQ`, `BNE` et les autres prennent un L : `LBEQ` |

### Le programme se comporte mal

Le débogueur l'arrête où l'on veut. L'adresse de chaque étiquette est dans `build/exemples/NOM.sym`, et le programme traduit ligne par ligne dans `NOM.lst`.

```sh
make exemple NOM=bouge ARGS=-d
```

| Commande | Effet |
|---|---|
| `b C139` | s'arrêter à cette adresse |
| `g` | continuer |
| `s` | faire une instruction |
| `r` | montrer A, B, X, Y… |
| `m C19D 2` | montrer deux cases de mémoire (ici x et y de `bouge`) |
| `e C19D 10` | écrire 10 (base 16) dans x : le carré saute à gauche |
| `f 50` | laisser passer 50 images |
| `?` `q` | toutes les commandes ; quitter |

Ces adresses changent quand on modifie le programme : les relire dans le `.sym`.

**Pannes classiques** : écran resté noir, `prepare` oublié ; dessin troué, `attente` oublié ; objet qui laisse une traînée, il n'est pas effacé à son ancienne place ;
programme qui s'égare, un `RTS` manque ou un `PSHS` n'a pas son `PULS`.

## 8. Aide-mémoire de la machine

**Écran** : 256 x 256 points, x de 0 à 255 vers la droite, **y vers le haut**. C'est le circuit EF9365 qui trace : on lui donne une place, une couleur et une commande.

| Couleurs | 0 blanc | 1 jaune | 2 rose | 3 rouge | 4 cyan | 5 vert | 6 bleu | 7 noir |
|---|---|---|---|---|---|---|---|---|
| Nom | `BLANC` | `JAUNE` | `ROSE` | `ROUGE` | `CYAN` | `VERT` | `BLEU` | `NOIR` |

8 à 14 sont les mêmes en sombre : `#JAUNE+8`.

| Commande dans `EF` | Effet |
|---|---|
| `$0C` | remplit l'écran de la couleur |
| `$20` à `$7F` | écrit la lettre de ce code |
| `$80` | un point |
| `$0A`, `$0B` | pavé plein, 5 x 8 ou 4 x 4, multiplié par `CSIZE` |
| `$11` | trait de `DELTAX` points à droite et `DELTAY` en haut |
| `$13`, `$15`, `$17` | le même : gauche et haut ; droite et bas ; gauche et bas |

**Son** : période = 109375 / fréquence.

| do | ré | mi | fa | sol | la | si | do |
|---|---|---|---|---|---|---|---|
| 418 | 372 | 332 | 313 | 279 | 249 | 221 | 209 |

Multiplier par deux pour une octave plus grave, diviser par deux pour une plus aiguë.

### Cartographie de la mémoire

Adresses en base 16. 64 Ko en tout : la mémoire libre, puis les circuits, puis le moniteur.

| Adresses | Taille | Contenu |
|---|---|---|
| 0000-E5FF | 57,5 Ko | mémoire libre pour les programmes ; les cases 0000 à 00FF sont les plus rapides |
| E600-EFFF | 2,5 Ko | mémoire réservée au moniteur |
| F000-F0FF | 256 octets | les circuits |
| F100-FFFF | 3,75 Ko | le moniteur, en mémoire morte : deux pages qui se remplacent |

**Les circuits**

| Adresses | Circuit | Noms dans `depart.inc` |
|---|---|---|
| F000-F00F | écran EF9365 | `EF`, `CTRL1`, `CTRL2`, `CSIZE`, `DELTAX`, `DELTAY`, `XH`, `XL`, `YH`, `YL` |
| F010 | couleur, voyant du clavier, page du moniteur | `REG1` |
| F020, F030 | relecture des points de l'écran | |
| F044-F047 | clavier | `CLAVA`, `CLAVAC`, `CLAVB`, `CLAVBC` |
| F048-F04B | cartouche et imprimante | `CARTE`, `CARTEC` |
| F050-F051 | cassette et modem | |
| F060-F061 | son, manettes, touches Shift, Ctrl et Lock | `AYREG`, `AYVAL` |
| F080-F08F | lecteur de disquettes, si la carte est présente | |

Deux choses sont hors de ces 64 Ko : **l'image de l'écran**, que l'on ne change qu'en donnant des ordres à l'EF9365, et **la cartouche**, lue octet par octet par F048 ; le programme
doit donc être recopié en mémoire avant de tourner, ce que fait `depart.inc`.

**Un programme fait avec `depart.inc`**

| Adresses | Contenu |
|---|---|
| 0000-BEFF | libre ; garder quelques centaines d'octets sous BF00 |
| sous BF00 | la pile, qui descend |
| C100-DFFF | le programme et ses variables `RMB`, 7936 octets au plus |
| E000-E5FF | libre ; ne pas y écrire si le programme se sert encore de SQLDOS, qui y range de quoi écrire et effacer |

**Le jeu Invasion** (version 0.24)

| Adresses | Contenu |
|---|---|
| 0000-03FF | variables : score, vies, ennemis, abris, meilleurs scores |
| 0400-05CB | la partie de l'autre joueur, à deux |
| 4000-8D0B | les images du titre, des crédits et des quatre tableaux, 20 Ko |
| sous BF00 | la pile |
| C100-E415 | le programme, ses dessins et sa musique, 8,8 Ko |

La place prise s'affiche à chaque construction : `invasion   C100-E5FF  pris 8982  libre  490`. Détail du matériel : [materiel.md](../squale/materiel.md).

**Services du moniteur** : `SWI` suivi de `FCB` et du numéro. `$00` attend une touche dans A, `$01` affiche A, `$40` affiche le message X fini par `$04`, `$42` affiche A en base 16,
`$09` rend la main. Les autres sont dans [moniteur.md](../squale/moniteur.md). Ne pas les mélanger avec `prepare` : ce sont deux façons différentes d'utiliser l'écran et le clavier.

## 9. Cartouche, cassette, disquette

- **Cartouche** : `make exemple` en fabrique une, `build/exemples/NOM.rom`. Pour un vrai Squale, il faudrait la graver dans une mémoire et une carte cartouche ; ce n'est pas essayé.
- **Cassette** : `make cassette NOM=bouge` fabrique une bande, voir ci-dessous.
- **Disquette** : voir comment le fait Invasion, `jeux/invasion/disquette.asm` et le `Makefile`.

### Fabriquer une cassette

Une cassette est un fichier de son `.wav`, rangé dans `cassettes/`. L'outil relit chaque bande qu'il vient d'écrire et ne la garde que si le programme y est entier.

| Commande | Effet |
|---|---|
| `make cassette NOM=bouge` | met `exemples/bouge.asm` en cassette |
| `make essai-cassette NOM=bouge` | la même chose, puis la charge et la lance dans l'émulateur |
| `make lire-cassette BANDE=cassettes/bouge.wav` | dit ce que contient une bande, même enregistrée par un vrai Squale |
| `make cassette FICHIER=INVASION.CMD` | un programme FLEX ou SQLDOS : ses adresses sont dans le fichier. Il se charge, mais ne marche sans disquette que s'il n'appelle pas le DOS |
| `make cassette FICHIER=jeu.bin ADRESSE=C100 LANCEMENT=C12E` | un autre programme ; sans `LANCEMENT`, il commence à `ADRESSE` |

Ajouter `VOLUME=80`, de 1 à 100, si le magnétophone reçoit un son trop faible ou trop fort ; 60 sans indication. Une bande dure environ 9 secondes par Ko, plus 3 secondes et demie.

**Vers un vrai Squale** : brancher la sortie casque de l'ordinateur sur l'entrée du magnétophone et enregistrer pendant la lecture du `.wav`, sans autre son ni effet. Sur le Squale, taper `E` à
l'invite `*`, puis lancer la bande. Garder le `.wav` : le MP3 peut abîmer le signal. Ce branchement n'a pas été essayé, seulement l'émulateur.

L'outil seul, `build/cassette`, met aussi plusieurs morceaux sur une bande (`creer jeu.wav -l C12E jeu.bin@C100 images.bin@4000`) et range dans un dossier ceux d'une bande (`lire bande.wav dossier`).

## 10. Aller plus loin

Le jeu [Invasion](../../jeux/invasion/LISEZMOI.md) utilise les mêmes recettes, en plus grand : `jeux/invasion/invasion.asm` montre une musique à trois voix, des réglages, des scores et une démonstration.
`dessins.txt` montre des dessins en points que `tools/dessins.c` convertit en traits, plus rapides que `dessin` ; `tools/titre.c` fait de même pour une image entière.

- [Le matériel du Squale](../squale/materiel.md) et [ses documents](../squale/documents.md)
- [Le moniteur : commandes et services](../squale/moniteur.md)
- [Ce que l'émulateur reproduit, et ce qui reste incertain](../ACCURACY.md)
