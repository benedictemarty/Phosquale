# Phosquale

Émulateur du Squale d'Apollo 7, ordinateur 8 bits français de 1984-1985, écrit en C11, sur le modèle de Phosphoric (Oric) et
Phosphector (Hector) du même auteur.

**Version 0.60.1** : prototype. Le moniteur d'origine SQMON V2R1 démarre et se pilote au clavier ; cartouches, cassettes et disquettes fonctionnent.
FLEX et le Forth-83 de 1985 démarrent depuis leur disquette, SBASIC depuis sa cartouche. Le modem appelle une adresse du réseau.

⚠️ Avertissement : ce programme est un programme généré par Claude Code sous la supervision d'un être humain : il a été utilisé pour améliorer, développer, rendre compatible ou traduire ce logiciel.

## Construire et lancer

```bash
sudo apt-get install build-essential libsdl2-dev
make                       # make SDL2=0 pour une version sans fenêtre
make tests                 # make SANITIZE=1 tests avec les contrôles de mémoire
make run                   # moniteur
make run CART=demo.rom     # cartouche
make run demo              # flocon de __sam__ sous FLEX ; DEMO=intro ou DEMO=technique pour celles de J.-F. Del Nero
make run TAPE=demo.wav ARGS="--turbo-tape --type-keys e"     # cassette, chargée et lancée
./phosquale -n -f 400 --type-keys mf100 --screenshot page.ppm
```

Des paquets prêts à l'emploi pour Linux x86-64 et Windows 64 bits sont sur https://prophet.3617.fr/ (chercher « Phosquale » dans la liste) et sur https://github.com/benedictemarty/Phosquale/releases (`make dist` et `make dist-windows` les construisent et les essaient). Les programmes pour le Squale lui-même, Invasion, SQLDOS et SQLMON, y ont leur plateforme « squale » (`make dist-squale`). `paquet/prophet.sh` met ces paquets en ligne sur Prophet (il faut l'accès au serveur, réglé dans `paquet/prophet.conf`, hors git) ; `--essai` contrôle tout sans rien envoyer, et `make test-prophet` l'essaie sur un faux serveur. Les illustrations des couvertures (`paquet/images`) sont faites avec Gemini (Google) ; le logo Squale, repris d'un prospectus d'époque, est celui d'Apollo 7.

**Navigateur** : en ligne sur https://prophet.3617.fr/squale, rien à installer. `make web` fait dans `build/web` une page à servir telle quelle, avec Invasion, SQLDOS et, si `make dist-atelier` l'a faite, la disquette atelier ; `make run-web` la montre sur http://127.0.0.1:8090/. Il faut Emscripten (`EMCC=chemin/emcc` s'il n'est pas dans le PATH). `make test-web` l'essaie dans Chrome avec Playwright ([détails](docs/web.md)).

**Windows** 64 bits (Windows 10 version 1903 ou plus récent) : `make windows WINSDL=dossier` construit `build/windows/phosquale.exe`, un seul fichier, avec `gcc-mingw-w64-x86-64` et le dossier `x86_64-w64-mingw32` de SDL2-devel (mingw).
`make test-windows` le compare à la version Linux sous Wine ; `make dist-windows` fait l'archive à distribuer, avec les licences. **Il n'a jamais été essayé sur un vrai Windows** ; le son dans la fenêtre, les manettes et le glisser-déposer n'y ont pas été essayés du tout.

Aucune ROM n'est à télécharger : **SQLMON**, un moniteur libre écrit pour ce projet, est intégré au programme. Les fichiers d'origine, s'ils sont dans `roms/`, sont préférés :

| Fichier | Contenu | Taille | CRC32 |
|---|---|---|---|
| `sqmon_2r1.bin` | moniteur SQMON V2R1 | 8192 | `ed57c707` |
| `charset_ef9365.rom` | caractères de l'EF9365 | 480 | `8d3053be` |

Les deux sont sur https://hxc2001.pages-perso.free.fr/Squale/ ; la diffusion du moniteur y est autorisée par son auteur, Didier Cugy.
Les caractères sont cherchés dans `roms/` et dans le dossier courant, puis à côté du programme et dans son dossier `roms/`. Sans eux, le programme prend ses propres caractères, libres (EUPL-1.2).

Ces **caractères libres** sont dessinés dans `rom/caracteres.txt`, un fichier de texte facile à modifier ; `make` en tire `rom/charset_libre.rom`, 480 octets au même format que `charset_ef9365.rom`. Le dessin n'est pas celui de la puce : pour une image identique à celle d'un vrai Squale, il faut le fichier d'origine. `--charset libre` les choisit même si l'original est présent.

## SQLMON, le moniteur libre

SQLMON 2026.9 rend les mêmes services que le SQMON V2R1 : démarrage sur cartouche ou disquette, commandes, texte, tracés, disquettes, cassette, modem, imprimante, musique.
Il a été écrit d'après une description du comportement de l'original (`rom/SPEC.md`), sans voir son code : méthode dans `docs/adr/0002-moniteur-libre.md`.
SBASIC, Squash, FLEX, Forth-83 et le flocon de __sam__ tournent dessus dans l'émulateur. **Il n'a jamais été essayé sur un vrai Squale.**

```sh
make run ROM=libre         # ou ./phosquale --rom libre : même si l'original est présent
make rom/moniteur.bin      # 8 Kio, assemblé depuis rom/moniteur.asm par tools/asm6809.c
```

**SQLDOS 2026.1** (nommé SQDOS jusqu'à la version 0.39.0), DOS libre compatible FLEX : `make sqldos` le construit et le démarre (`build/dos/systeme.imd`). Il lit et écrit les disquettes FLEX et lance leurs programmes.
`make travail` l'ouvre avec une disquette à soi : [mode d'emploi](docs/sqldos.md). Commandes : CAT, LIST, COPY, DELETE, RENAME, BUILD, APPEND, SAVE, FORMAT, LINK, PROT, VERIFY, TTYSET, RECUP, DATE, ASN, VERSION, JUMP, GET, MON. Retour arrière, Suppr et la flèche gauche effacent. Spécification dans `dos/SPEC.md`, essais par `make test_sqldos`, `make test-sqldos-long`, `make test-sqldos-origine` et `make contre-dos`.

**Dynastar** : `make dynastar` lance cet éditeur de texte de 1982 sous SQLDOS, avec un module d'écran écrit pour le Squale ; ses fichiers, du domaine public, ne sont pas dans le dépôt ; `make dist-dynastar` en fait une disquette pour le catalogue, `make dist-atelier` une autre avec Dynasoft Pascal et DynaForm ([mode d'emploi](docs/sqldos.md#écrire-avec-dynastar)).

**Invasion** : `make invasion` construit et lance un jeu de tir spatial original, en cartouche ; `make invasion-cassette` et `make invasion-disquette` le chargent autrement ([règles](jeux/invasion/LISEZMOI.md)).

**Poker** : ce vidéo-poker a son propre dépôt, [SqPoker](https://github.com/benedictemarty/SqPoker) ; mis à côté de Phosquale, il se lance par `make run` depuis son dossier.

**Jeux** : `make jeu` démarre SQLDOS sur la disquette `roms/jeux.imd` (non fournie) et affiche son menu ; taper le nom du jeu, puis Ret.

Pour essayer une ROM modifiée : changer les sources dans `rom/`, lancer `make`, puis choisir `moniteur.bin` dans le menu F1.

Différences voulues avec l'original : ce qui sort de l'écran est coupé au lieu de revenir de l'autre côté ; la position du crayon n'est pas doublée ; les touches se répètent
plus vite ; pas de ligne vide en trop quand l'écran défile ; les réglages de la musique sont gardés d'un appel à l'autre. Les arcs sont tracés un peu autrement, et plus vite.
`make comparaison` soumet les deux moniteurs aux mêmes appels tirés au hasard et relève les écarts (il faut `roms/sqmon_2r1.bin`) ; ceux qui sont gardés sont dans `rom/JOURNAL.md`.

## Clavier

Les lettres et signes suivent la disposition du clavier hôte, les chiffres leur rangée. **Au démarrage, le Squale est verrouillé : les
chiffres donnent des symboles. Appuyer une fois sur Shift.** Manettes : une manette branchée au PC est la manette 1, une seconde la manette 2 (croix ou stick, n'importe quel bouton pour le tir) ; sans manette, le pavé numérique fait la manette 1, 0 pour le tir.
F1 menu, F2 et F4 instantané rapide, F5 réinitialise, F6 et F7 cassette, F10 quitte, F11 plein écran, F12 copie d'écran.

Commandes du moniteur : `Mxxxx` montre la mémoire (P, N, Q), `Gxxxx` lance un programme, `R` réinitialise, `D` démarre sur la
disquette.

## Menu (F1)

La machine s'arrête pendant que le menu est ouvert. On y choisit la ROM (moniteur libre, d'origine, ROM d'amorçage ou fichier), la cartouche, la cassette et les deux disquettes, la protection
des disquettes, le volume et la taille de la fenêtre, l'imprimante, l'adresse du modem, la carte Wi-Fi et le disque N:. La liste montre d'abord les fichiers de `cartouches/`, `cassettes/`, `disquettes/`, `roms/`, `rom/`, du dossier
courant et de celui du fichier en place.

**« Parcourir les dossiers de l'ordinateur »**, en deuxième ligne, mène partout ailleurs : Entrée ouvre un dossier ou prend un fichier, Gauche ou Effacement remonte
au dossier parent (sous Windows, jusqu'à la liste des lecteurs), une lettre va au nom qui commence par elle, Échap revient à la liste. On peut aussi déposer un fichier sur la fenêtre.
Seuls les fichiers au bon format sont montrés : ROM `.rom` ou `.bin` de 4 ou 8 Kio, de n'importe quel nom ; cartouche `.rom` ou `.bin` de 64 Kio au plus ; cassette `.wav` ; disquette `.imd` ou `.dsk` ;
instantané `.sqs`. Le menu dit combien de fichiers il a écartés parce que leur contenu ne correspond pas à leur extension.

Changer de ROM ou de cartouche relance la machine.

« Enregistrer la configuration » écrit `phosquale.cfg`, relu au prochain lancement avec fenêtre (`--config FICHIER` pour un autre, `--no-config` pour aucun).
La ligne de commande l'emporte : si elle donne une cartouche, une cassette ou une disquette, celles du fichier sont ignorées.

## Instantanés

**F2** sauve la machine dans `etats/rapide.sqs` en remplaçant le précédent, **F4** la reprend. La ligne « Instantanés » du menu F1 en garde autant qu'on
veut (`etats/etat0001.sqs`...). `--state FICHIER` en reprend un au lancement, `--save-state FICHIER` en écrit un à la sortie.

Un instantané contient tout : moniteur, cartouche, cassette et disquettes ; il n'a pas besoin des fichiers d'origine, et ne doit pas être diffusé avec des
logiciels protégés. **Il ne fait jamais reculer un fichier de disquette** : si celui-ci a changé depuis, il reste tel quel, et les écritures suivantes vont
dans `FICHIER.etat1.imd`, à côté ; le menu l'annonce.

## Imprimante

Avec la fenêtre, une imprimante est branchée d'office. La ligne « Imprimante » du menu F1 en choisit la sorte ; en changer commence un nouveau fichier.

| Sorte | Résultat dans `impressions/` |
|---|---|
| texte | `texte-001.txt`..., les caractères tels quels |
| Epson FX-80, MT-80 | `page-001.png`..., une image par feuille de 11 pouces, codes ESC compris ; la MT-80 était l'imprimante d'origine |
| aucune | rien : un programme qui imprime attend, comme sur la vraie machine |

Rien n'est créé avant la première impression. Pour imprimer : `PLIST` en SBASIC, `P,` devant une commande FLEX (`P,CAT`), `PRINTER` en Forth. La disquette de SQLDOS a `PRINT.SYS`, le pilote que cherchent les programmes FLEX qui impriment.
En ligne de commande : `--printer FICHIER`, en `.png` pour l'Epson, sinon en texte ; sans fenêtre, il n'y a pas d'imprimante sans cette option.

## Crayon optique

La souris le remplace : **bouton gauche enfoncé, le crayon touche l'écran** à cet endroit. En SBASIC :

| Instruction | Effet |
|---|---|
| `PEN 0` | attend que le crayon désigne un point lumineux |
| `PEN 1` | lit tout de suite ; XPEN et YPEN valent -1 si le point est trop sombre |
| `PEN 2` | de même, mais l'écran s'illumine : tout point est vu, même noir |

Écrire `PEN 0` et non `PEN` : sans paramètre, SBASIC 2.36 et 2.37 perdent les coordonnées. YPEN est exact ; XPEN sort doublé et avance de 8 en 8,
c'est le calcul du moniteur 2R1 : `(XPEN-4)/2` donne la colonne, à quatre points près. Avec `-n`, `--pen X,Y` pose le crayon.

## Modem

Le modem V23 du Squale (réception à 1 200 bauds, émission à 75) appelle ici une adresse TCP. La donner par la ligne « Modem » du menu F1 (`HOTE:PORT`,
Entrée pour valider, Suppr pour débrancher) ou par `--modem HOTE:PORT`. **L'appel ne part que lorsqu'un programme du Squale prend la ligne** ; rien n'est chiffré.

### Carte Wi-Fi

`--wifi` branche la carte Wi-Fi picowifi2ext (un Raspberry Pi Pico W sur la prise d'extension, projet de 2026 pas encore construit) en F0A0-F0AF, pour essayer sans matériel les programmes qui s'en servent. Absente par défaut. La ligne « Carte Wi-Fi » du menu F1 la branche ou la retire en marche (la retirer coupe l'appel) et dit si un appel est en cours ; « Enregistrer la configuration » la garde pour les lancements suivants. Un programme qui ne cherche la carte qu'à son départ est à relancer. Elle sait aussi **répondre** à un appel (`AT+CIPSERVER`, `ATA`, réponse automatique `ATS0`), pour héberger un serveur depuis le Squale : l'écoute est liée à la boucle locale (127.0.0.1), rien n'est ouvert au réseau. Une cartouche de démonstration `cartouches/serveur.rom` (source `serveur/serveur.asm`, `make cartouches/serveur.rom`) tient un petit serveur Vidéotex sur le 3615 : voir [docs/squale/serveur-videotex.md](docs/squale/serveur-videotex.md).
Le programme compose lui-même par `ATDT hôte:port` ; **rien ne part avant**. Le Wi-Fi est le réseau de l'ordinateur : toujours joint, tout nom et tout mot de passe sont acceptés et rien n'en est gardé sur le disque. Pas de liaison chiffrée : un appel vers un port donné par `AT+TLSPORT` finit par `NO CARRIER`, sans rien envoyer. Pas d'appel reçu.

**Disque N:** : sous SQLDOS, la commande `NET` lit à travers cette carte une disquette rangée sur un serveur ([mode d'emploi](docs/sqldos.md#n-le-disque-du-réseau)). Le menu F1, « Disque N: du réseau », branche la carte et tape `NET`. **Sans rien changer au Squale**, F1, « Disquette 1 » ou « Disquette 2 », « Disquette de Prophet, par Internet » met la même disquette dans un lecteur, pour n'importe quel système. `make serveur` prête à N: les disquettes d'un dossier du PC.

### Terminal

`make` fabrique `cartouches/terminal.rom`, un petit terminal, pour le moniteur 2R1 ou SQLMON :

```bash
make run CART=cartouches/terminal.rom ARGS="--modem localhost:2300"
```

Répondre `O` pour un serveur Minitel, `N` pour du texte simple. En mode Minitel, les dessins (mosaïques) restent en blanc et les accents sont omis.
Les touches sont celles de SQTEL, le terminal d'époque, d'après sa page d'aide :

| Minitel | Squale | | Minitel | Squale |
|---|---|---|---|---|
| Envoi | Ret | | Sommaire | Échap 6 |
| Connexion/Fin | Échap 1, raccroche | | Guide | Échap 7 |
| Annulation | Échap 2 ou effacement | | Retour | Échap 8 ou haut |
| Correction | Échap 3 ou gauche | | Suite | Échap 9 ou bas |
| Répétition | Échap 4 | | | |

Appuyer sur Échap, relâcher, puis le chiffre. L'archivage (Échap 0) et l'aide (flèche droite) de SQTEL n'existent pas ici. On peut taper pendant la réception : rien ne se perd. En ligne, le terminal lit lui-même le clavier ; le voyant Lock ne suit donc plus
la touche Shift jusqu'à la fin de l'appel, et les accents ne se tapent pas. En texte simple, Échap 1 raccroche aussi, et une page
pleine s'efface au lieu de défiler, le défilement étant trop lent pour 1 200 bauds.

## Débogueur

`./phosquale -d` ouvre un débogueur dans le terminal, arrêté sur la première instruction ; `?` donne l'aide. Pas à pas, points d'arrêt, arrêt sur
écriture, désassembleur, mémoire, registres du 6809 et de l'EF9365. Avec la fenêtre, **F9** y revient ; dans un terminal, Ctrl+C aussi.
Sans clavier, il lit ses commandes sur l'entrée : `printf 'b F32D\ng\nd\nq\n' | ./phosquale -n -d`.

## Cassettes

Fichiers WAV PCM, 8 ou 16 bits. `E` charge et lance, `C` charge seulement, `Sxxxxyyyyzzzz` enregistre de xxxx à yyyy non compris, avec zzzz pour
adresse de lancement. Le Squale ne commande pas le magnétophone : ici, la lecture part seule quand un programme écoute.
**F6** lecture ou pause, **F7** rembobine ; `--turbo-tape` accélère le chargement (près de quatre minutes pour certaines bandes, sinon).
Un `.wav` déposé sur la fenêtre remplace la cassette, un autre fichier la cartouche. `--record sortie.wav` écrit à la sortie ce que `S` a enregistré.

## Disquettes

`--disk FICHIER` et `--disk2 FICHIER` branchent la carte contrôleur et remplissent les deux premiers lecteurs. Le moniteur démarre alors tout
seul sur la disquette ; si elle n'est pas amorçable, il rend la main après quelques secondes. Formats : `.dsk` (secteurs de 256 octets rangés
comme dans les images de FLEX) et `.imd` (ImageDisk). Un `.dsk` ou un `.imd` déposé sur la fenêtre va dans le premier lecteur.

**Comme sur la vraie machine, ce que le Squale écrit reste** : le fichier est réécrit à la sortie si la disquette a changé. `--protect` l'évite.
`--new-disk vierge.imd` crée une disquette à formater.

## Documentation

**[Manuel de développement : les outils, puis des exemples pas à pas](docs/manuel/README.md)** (`make exemple NOM=attrape`, `make nouveau NOM=monjeu`)

**[Tout sur le Squale : matériel, moniteur, logiciels, histoire, liens](docs/squale/README.md)** · [Matériel et exactitude](docs/ACCURACY.md) · [Plan agile](docs/AGILE_PLAN.md) · [Architecture](docs/adr/0001-architecture.md)

## Sources et licence

EUPL-1.2, SQLMON compris. Le schéma et les relevés du matériel sont de Jean-François Del Nero (https://github.com/jfdelnero/Apollo_7_Squale). La matrice du
clavier et les commandes de l'EF9365 viennent de la lecture des pilotes de MAME (Miodrag Milanovic, Jean-François Del Nero, BSD-3-Clause),
dont aucun code n'est repris. Les caractères libres de l'EF9365 (`rom/caracteres.txt`) partent de la police 5 x 7 de Phosphoric, d'où vient aussi `include/font.h`, la police du menu : unscii-8 de Viznut (domaine public),
icônes sous licence zlib.
