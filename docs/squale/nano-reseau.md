# Nano-Réseau sur Squale

Épopée **E21** du [plan agile](../AGILE_PLAN.md). But : doter le Squale d'un **réseau
local de salle de classe**, dans l'esprit du **Nano-Réseau** de l'époque : une **tête de
réseau** qui distribue les logiciels à des **postes**, sert un disque commun et relaie les
messages entre les postes. L'implémentation reproduit le **vrai protocole Nanoréseau
Thomson/Léanord**.

## Fidèle au protocole, pas au matériel

Le Nano-Réseau d'origine (société Léanord, Plan Informatique pour Tous de 1985) équipait
surtout le parc Thomson (MO5, TO7/70, TO8…). **Aucun coupleur Nano-Réseau n'a existé
d'époque pour le Squale** d'Apollo 7 : l'implanter sur cette machine est une **invention**
(le coupleur est placé en `$F0B0`, cohérent mais non attesté).

En revanche, le **protocole** est reproduit d'après des sources (thèse de Lille 1986,
émulation MAME, datasheet MC6854, bulletins EPI) : contrôleur **MC6854 (ADLC)**, bus
**RS-485** partagé en **CSMA**, trames **HDLC** (FCS CRC-16/X-25), en-tête 3 octets
`Destinataire | Mot de contrôle | Expéditeur`, codes tâche réseau (CTR), tête de réseau.
Détails et écart précis : `NanoReseau/docs/protocole-nanoreseau-thomson.md`. Le modèle est
**au niveau trame, pas bit** (bit-stuffing, fanions et temps électrique non simulés), et le
transport inter-émulateurs passe par TCP sur la boucle locale, pas par une vraie paire
torsadée.

> Une première pile « inventée » (réseau propre au Squale, trames simples sur TCP) a
> précédé celle-ci ; elle a été retirée en 0.59.0 une fois la reproduction fidèle complète.

## Un projet autonome

Le code du coupleur vit dans un **dépôt séparé**, `~/Projets/NanoReseau` (bibliothèque C11
portable : `hdlc`, `mc6854`, `bus`, `nrp`, `tete`, `busnet`), pour servir aussi les cibles
FPGA du Squale (`nano20k_squale`, `ulx3s_squale`). Phosquale en garde une **copie
synchronisée** dans `src/io/nano/` : corriger dans NanoReseau, puis recopier (même règle que
`picowifi/`, voir `src/io/nano/LISEZMOI.md`). Le branchement propre à Phosquale — l'enveloppe
`nano` (`src/io/nano/nano.c`), `squale_plug_nano`, le décodage du bus, l'option `--nano`,
l'instantané — reste dans `machine.c`, `main.c` et `storage/state.c`.

## La carte coupleur vue du bus

Le coupleur répond en **$F0B0-$F0BF** (bloc libre ; la carte Wi-Fi est en `$F0A0`). Le
Squale le voit par les registres du **MC6854**, indice `a & 7` (`src/io/nano/nano.h`) :

| Indice | Registre |
|---|---|
| 0-3 | les 4 registres du MC6854 (état/contrôle, FIFO Rx/Tx) |
| 4 | numéro de station (lecture) |

Option **`--nano N`** (station 1 à 31). Une tête de réseau locale peut servir des
chargements à l'intérieur d'un seul émulateur. Le coupleur est pompé dans `squale_step`
(`nano_run`), porté par l'instantané, fermé à la sortie. Test `tests/test_nano.c`.

## Relier plusieurs émulateurs

Pour partager un même bus entre plusieurs Phosquale : lancer le serveur de bus
**`nanobus PORT`** (dépôt NanoReseau, un simple répéteur du bus RS-485 par TCP), puis
chaque émulateur avec **`--nano N --nano-hote 127.0.0.1:PORT`** (transport `busnet`).
Sans `--nano-hote`, le coupleur fonctionne seul sur son bus interne. Test
`tests/test_nanonet.c`.

```sh
nanobus 6503 &
phosquale --nano 1 --nano-hote 127.0.0.1:6503
phosquale --nano 5 --nano-hote 127.0.0.1:6503
```

## Feuille de route de l'épopée (voir le plan agile)

1. **Cadre HDLC** (FCS CRC-16/X-25) — fait.
2. **Contrôleur MC6854** au niveau trame — fait.
3. **Bus RS-485 partagé** en CSMA — fait.
4. **Protocole Nanoréseau** (en-tête 3 octets, trames service/information, CTR) — fait.
5. **Tête de réseau** (serveur maître, catalogue de logiciels) — fait.
6. **Intégration Phosquale** (coupleur en `$F0B0`, option `--nano N`) — fait.
7. **Transport de bus par TCP** (répéteur `nanobus`, option `--nano-hote`) — fait.
8. **Pilote 6809 en cartouche** — fait : `nano/poste.asm` → `cartouches/nanopost.rom`
   conduit le MC6854 par les registres `$F0B0` pour demander un logiciel à la tête,
   recevoir la réponse et ranger la charge en RAM. Test `tests/test_nanocart.c`.
9. À venir : chargement de logiciels généralisé, disque réseau partagé, messagerie ;
   **vraie carte** et **FPGA** (`nano20k_squale`, `ulx3s_squale`), comme E20.
