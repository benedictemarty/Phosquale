# Nano-Réseau sur Squale

Épopée **E21** du [plan agile](../AGILE_PLAN.md). But : doter le Squale d'un **réseau
local de salle de classe**, dans l'esprit du **Nano-Réseau** de l'époque : un **maître**
qui distribue les logiciels à des **postes**, sert un disque commun et relaie les
messages entre les postes.

## Avertissement : une extension inventée

À ma connaissance, **aucun coupleur Nano-Réseau n'a existé pour le Squale** d'Apollo 7.
Le Nano-Réseau d'origine (société Léanord, Plan Informatique pour Tous de 1985) équipait
surtout le parc Thomson (MO5, TO7/70, TO8…). Ce que j'en sais avec assez de certitude :

- réseau **pédagogique** en **bus**, un câble chaîné de poste en poste ;
- un poste **maître** (souvent un compatible PC ou une machine à disquettes) et des
  **postes élèves** souvent **sans disquette**, alimentés en logiciels par le maître ;
- une **carte coupleur** enfichée dans chaque machine ;
- de l'ordre d'une **trentaine de postes** par segment.

Ce que je **ne garantis pas** et que je n'invente donc pas comme un fait historique :
le débit exact du bus, le détail des trames, le brochage précis du coupleur Léanord.

Cette extension est donc une **création**, cohérente avec le Squale et avec le reste de
Phosquale, **pas** la reconstitution d'un matériel d'époque. Elle est décidée avec
l'utilisateur (2027-01-01) : nouvelle carte coupleur dédiée sur le bus, plusieurs
instances de l'émulateur en réseau réel, et les trois fonctions (chargement de logiciels,
disque réseau partagé, messagerie).

## Un projet autonome

Depuis la 0.50.0, à la demande de l'utilisateur, le code du coupleur vit dans un **dépôt
séparé**, `~/Projets/NanoReseau` (bibliothèque C11 portable, `nano.c` + `nano.h`), pour
servir aussi les cibles FPGA du Squale (`nano20k_squale`, `ulx3s_squale`). Phosquale en
garde une **copie synchronisée** dans `src/io/nano/` : corriger dans NanoReseau, puis
recopier (même règle que `picowifi/`, voir `src/io/nano/LISEZMOI.md`). Le branchement
propre à Phosquale (`squale_plug_nano`, décodage du bus, option `--nano`, instantané)
reste dans `machine.c`, `main.c`, `config.c` et `storage/state.c`.

## La carte coupleur vue du bus (fait, 0.49.0)

Le coupleur répond en **F0B0-F0BF** (bloc libre ; la carte Wi-Fi est en F0A0). Quatre
registres, comme la carte Wi-Fi, indice `a & 3` (`src/io/nano/nano.h`, `src/io/nano/nano.c`) :

| Adresse | Lecture | Écriture |
|---|---|---|
| F0B0 | **état** (bits ci-dessous) | **commande** |
| F0B1 | octet **reçu** du maître (file rx) | octet **émis** vers le maître (file tx) |
| F0B2 | **signature** `$4E` (« N ») | — |
| F0B3 | **version** `$01` | — |

Bits d'état :

- `N_RECU` (1) : un octet au moins attend d'être lu en F0B1 ;
- `N_LIBRE` (2) : la file d'émission a de la place ;
- `N_CONNECTE` (4) : la liaison au maître est montée ;
- `N_MAITRE` (8) : ce poste tient le rôle de maître.

Commandes (écriture en F0B0) : `N_CMD_RAZ` (1) vide les deux files.

Deux files d'octets sans verrou, sur le modèle de `picowifi/carte.h` : `rx` (maître →
poste, 4096 octets) et `tx` (poste → maître, 1024 octets). Le côté hôte (transport,
maître, essais) les remplit et les vide par `nano_deliver` et `nano_take`.

La signature distincte (`$4E` au lieu de `$50`) permet à un programme de reconnaître le
coupleur sans le confondre avec la carte Wi-Fi. Option `--nano` ; réglage `nano=oui` du
fichier de configuration ; sauvegarde d'instantané comme les autres cartes.

## Le transport entre instances (à venir)

Plusieurs Phosquale dialogueront par la **boucle locale** (127.0.0.1), réseau déjà
présent pour la carte Wi-Fi et le serveur Vidéotex (`src/io/net.c` : `net_listen`,
`net_connect`, liés à 127.0.0.1, rien n'est exposé au réseau). Le **maître** écoute et
relaie des **trames adressées** `{source, destination, type, longueur, charge}` entre les
postes ; destination 0 = maître, 1 à 31 = postes, 255 = diffusion. Types prévus : chargement
de programme, accès au disque commun, message. Ce choix reste à figer en E21.2.

## Feuille de route de l'épopée (voir le plan agile)

1. **Coupleur vu du bus** — fait (0.49.0) : registres, option, configuration, instantané, test.
2. **Transport hôte multi-instances** — fait dans NanoReseau (0.2.0, 0.2.1) : maître concentrateur sur la boucle locale (`maitre`), trames adressées `[dst][src][type][long]` + charge (`trame`), poste reliant un coupleur au maître (`poste`) ; transport neutralisé sous WebAssembly. **Branché dans Phosquale (0.56.0)** : `trame`/`hote` recopiés dans `src/io/nano/`, option **`--nano-hote HOTE:PORT`** (+ `--nano-numero N`, 1 à 31) qui relie le coupleur à un maître ; le transport est pompé dans `squale_step` (`poste_tourne`), porté par l'instantané, fermé à la sortie.
3. **Pilote station côté 6809** — fait (0.51.x) : cartouche `nano/poste.asm` → `cartouches/nanopost.rom`, démonstration « poste écho » qui lit une trame du coupleur (en-tête + charge) et la renvoie à l'expéditeur, en respectant `N_RECU` / `N_LIBRE`. Sur le modèle de `dos/reseau.asm` et `serveur/serveur.asm`. Testée par le groupe « cartouche » de `test_nano` (le test joue le maître via `nano_deliver` / `nano_take`).
4. **Chargement de logiciels** : le maître télécharge et lance un programme sur un poste sans disquette (cœur historique du Nano-Réseau).
5. **Disque réseau partagé** : prolonge N:, un volume commun servi par le maître, lecture puis écriture.
6. **Messagerie** : échange de messages et de fichiers poste-à-poste et avec le maître.
7. **Serveur maître côté hôte** : catalogue, notice, outil.
8. **Essais bout à bout** puis **vraie carte** et **FPGA** (`nano20k_squale`, `ulx3s_squale`), comme E20.

## Mode fidèle (coupleur MC6854)

À côté du coupleur inventé ci-dessus, un **coupleur fidèle** reproduit le **vrai** protocole
Nanoréseau Thomson/Léanord (voir `NanoReseau/docs/protocole-nanoreseau-thomson.md` et
`NanoReseau/docs/mode-fidele.md`) : contrôleur **MC6854 (ADLC)**, bus **RS-485** partagé en
**CSMA**, trames **HDLC** (FCS CRC-16/X-25), protocole à en-tête 3 octets
`dst | mot de contrôle | exp` et codes tâche réseau (CTR), tête de réseau servant des
chargements. Il est exposé sur le bus en **$F0B0** (indice `a & 7` : registres 0-3 = MC6854,
registre 4 = numéro de station) par le coupleur `nanofid` (`src/io/nano/nanofid.c`), via
l'option **`--nano-fidele N`** (exclusive de `--nano` / `--nano-hote`). Test
`tests/test_nanofidele.c`.

Pour **relier plusieurs Phosquale** sur un même bus fidèle : lancer le serveur de bus
`nanobus PORT` (dépôt NanoReseau), puis chaque émulateur avec
**`--nano-fidele N --nano-fidele-hote 127.0.0.1:PORT`** (transport `busnet`, un simple
répéteur). Test `tests/test_nanofidnet.c`. Reste à faire : un pilote 6809 en cartouche
qui conduise le MC6854 depuis le Squale.
