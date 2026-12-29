# Poker

Vidéo-poker à un joueur pour le Squale, en français et en anglais. Portage de *Poker pour Neo6502* de Bénédicte Marty (2026), d'après le vidéo-poker d'ASN Diffusion pour Oric 1 (1983). `make poker` le construit et le lance.

| Support | Lancer dans l'émulateur | Fichier | Sur un Squale |
|---|---|---|---|
| Cartouche | `make poker` | `cartouches/poker.rom` | démarre seule |
| Cassette | `make poker-cassette` | `cassettes/poker.wav`, 5 min 54 s | `E` à l'invite `*`, puis lecture |
| Disquette | `make poker-disquette` | `disquettes/poker.imd`, simple densité | démarre seule, ou `D` |
| SQDOS | `POKER` sur une disquette qui contient `build/POKER.CMD` | `build/POKER.CMD` | |

## Jouer

- Présentation : **F** français, **E** anglais, **H** aide en cinq pages, **Espace** jouer, **Échap** retour au moniteur.
- Mise : **M** ajoute un crédit (10 au plus), **C** annule, **D** donne ; sans mise, **D** reprend la précédente. **Q** quitte la partie.
- Écart : **1** à **5** gardent ou changent une carte, **D** tire.
- Gain : **Q** encaisse, **D** propose de doubler ; **R** rouge ou **N** (ou **B**) noir. **Espace** : manche suivante.
- On part avec 20 crédits ; à zéro, la partie est finie.

| Combinaison | Gain par crédit misé |
|---|---|
| Paire de valets, dames, rois ou as | 1 |
| Double paire | 2 |
| Brelan | 3 |
| Suite, as en haut ou en bas | 5 |
| Couleur | 7 |
| Full | 10 |
| Carré | 40 |
| Quinte flush | 100 |
| Flush royale | 500 |

## Ce qui change par rapport au Neo6502

- Écran de 256 x 256 au lieu de 320 x 240 : cartes de 48 x 88 au lieu de 56 x 80, textes de l'aide raccourcis, couleurs du Squale.
- Les cartes se referment par le haut et le bas, puis les nouvelles se dessinent ; cinq figures prennent moins d'une seconde.
- Une touche arrête le clignotement de la ligne gagnante, et compte.
- Le crédit s'arrête à 65 535 ; il repartait de zéro au-delà.
- Les sons sont refaits pour l'AY-3-8910. L'aide n'a pas la loupe.
- Hasard, mélange, combinaisons, gains et règles du quitte ou double sont les mêmes : à graine égale, les mêmes cartes sortent.

## Fichiers

- `poker.asm` : le jeu, en $C100 ; `textes.asm` : les textes des deux langues ; `disquette.asm` : le lanceur de la disquette.
- `cartes.txt` : les 53 cartes, un caractère par point, à retoucher à la main si l'on veut. `tools/cartes.c` en fait des traits pour l'EF9365, chargés en $4000 (30 914 octets).
- `cartes.py` : refait `cartes.txt` depuis les dessins d'origine.
- `tests/test_poker.c` : moteur comparé à un modèle en C, cartes comparées à `cartes.txt` point par point, parties au clavier, cassette et disquettes. `make test_poker TOUT=TOUT` essaie les 2 598 960 mains.

Pas encore essayé sur un vrai Squale.

## Crédits

- Jeu d'origine : Bénédicte Marty, 2026, d'après ASN Diffusion, 1983. Licence EUPL-1.2.
- Cartes : « English pattern playing cards deck » et « Atlas deck card back blue and brown » de Dmitry Fomin, Wikimedia Commons, domaine public (CC0 1.0). Rangs et signes des coins redessinés.
