# Invader

Jeu de tir spatial pour le Squale : défendez la Terre. `make invader` le construit et le lance. Il s'appelait Abysses, sur un thème marin, jusqu'à la version 0.14.0.

| Support | Lancer dans l'émulateur | Fichier | Sur un Squale |
|---|---|---|---|
| Cartouche | `make invader` | `cartouches/invader.rom` | démarre seule |
| Cassette | `make invader-cassette` | `cassettes/invader.wav`, 134 s | `E` à l'invite `*`, puis lecture |
| Disquette | `make invader-disquette` | `disquettes/invader.imd`, simple densité | démarre seule, ou `D` |
| SQDOS | `make jeu`, puis `INVADER` | `build/INVADER.CMD` | |

Depuis SQDOS, le jeu prend la place du système : en le quittant on revient au moniteur, et `D` relance la disquette.

- Flèches gauche et droite, espace pour tirer ; ou la manette 1. Échap : retour au titre, puis au moniteur.
- Points : drone 10, robot 20, cyclope 30, soucoupe de 50 à 300. Une vie de plus à 1500 points.
- Règles et vitesses des jeux d'envahisseurs de 1978 : un seul envahisseur bouge à chaque pas, donc ils accélèrent quand leur nombre baisse ; un seul tir à la fois ;
  trois sortes de tirs ennemis, dont une vise le joueur ; 300 points pour la soucoupe au 23e tir de la manche, puis tous les quinze.
- Code, sons et dessins du jeu originaux, sous EUPL 1.2. L'image du titre a été faite par Gemini (Google) le 2026-12-28, à la demande de bmarty, puis ramenée à 256 x 256 points et aux couleurs du Squale. Aucun code ni dessin de la borne ou de ses adaptations.

| Fichier | Contenu |
|---|---|
| `invader.asm` | le jeu, 6 Ko, chargé en C100 |
| `dessins.txt` | les dessins, en points ; `tools/dessins.c` les convertit en traits pour l'EF9365 |
| `musique.asm` | musique du titre, originale : 16 mesures à trois voix, en boucle |
| `titre.txt` | l'image du titre, un chiffre hexadécimal par point : la couleur de REG1 |
| `tools/titre.c` | la range en traits, 8,3 Ko chargés en 4000 |
| `disquette.asm` | le même jeu en fichier de disquette |
| `tools/cassette.c` | fabrique une bande `.wav` à partir d'un programme |
| `tests/test_supports.c` | cassette et disquette, avec les deux moniteurs |
| `tests/test_invader.c` | règles, vitesses, écran comparé à la mémoire, parties d'un joueur automatique |

Les vitesses, délais et points viennent de la description publiée sur computerarcheology.com ; les colonnes de demi-tour et les dégâts des abris sont estimés.

Écarts avec la borne : images à 50 Hz (six pas pour cinq images), colonnes des tirs au hasard, un seul joueur à la fois, pas de démonstration, record perdu à l'extinction.
Jamais essayé sur un vrai Squale.
