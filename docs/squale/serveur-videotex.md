# Serveur Vidéotex sur Squale (type Télématic)

Épopée **E20** du [plan agile](../AGILE_PLAN.md). But : héberger sur le Squale un
serveur Vidéotex monovoie, à la manière de la cartouche **Télématic** du Telestrat
(décrocher un appel, envoyer des pages Télétel, suivre une arborescence de choix,
tenir une messagerie, lire les touches de fonction).

Le rôle **serveur** se distingue du rôle **terminal** : un serveur *émet* les pages
et *reçoit* les touches de l'appelant ; un terminal fait l'inverse. Le rendu
graphique (mosaïques Télétel, couleurs) est à la charge du **client** appelant, pas
du serveur : le Squale-serveur n'a donc pas à dessiner du Vidéotex, seulement à
produire le flux de codes.

## Pourquoi pas le modem V23 d'origine

Le serveur ne peut **pas** passer par le modem V23 (EFB7510) d'origine du Squale,
pour une raison d'horloge du 6850, pas de volonté :

- Le **6850** a deux entrées d'horloge séparées, **RxCLK** et **TxCLK**, et un
  diviseur ÷1, ÷16 ou ÷64 (bits CR1-CR0 du registre de commande). Sur le Squale,
  **RxCLK est fixe à 19,2 kHz** → réception à **1200 bauds** en ÷16 (ou 300 en ÷64) ;
  il n'y a aucun diviseur qui donne **75 bauds en réception**.
- L'émission à 75 bauds est obtenue autrement : **REG1 bit 4** (`$F010`) commute
  l'horloge TxCLK (moniteur `SWI 47` : `$42` émet à 75, `$43` émet à 1200). Ce levier
  agit sur TxCLK seul, **jamais sur RxCLK**.
- Or un serveur V23 standard doit **recevoir la voie retour à 75 bauds** (la touche
  tapée par le Minitel appelant). Le Squale en est incapable : il est câblé pour
  *recevoir à 1200*, c'est-à-dire pour être un **terminal**, pas un serveur.

Le `terminal.rom` du dépôt tourne d'ailleurs parfaitement en rôle terminal sur ce
modem (émet 75 / reçoit 1200).

### La seule piste V23 côté serveur, à vérifier sur matériel

D'après la note d'application EFB7510, le composant sélectionne son mode par la
broche **MC/BC** (75 / 150 / 1200 bauds) et pourrait aussi fonctionner en
**1200/1200 semi-duplex**. Dans ce mode, les deux sens sont à 1200 bauds : le 6850
du Squale **sait** recevoir à 1200 (RxCLK 19,2 kHz ÷16) et émettre à 1200 (REG1
bit 4 = 1). Un serveur 1200/1200 serait donc possible **si** :

1. le Squale laisse le logiciel mettre l'EFB7510 dans ce mode (brochage MC/BC — non
   établi sur le schéma rétro-conçu, à lever) ;
2. l'appelant parle aussi en 1200/1200 (donc **pas un Minitel standard** 1200/75,
   mais un autre Squale ou une passerelle moderne).

C'est l'objet du **spike E20.7**, à trancher sur une vraie carte et sur la fiche
technique de l'EFB7510. Tant que ce n'est pas levé, le serveur passe par la carte
Wi-Fi.

## Architecture retenue : la carte Wi-Fi picowifi2ext

La carte Wi-Fi (`$F0A0-F0AF`, épopée E16) contourne entièrement le V23 et le 6850 :
c'est du TCP sur registres parallèles, au débit voulu. Son firmware AT gère déjà
tout le côté serveur (`AT+CIPSERVER`, `ATA`, `RING`, réponse automatique `S0`). Le
même chemin marche **en émulation (`--wifi`) et sur la vraie carte**, et convient à
un client couleur comme **SQMINITEL** (E16).

### Étape 1 — transport serveur dans l'émulateur (fait, 0.47.0)

- `net_listen` / `net_accept` (`src/io/net.c`) : écoute TCP **liée à 127.0.0.1**
  seulement — rien n'est exposé au réseau, comme le reste de l'émulateur. Le
  navigateur ne peut pas écouter (version WebAssembly : refus propre).
- `wifi.c` : `op_listen` ouvre/ferme l'écoute selon `AT+CIPSERVER=1,port` /
  `=0` ; `op_accept` décroche l'appel en attente. À l'arrivée d'une connexion,
  `tick()` appelle `at_modem_ring()` → le modem émet `RING`, puis répond seul si
  `ATS0` ≥ 1 (ou sur `ATA`). Le serveur **reste en écoute** entre deux appels.
- Remise à zéro / retrait de la carte / instantané : l'écoute et l'appel en attente
  sont refermés proprement (pas de descripteur qui traîne).
- Test : groupe « serveur » de `tests/test_wifi.c` — le PC appelle la carte, sonnerie
  et décrochage S0, échange dans les deux sens, raccrochage, **second appel** (preuve
  que l'écoute persiste), arrêt du serveur. Passe sous `make tests` et
  `make SANITIZE=1 tests`.

### Étape 2 — moteur serveur 6809 en cartouche (fait, 0.48.0)

`serveur/serveur.asm` → `cartouches/serveur.rom` (assemblée par `asmram`,
`make cartouches/serveur.rom`). Cartouche autonome, bootée par le moniteur :

- `INIT` met la carte en serveur : `ATE0`, `ATS0=1` (réponse automatique),
  `AT+CIPSERVER=1,3615` (le 3615 du kiosque Minitel).
- Boucle : attend un appel (lit jusqu'à `CONNECT`), **sert la session**, puis
  revient en écoute pour l'appelant suivant.
- Session : envoie la page d'accueil, puis suit les **touches de fonction** —
  `Envoi` (SEP `A`) → page 2, `Sommaire` (SEP `F`) → accueil — et fait l'**écho**
  des touches imprimables. Raccrochage détecté par le bit 2 de `NETAT`.
- Primitives Wi-Fi côté 6809, sur le modèle de `dos/reseau.asm` : `ENVOIE` (attend
  le bit 1), `RECOIS` (attend le bit 0), `CHAINE`, `$43` pour raccrocher.
- Les pages sont minimales (texte + `FF`) ; le format riche vient en E20.3.
- Test : groupe « cartouche » de `tests/test_wifi.c` — appel, page d'accueil,
  touches Envoi/Sommaire, écho, raccrochage, **second appel**. Passe sous
  `make tests` et `SANITIZE=1`.

### Étape 3 — moteur d'arborescence (fait, 0.51.0)

`serveur/serveur.asm` devient **piloté par une arborescence**, à la manière de la
Télématic : au lieu de deux pages câblées, une table de descripteurs relie les
pages par les touches de fonction et les choix de menu.

Modèle repris du **« Manuel des applications télématiques »** (annexe A1) et de
l'analyse de la cartouche Telematic V2.0b (désassemblée `assinie/Telematic`, CPU
6502 — non transposable, mais les concepts et les codes Télétel le sont). Les
offsets exacts de la Télématic ne sont **pas** copiés (le format fichier du manuel
et la structure RAM de la V2.0b diffèrent déjà) ; on garde en revanche
**rigoureusement** les codes Télétel standard, seuls interopérables avec un vrai
Minitel.

Descripteur de page (table `PAGES`, taille fixe) :

| Offset | Taille | Rôle |
|---|---|---|
| +0 | 2 | pointeur vers le flux Vidéotex (`FF … 0`) |
| +2 | 1 | index page **SUITE** (`$FF` = aucune) |
| +3 | 1 | index page **RETOUR** (`$FF` = aucune) |
| +4 | 1 | nombre de choix du menu (0 = page simple) |
| +5 | 5 | index cible des choix **1..5** (`$FF` = absent) |
| +10 | 7 | **nom / mot-clef** (majuscules, complété d'espaces) |

Navigation (touches de fonction Minitel, après `SEP` = `$13`) :

- **Envoi** (`A`) : valide la saisie — un **chiffre** `1..9` choisit l'entrée de
  menu correspondante ; sinon le tampon est cherché comme **mot-clef** parmi les
  noms de pages (lien implicite) et saute directement à la page trouvée.
- **Suite** (`H`) / **Retour** (`B`) : glissent le long de la branche (liens
  explicites) ; **Sommaire** (`F`) : revient à la page 0.
- **Correction** (`G`) : efface le dernier caractère saisi ; **Annulation** (`E`) :
  vide le tampon. Les caractères imprimables sont ajoutés au tampon (forcés en
  majuscule) et renvoyés en **écho**.

Codes Télétel émis (confirmés par la désassemblée) : `FF` (`$0C`) efface l'écran,
positionnement curseur `US`(`$1F`)+`y+$40`+`x+$40`, `REP`(`$12`)+`n+$40` répétition,
`ESC`(`$1B`)+attribut. L'arborescence **DEMO** livrée : sommaire à deux choix
(`1 INFOS`, `2 JEUX`), page INFOS en deux écrans reliés par Suite/Retour, accès
direct par les mots-clefs `INFOS` et `JEUX`.

- Test : groupe « cartouche » de `tests/test_wifi.c` — sommaire, choix de menu par
  numéro, Suite/Retour, Sommaire, accès par mot-clef, second appel. Passe sous
  `make tests` et `SANITIZE=1`.

Reste pour l'« IHM de composition » proprement dite : les **éditeurs sur le
Squale** (composition de pages et édition d'arborescence), façon Télématic — voir
« Reste à faire ».

### Étape 3c.1 — noyau de l'éditeur de pages (fait, 0.52.0)

`editeur/editeur.asm` → `cartouches/editeur.rom` (1 Kio). Un **éditeur de pages
Vidéotex** sur le Squale, premier palier (jeu G0), dans l'esprit de l'éditeur de
pages de la Télématic.

- **Modèle de page** : une grille **40 × 24** de codes G0 en RAM (`$6000`,
  960 octets, hors image cartouche). La rangée 0 de l'écran reste au moniteur,
  comme la ligne serveur de la Télématic.
- **Affichage** : à l'entrée, effacement (`$0C`) puis dessin des 24 rangées par le
  moniteur (SWI 01) ; le curseur est resynchronisé par `01 l c` après chaque
  action.
- **Saisie** (SWI 00) : **flèches** `$08`/`$09`/`$0A`/`$0B` (gauche/droite/bas/haut,
  bornées à la page), **Retour chariot** (`$0D`) en début de rangée suivante,
  caractères imprimables `$20`–`$7E` écrits dans la grille puis à l'écran, curseur
  avancé. **CTRL-C** (`$03`) sérialise.
- **Sérialisation `.VDT`** : dans un tampon RAM (`$6800`), `FF` (`$0C`) en tête puis,
  pour chaque rangée, positionnement `US`(`$1F`)+`y+$40`+`x+$40` suivi des
  40 caractères, terminé par `0` — flux relisible tel quel par le moniteur ou par
  un client Minitel. Format recoupé sur l'annexe A0 du manuel et la désassemblée.

- Test : `tests/test_editeur.c` (headless) — page vide, saisie « HI », flèche bas,
  écriture hors origine, bornage à gauche, retour chariot, puis sérialisation ;
  les touches sont injectées par la file clavier du moniteur (`nfile`/`file`).
  Passe sous `make test_editeur` et `SANITIZE=1`.

### Étape 3c.2 — attributs de couleur (fait, 0.54.0)

La page garde maintenant un **plan de couleurs** en parallèle des codes G0 : un
octet par case (`$6400`, 960 octets), **encre** en poids fort et **fond** en poids
faible, en **indices Télétel 0–7** (noir, rouge, vert, jaune, bleu, magenta, cyan,
blanc). Une **couleur courante** (`CURCOL`, défaut encre blanche sur fond noir)
s'applique aux caractères saisis.

- **Choix de la couleur** façon Télétel : **`ESC`** (`$1B`) puis l'attribut —
  `$40`–`$47` pour l'encre, `$50`–`$57` pour le fond. La saisie suivante prend la
  nouvelle couleur ; le curseur ne bouge pas.
- **Affichage** : les numéros de couleur du moniteur diffèrent de ceux du Télétel
  (moniteur : 0 blanc … 7 noir ; Télétel : 0 noir … 7 blanc), donc une petite table
  `T2M` traduit l'indice Télétel en indice moniteur, puis on émet `$04` (encre) et
  `$05` (fond) avant la case. L'émission n'a lieu qu'au **changement** de couleur le
  long d'une rangée.
- **Sérialisation `.VDT`** : émet les vrais codes **`ESC` Télétel** (`ESC`+`$40`+encre,
  `ESC`+`$50`+fond), une fois par changement de couleur sur la rangée — relisibles
  par un client Minitel, au contraire des codes `$04`/`$05` propres au moniteur.

- Test : `tests/test_editeur.c` — couleur par défaut, `ESC $42` (encre verte),
  report sur les caractères et rangées suivantes, attributs dans le flux `.VDT`.

### Étape 3c.3 — mode graphique G1 (fait, 0.54.0 ; flux complet, 0.55.0)

Les pages Minitel alternent **texte (G0)** et **mosaïques (G1)**, un jeu de
64 caractères graphiques où chaque case est une grille 2×3 de pavés. L'éditeur
gère maintenant ce mode :

- un **drapeau G1** est rangé dans le **bit 7** de l'octet de couleur de chaque case
  (l'encre et le fond n'occupent que 3 bits chacun) ; la couleur courante `CURCOL`
  porte aussi ce bit.
- on bascule la saisie façon Télétel par **`SO`** (`$0E`, CTRL-N) pour passer en G1 et
  **`SI`** (`$0F`, CTRL-O) pour revenir en G0. La bascule ne déplace pas le curseur.
- **sérialisation `.VDT`** : l'état de jeu est remis à G0 au début de chaque rangée
  (après le positionnement `US`), puis `SO`/`SI` sont insérés dès qu'une case change
  de jeu, avant les attributs de couleur `ESC` et le code — flux conforme Télétel.

À l'écran, une case G1 est pour l'instant rendue par un **pavé grisé** (`$7F`,
placeholder) : le moniteur dessine des caractères, pas des mosaïques. Le **tracé
bitmap fidèle** des 64 mosaïques 2×3 sur l'EF9365 (cases de 6×9 points, coin en
`x = 6·colonne + 2`, `y = 9·ligne − 1`) est une étape à part. Le flux `.VDT` produit,
lui, les **vrais codes mosaïque** : une page composée ici s'affiche correctement sur
un vrai Minitel ou sur le client couleur SQMINITEL.

- Test : `tests/test_editeur.c` — bascule `SO`/`SI`, report du drapeau sur la case,
  `SO` devant une case graphique dans le flux `.VDT`.

Reste pour l'éditeur de pages : **tracé bitmap des mosaïques G1** sur l'EF9365,
**accents G2**, **vidéo inverse / clignotement / double taille** (via `ESC` aussi),
couper/coller et mini-pages, et la **sauvegarde disque** du `.VDT` via SQDOS
(E20.3c.4 et suivantes).

## Reste à faire

| Étape | Contenu |
|---|---|
| E20.3c | Éditeur de **pages Vidéotex** sur le Squale — noyau G0 **fait (0.52.0)**, couleurs `ESC` **faites (0.54.0)**, mode graphique G1 `SO`/`SI` **fait (0.55.0, modèle + flux `.vdt` ; rendu bitmap à venir)** ; reste tracé des mosaïques, accents G2, vidéo inverse/clignotement/double taille, sauvegarde disque |
| E20.3d | Éditeur d'**arborescence** sur le Squale (types de page, nom, temporisation, protection, liens, sauvegarde `.srv`) |
| E20.4 | Messagerie / boîtes aux lettres |
| E20.5 | Serveur DEMO (décroche, sert des pages, répond aux touches) et notice |
| E20.6 | Bout à bout avec un client couleur (SQMINITEL) ; démonstration |
| E20.7 | Spike matériel : mode 1200/1200 de l'EFB7510 (broche MC/BC sur le Squale) ; essai sur la vraie carte picowifi2ext |
| E20.8 | Portages FPGA : carte Wi-Fi sur `nano20k_squale` et `ulx3s_squale` |

## Références

- `docs/squale/materiel.md` : modem EFB7510 (V23), ACIA EF6850, REG1, prise de ligne.
- `rom/SPEC.md` : moniteur `SWI 47` (`$42`/`$43`), positionnement curseur « façon Vidéotex » (`1F l c`).
- `src/io/picowifi/at_modem.c` : `AT+CIPSERVER`, `ATA`, `RING`, registre `S0`.
- `tools/terminal.c` : décodage des codes Vidéotex côté terminal (mosaïques, touches SQTEL).
