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

## Reste à faire

| Étape | Contenu |
|---|---|
| E20.3 | Format de pages Vidéotex (source → flux Télétel `.vdt`) et arborescence de choix |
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
