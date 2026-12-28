# Abysses

Jeu de tir sous-marin pour le Squale, sur cartouche. `make abysses` (ou `make invader`) le construit et le lance.

| Support | Lancer dans l'émulateur | Fichier | Sur un Squale |
|---|---|---|---|
| Cartouche | `make invader` | `cartouches/abysses.rom` | démarre seule |
| Cassette | `make invader-cassette` | `cassettes/abysses.wav`, 44 s | `E` à l'invite `*`, puis lecture |
| Disquette | `make invader-disquette` | `disquettes/abysses.imd`, simple densité | démarre seule, ou `D` |
| SQDOS | `make jeu`, puis `ABYSSES` | `build/ABYSSES.CMD` | |

Depuis SQDOS, le jeu prend la place du système : en le quittant on revient au moniteur, et `D` relance la disquette.

- Flèches gauche et droite, espace pour tirer ; ou la manette 1. Échap : retour au titre, puis au moniteur.
- Points : poulpe 10, crabe 20, méduse 30, sous-marin de 50 à 300. Une vie de plus à 1500 points.
- Règles et vitesses des jeux d'envahisseurs de 1978 : un seul envahisseur bouge à chaque pas, donc ils accélèrent quand leur nombre baisse ; un seul tir à la fois ;
  trois sortes de tirs ennemis, dont une vise le joueur ; 300 points pour le sous-marin au 23e tir de la manche, puis tous les quinze.
- Code, dessins, sons et nom originaux, sous EUPL 1.2. Aucun code ni dessin de la borne ou de ses adaptations.

| Fichier | Contenu |
|---|---|
| `abysses.asm` | le jeu, 4,3 Ko, chargé en C100 |
| `dessins.txt` | les dessins, en points ; `tools/dessins.c` les convertit en traits pour l'EF9365 |
| `disquette.asm` | le même jeu en fichier de disquette |
| `tools/cassette.c` | fabrique une bande `.wav` à partir d'un programme |
| `tests/test_supports.c` | cassette et disquette, avec les deux moniteurs |
| `tests/test_abysses.c` | règles, vitesses, écran comparé à la mémoire, parties d'un joueur automatique |

Les vitesses, délais et points viennent de la description publiée sur computerarcheology.com ; les colonnes de demi-tour et les dégâts des abris sont estimés.

Écarts avec la borne : images à 50 Hz (six pas pour cinq images), colonnes des tirs au hasard, un seul joueur à la fois, pas de démonstration, record perdu à l'extinction.
Jamais essayé sur un vrai Squale.
