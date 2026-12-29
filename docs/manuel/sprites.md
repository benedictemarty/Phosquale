# Sprites, formes pleines et copie de zones

Retour au [manuel](README.md)

Le Squale n'a ni sprite, ni double image, ni copie de zone dans ses circuits. Son circuit d'écran, l'EF9365, trace en revanche des traits et des pavés sans occuper le processeur.
`exemples/sprites.inc` s'en sert pour apporter ce qui manque. Durées mesurées dans l'émulateur ; **rien n'a encore tourné sur un vrai Squale**.

```sh
make exemple NOM=flotte
```

![Cinq vaisseaux de 16 x 14 points, à 50 images par seconde](flotte.png)

## Dessiner un sprite

Les dessins vont dans un fichier texte du même nom que le programme : `exemples/monjeu.txt` pour `exemples/monjeu.asm`.

```
fond 7
sprite balle 6 6
glisse 1 0
glisse -1 0
..11..
.1111.
110011
110011
.1111.
..11..
```

- `fond` : couleur derrière les sprites, 7 (noir) si la ligne manque ; un seul fond uni ;
- `sprite` : nom, largeur, hauteur, 32 points de côté au plus ;
- `glisse` : un déplacement prévu, à droite puis vers le haut, 16 points au plus et 16 lignes au plus ; facultatif ;
- le dessin : `.` est transparent ; 0 blanc, 1 jaune, 2 rose, 3 rouge, 4 cyan, 5 vert, 6 bleu, 7 noir, et de 8 à E les mêmes en sombre (F : noir).

`make exemple NOM=monjeu` le convertit en `build/exemples/monjeu.inc`, avec le nombre de traits et la durée approximative de chaque liste. Le programme finit alors par :

```asm
        INCLUDE "../build/exemples/monjeu.inc"
        INCLUDE "sprites.inc"
        INCLUDE "outils.inc"
```

| Nom produit | Contenu |
|---|---|
| `balle` | le dessin entier |
| `balle_e` | son effacement |
| `balle_g0`, `balle_g1`... | les glissements, dans l'ordre des lignes `glisse` |
| `balle_l`, `balle_h` | largeur et hauteur |

## Le déplacer

```asm
        LDA x
        LDB y
        LDX #balle
        JSR sprite              ; une fois, au début
boucle  JSR trame
        INC x
        LDA x                   ; la nouvelle place
        LDB y
        LDX #balle_g0           ; un point à droite
        JSR sprite
        BRA boucle
```

Un glissement ne trace que les points qui changent : le sprite n'est jamais effacé, donc il ne clignote pas. Il suppose que le sprite était à la place d'avant.

- **Changer de dessin ou sauter plus loin** : tracer `balle_e` à l'ancienne place, puis `balle` à la nouvelle.
- **Deux sprites qui se croisent** se trouent. `flotte` redessine en entier un vaisseau par image, chacun son tour.
- **Un décor** sous le sprite est effacé par son passage : le retracer, ou le garder avec `prend` et le remettre avec `pose`.
- **Bord droit** : après un caractère ou un pavé qui touche le bord droit, la puce est en x = 256, et tout tracé suivant sort de l'écran. Ces sous-programmes remettent `XH` à zéro ; faire de même avant ses propres tracés.
- **Bords** : garder x entre 0 et 256 moins la largeur, y entre la hauteur moins 1 et 255. Au-delà, des morceaux paraissent de l'autre côté.

## Les sous-programmes

A = x, B = y du haut, sauf indication. A, B, X et U sont gardés. `prepare` doit avoir été appelé.

| Appel | Avant l'appel | Effet |
|---|---|---|
| `JSR sprite` | X = liste | sprite, effacement ou glissement |
| `JSR motif` | X = dessin, `haut` = nombre de lignes, `couleur` | dessin de 8 points de large, comme `dessin`, en plus rapide |
| `JSR disque` | A, B = centre, `rayon` (127 au plus), `couleur` | disque plein |
| `JSR polygon` | X = nombre de sommets, puis x, y de chacun, `couleur` | polygone plein sans creux, sommets donnés en tournant |
| `JSR prend` | X = mémoire, `zonel` = largeur divisée par 4, `zoneh` = hauteur | copie l'écran en mémoire ; x est ramené à un multiple de 4 |
| `JSR pose` | de même, `vide` = couleur à ne pas tracer, 255 si aucune | copie la mémoire à l'écran, à n'importe quel x |
| `JSR copie` | de même, `zonex`, `zoney` = départ, A, B = arrivée | `prend` puis `pose` |
| `JSR touche` | X et U = deux rectangles : x, y du haut, largeur, hauteur | puis `BNE` : ils se touchent ; `BEQ` : non |

Une zone prise occupe 2 x `zonel` x `zoneh` octets. `polygon` se sert de la mémoire B800 à B9FF.
Le centre et le rayon d'un disque doivent le laisser entier dans l'écran.

## Petites lettres : 64 par ligne

Les caractères de la puce font 5 x 8 points, soit 42 par ligne. `exemples/petit.inc` en apporte de 3 x 5 points : 64 par ligne, environ 340 cycles chacune au plus.

```asm
        LDX #message
        LDA #0                  ; x
        LDB #100                ; y du bas
        JSR petit               ; couleur dans « couleur »
```

Ajouter `INCLUDE "petit.inc"` avant `outils.inc`. Les minuscules s'écrivent en capitales, et les accents manquent. Les dessins sont dans `exemples/lettres.txt`, à modifier librement :
`tools/sprites.c` cherche pour chacun la suite de traits courts la plus rapide.

## La cartouche de démonstration

```sh
make exemple NOM=vitrine
```

![Les tableaux de vitrine](vitrine.png)

Six tableaux se suivent ; espace ou le bouton passe au suivant. Dans les trois premiers, la machine mesure elle-même son temps, en comptant ce qui reste libre avant l'image suivante.

| Tableau | Mesure |
|---|---|
| cinq vaisseaux, 50 images par seconde | 15 950 cycles sur 17 472 pour l'image la plus chargée |
| dix vaisseaux, 25 images par seconde chacun, déplacés de deux points | 16 850 |
| trois boules de 32 x 32, 50 images par seconde | 8 950 |
| bandes de couleur : un seul remplissage, `REG1` changé tous les 448 cycles, soit huit lignes | 25 remplissages par seconde |
| traits dont la couleur change tous les 21 cycles | |
| traits de 256 points en une seconde | 2 445 ; 3 577 écran coupé (bit 2 de `CTRL1`) |

Les bandes et les traits de couleur dépendent du rythme exact de la puce : c'est ce qui a le plus de chances de différer sur un vrai Squale.

## Ce que cela coûte

Une image dure environ 17 500 cycles : c'est le budget de tout le programme à 50 images par seconde, le double à 25.

| Tracé | Cycles |
|---|---|
| vaisseau de 16 x 14, cinq couleurs : dessin entier | 2 050 |
| le même, effacement | 1 250 |
| le même, glissement en diagonale | 2 700 |
| dessin de 8 x 8 par `motif`, en moyenne | 2 450 (`dessin` : 3 900) |
| disque de rayon 30 | 8 850 |
| losange de 256 points de large et de haut | 93 000 |
| copie d'une zone de 16 x 16 au contenu très varié | 29 500 |

Le glissement coûte plus que le dessin entier quand le sprite est petit et très coloré : ce qu'il apporte alors, c'est l'absence de clignotement. Plus le sprite est grand et uni, plus il fait gagner.
La copie d'une zone est lente : la réserver aux petites surfaces, ou la faire hors de l'action.
