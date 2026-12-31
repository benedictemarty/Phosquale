# Invasion

Jeu de tir spatial pour le Squale : défendez la Terre. `make invasion` le construit et le lance. Il s'est appelé Abysses, sur un thème marin, jusqu'à la version 0.14.0, puis Invader jusqu'à la 0.17.0.

| Support | Lancer dans l'émulateur | Fichier | Sur un Squale |
|---|---|---|---|
| Cartouche | `make invasion` | `cartouches/invasion.rom` | démarre seule |
| Cassette | `make invasion-cassette` | `cassettes/invasion.wav`, 270 s | `E` à l'invite `*`, puis lecture |
| Disquette | `make invasion-disquette` | `disquettes/invasion.imd`, simple densité | démarre seule, ou `D` |
| SQLDOS | `make jeu`, puis `INVASION` | `build/INVASION.CMD` | |

Depuis SQLDOS, le jeu prend la place du système : en le quittant on revient au moniteur, et `D` relance la disquette.

- Flèches gauche et droite, espace pour tirer ; ou la manette 1. Échap : retour au titre, puis au moniteur.
- **1** ou le tir au titre lance une partie seul.
- **2** au titre lance une partie à deux, chacun son tour : on change de joueur à chaque vie perdue, et chacun retrouve sa manche, ses envahisseurs, ses abris et son score. Celui de l'autre s'affiche en bas. Le second peut prendre la manette 2, ou les mêmes
  touches que le premier. Quand un joueur a tout perdu, l'autre continue seul ; les pseudos se saisissent à la fin.
- **R** au titre ouvre les réglages : 1, 2, 3 puis une touche changent gauche, droite et tir ; 4 active ou coupe la manette ; Ret revient. Une touche déjà prise est échangée ; 1, 2, R, C et Échap sont réservées.
- Un score parmi les cinq meilleurs demande un pseudo de 8 caractères : au clavier (Suppr corrige, Ret termine), ou à la manette (haut et bas choisissent la lettre, tir la valide, gauche efface, tir sans lettre termine).
- Flèches haut et bas : volume, de 0 à 8, au titre et pendant la partie, sauf si elles sont choisies pour jouer. **C** au titre montre les crédits.
- Le titre montre tour à tour l'image, les points et les touches, les scores, les crédits, puis une démonstration de 45 secondes au plus : le tir lance une partie, une autre touche ramène au titre. Elle ne compte pas dans les scores. Réglages et scores sont perdus à l'extinction.
- Points : drone 10, robot 20, cyclope 30, soucoupe de 50 à 300. Une vie de plus à 1500 points.
- Quatre tableaux, l'un après l'autre, puis de nouveau le premier : la Lune, Mars, Saturne, l'espace profond. Chacun a son écran d'annonce, que le tir passe, son ciel, son sol et ses couleurs. Le déroulement du jeu ne change pas ;
  l'astre reste là où rien ne passe, entre les scores ; sur les bords, seulement des étoiles.
- Règles et vitesses des jeux d'envahisseurs de 1978 : un seul envahisseur bouge à chaque pas, donc ils accélèrent quand leur nombre baisse ; un seul tir à la fois ;
  trois sortes de tirs ennemis, dont une vise le joueur ; 300 points pour la soucoupe au 23e tir de la manche, puis tous les quinze.
- Code, sons et dessins du jeu originaux, sous EUPL 1.2. Les images du titre, des crédits et des quatre paysages ont été faites par Gemini (Google) le 2026-12-28, à la demande de bmarty, puis ramenées à 256 x 256 points et aux couleurs du Squale. Aucun code ni dessin de la borne ou de ses adaptations.

| Fichier | Contenu |
|---|---|
| `invasion.asm` | le jeu, 9 Ko, chargé en C100 |
| `dessins.txt` | les dessins, en points, avec leurs couleurs ; `tools/dessins.c` les convertit en traits pour l'EF9365 |
| `musique.asm` | musique du titre, originale : 16 mesures à trois voix, en boucle |
| `titre.txt` | l'image du titre, un chiffre hexadécimal par point : la couleur de REG1 |
| `credits.txt` | l'image des crédits, de même |
| `lune.txt`, `mars.txt`, `saturne.txt`, `espace.txt` | les annonces des tableaux, 128 x 128 points montrés en double |
| `ciel_*.txt` | le décor de chaque tableau pendant le jeu |
| `tools/titre.c` | range les images en traits, 20 Ko chargés en 4000 |
| `disquette.asm` | le même jeu en fichier de disquette |
| `tools/cassette.c` | fabrique une bande `.wav` à partir d'un programme |
| `tests/test_supports.c` | cassette et disquette, avec les deux moniteurs |
| `tests/test_invasion.c` | règles, vitesses, écran comparé à la mémoire, parties d'un joueur automatique |

Les vitesses, délais et points viennent de la description publiée sur computerarcheology.com ; les colonnes de demi-tour et les dégâts des abris sont estimés.

Écarts avec la borne : quatre tableaux et leurs annonces, sol que les bombes n'abîment pas, images à 50 Hz (six pas pour cinq images), colonnes des tirs au hasard, record perdu à l'extinction.
Jamais essayé sur un vrai Squale.
