# Logiciels

Aucun fichier n'est fourni. « Joint à p=N » : pièce jointe du message N, voir [liens.md](liens.md). Droits : seule la diffusion de SQMON V2R1 est
explicitement autorisée par son auteur (p=107500) ; pour le reste, rien de clair n'a été trouvé, sauf pour des logiciels FLEX libérés par leurs auteurs, comme Dynastar, voir plus bas.

## D'époque

| Nom | Support | Notes |
|---|---|---|
| SBASIC 2.36 (15.09.84) | cartouche | la plus ancienne connue, exemplaire de l'Aconit, sur archive.org (p=278205) |
| SBASIC 2.37 (01.01.85) | cartouche 32 Ko | avec ou sans le jeu Squash ; erreur 64 en tapant des lignes numérotées avec la version Squash (p=270994) |
| SBASIC 2.37 (15.01.85) | cartouche | (p=271038) |
| Squash | dans la cartouche SBASIC | jeu proche de Pong (p=270222) |
| SQFLEX | dans la cartouche SBASIC | FLEX 9 du Squale, 5 544 octets ; la cartouche est organisée comme une disquette de 26 pistes de 10 secteurs (p=271967, p=271979) |
| SQTEL V1R2 et V1R3 | cartouche, ou image disque selon les messages | émulateur Minitel de Didier Cugy, qui en a autorisé la diffusion pour les émulateurs (site Vieux Ordis, 2015). Fichier non trouvé en ligne le 2026-12-28 : ni forum, ni archive.org, ni liste de MAME ; J.-F. Del Nero parle d'une image disque (26/11/2025) (p=270994, p=277056, p=277116) |
| Forth-83 1.10 de Wilson M. Federici | disquette FLEX | adapté au Squale : couleurs, tracés, motifs (p=274667, p=274993) |
| Le compte est bon, Poker | cités par Tilt n° 21 | introuvables (p=111751) |
| LOGO | cartouche | signalée, introuvable (p=152872) |

Aucune cassette d'époque n'est connue (p=105565). Neuf disquettes FLEX appartenant à Olivier Aichelbaum ont été lues ; elles ne sont pas publiques (p=102105).

## Récents

| Nom | Auteur | Notes |
|---|---|---|
| Squale Intro, Technical Demo, Hello World, mosaic | J.-F. Del Nero | cartouches et cassettes ; dépôt Apollo_7_Squale |
| Temps Pourri, Texte étirable, Olipix | l12n (dépôt ecdhe42/Squale) | cartouches de 32 Ko avec sources. Réglés sur MAME : sur la vraie machine, des défauts de durée ont demandé des corrections (p=279869) |
| SQpix, SQPSHOW | Samuel Devulder (__sam__) | convertisseur d'images et cartouches FLEX qui les affichent par `STARTUP.TXT`. ✔ Cinq cartouches essayées, mêmes images avec SQLMON (2026.3) et le moniteur d'origine. Pas de licence indiquée : non diffusé |
| JEU, FRISES, essais d'impression | Dominique | programmes en Forth, joints au fil 16709 |

## SBASIC, essayé dans Phosquale ✔

- Au démarrage, la cartouche demande la date (JJ/MM/AA), puis affiche `PRET`.
- `COLOR` ne suit pas le tableau du manuel, ici comme dans MAME : 0 blanc, 1 jaune, 2 magenta, 3 rouge, 4 cyan, 5 vert, 6 bleu, 7 noir ; 8 à 15, les mêmes en demi-intensité.
- `CSAVE "NOM"` et `CLOAD "NOM"` pour la cassette ; `SAVE` vise la disquette ou la cartouche.
- Version avec Squash : répondre `B` pour programmer, puis taper `NEW`, sinon le programme du menu reste en mémoire et se mélange aux lignes tapées.
- `INCH$(-1)` : sans `BROFF`, l'essai de la touche d'arrêt entre deux lignes avale des touches.
- `SQBASIC.CMD`, extrait de la cartouche, se lance aussi sous SQLDOS (`SQBASIC 0.PROG.BAS`) ; tableaux virtuels justes depuis la 0.60.1. Sans nom de fichier, il boucle sur `ERREUR 50` : non expliqué.
- CASSBRIK, [disquette du Goupil 3](https://retronik.silicium.org/DOCUMENTS/?m&dir=Info/SMT-GOUPIL/Goupil3/ImagesDisquettes) : son `SBASIC.CMD` occupe E000-EBF5, donc la RAM du moniteur du Squale (E600-EFFF), et plante. Le source marche avec SBASIC 2.37 sous SQLDOS, en ajoutant `105 BROFF` et en remplaçant le code 29 par 9 (flèche droite) à la ligne 1150.
- `DRAW` avec une chaîne sans chiffre de couleur remplit l'écran de traits, dans MAME aussi.

## Démos

- Squale Intro, présentée en 2019 par MO5.COM comme la première démo sur la machine, et Technical Demo, toutes deux de J.-F. Del Nero.
- [Flocon de __sam__](https://files.scene.org/view/parties/2025/vccc25/christmas_challenge/sam_squaleapollo7_assemblera09_133b_vc3-2025.zip) pour FLEX, concours VCCC 2025. ✔ Fonctionne : `make run demo`. L'archive contient une cartouche de 64 Ko et la source.

## FLEX

- L'invite de FLEX est `+++`. FLEX occupe CC00-DFFF, avec ses entrées en CD00 (à froid) et CD03 (à chaud) (p=275330).
- Depuis SBASIC : `flex` passe à FLEX, `mon` au moniteur, `G CD00` relance FLEX, `G 0100` relance SBASIC (p=270309).
- **Image connue pour démarrer directement sur un Squale : `OS_FORTH.imd`**, jointe à p=274874 et retrouvée par J.-F. Del Nero (p=274964).
  ✔ Démarre dans Phosquale : le Forth s'ouvre seul, `FLEX` le quitte pour l'invite `+++`. Attendre la fin de l'affichage avant de taper.
- La première image publiée (`system.zip`, p=274663) n'affichait que des « + » : son chargeur en écrit un par secteur lu et cherchait un fichier décalé par des
  secteurs ajoutés en fin de piste 0 (p=274964).
- Géométries rencontrées : piste 0 en simple densité, 10 secteurs par face, puis 16 secteurs par face en double densité, 40 pistes, soit 324 608 octets (p=274704) ;
  ou 35 pistes de 10 secteurs, une face, simple densité (p=276011). Phosquale lit les deux.
- La logithèque du Goupil 3, elle aussi sous FLEX, est à l'étude pour un portage (p=278072) : liste de titres, sans fichier joint. Le moniteur du Squale reprend l'interface de celui
  du Goupil 3 (p=277829), et J.-F. Del Nero dit que beaucoup de logiciels du Goupil tournent ainsi sur le Squale (p=277835) ; tableau comparé des SWI : p=277839, corrigé en p=277840 et p=277849.
- Sources du moniteur V2 et de SQTEL : J.-F. Del Nero les a, sur disquettes. D. Cugy est d'accord pour leur publication, sous une licence CC non commerciale ; rien n'était publié le 14/12/2025 (p=277836).

## Logiciels FLEX d'époque sous SQLDOS

✔ Essayés le 2026-12-31 dans l'émulateur : mêmes touches envoyées à SQLDOS et à FLEX, textes affichés comparés. Un essai court par logiciel, pas toutes ses fonctions. Jamais essayé sur une vraie machine.

**Même résultat qu'avec FLEX**, aux messages du DOS près :

| Sorte | Logiciels |
|---|---|
| Langages | XBASIC (fichiers séquentiels et directs, `+CAT`), BASIC, XPC, Introl C (compiler, relier, lancer), Fortran 77 |
| Assembleurs, mise au point | ASMB, MACE, RELASMB, LLOAD, SLEUTH, DEBUG |
| Pascal | Dynasoft Pascal 1.3 et 1.5 (compiler, lancer, `RUN ESSAI >P` pour imprimer) ; le 1.5 demande `PRINT.SYS`, donc SQLDOS de la 0.43.0 |
| Texte | DynaForm (`DF LETTRE.TXT`, tout va à l'imprimante ; essayé sous SQLDOS seulement ; une ligne de 138 caractères a été coupée) ; Dynastar 2.2, avec une copie saine et un module d'écran pour le Squale, voir plus bas |
| Fichiers et disquettes | CSORT, SORT, SAM, TEST, VALIDATE, FILETEST, EXAMINE, UNDELETE, redirections I et O |
| Jeux | Adventure, Esther |
| Forth | FORTH et FF9 : le démarrage seulement |

**Ne marchent ni avec FLEX, ni avec SQLDOS, dans ces essais** : EDIT, QUICK, des jeux compilés `.BAC`, PASCALC (erreur 21), et le chargement par LLOAD du programme Fortran d'essai. Dyna-C n'a pas pu être jugé (programme d'essai incomplet), ni PL/9 (il attend des touches que l'essai n'envoie pas).

**Dynastar**, éditeur de 1982, © Dynasoft Systems Ltd. Son auteur, Allan G. Jost, a mis dans le domaine public ses programmes 6800 et 6809 d'avant 1990, DynaStar et Dynasoft Pascal nommés, à distribuer librement et sans garantie ([texte](http://www.flexusergroup.com/flexusergroup/fug7.htm)). Le manuel n'y est pas cité, et interdit la copie dans son texte de 1982 : ne pas le distribuer sans y réfléchir.
La disquette `dynstar.dsk` d'Evenson Consulting, datée de 1999, est **abîmée** : `DYNASTAR.SYS` a perdu ses 51 octets `$0A`, sans doute dans une copie en mode texte, et ne marche
sur aucun système. Quatre disquettes de 1982 de [l'archive de Simon Wynn](https://www.simonwynn.com/flex) l'ont intact, dont `DS_DF_FX.DSK` ; `DYNASTAR23.DSK` contient le manuel. Emploi : [mode d'emploi de SQLDOS](../sqldos.md#écrire-avec-dynastar).

**Dynasoft Pascal** et **DynaForm** sont couverts par la même autorisation. Dans l'archive de Simon Wynn : `DYNASOFT_PASCAL.DSK` (1.3), `PASCAL15.DSK` (1.5, avec la source de l'interpréteur), `DS_DF_FX.DSK` (DynaForm). Essai court : un petit programme compilé et lancé, un texte de quatre lignes imprimé. `make dist-atelier` réunit Dynastar, Pascal 1.5 et DynaForm sur une disquette qui démarre (fichiers à mettre dans `roms/dynastar` et `roms/pascal`, sommes dans `dos/atelier/sommes`) ; elle est dans le catalogue Prophet sous le nom `atelier-squale`.

**Différence restante** : sur un fichier abîmé, SQBASIC tourne sans fin avec FLEX ; SQLDOS annonce une erreur.

## Outils

| Outil | Rôle |
|---|---|
| [flextools](https://github.com/Samuel-DEVULDER/flextools) | manipuler les images FLEX |
| [disktools](https://github.com/ogdenpm/disktools) | convertir les images .imd |
| [HxCFloppyEmulator](https://hxc2001.com/) | convertir les images de disquette |
| [f9dasm](https://github.com/Arakula/f9dasm) | désassembler le 6809 et les fichiers FLEX |
| [ESCParser](https://github.com/Samuel-DEVULDER/ESCParser_FX80/) | convertir une impression FX-80 en PDF |

## Autres émulateurs

- **MAME**, pilote `squale` : le plus complet. Durées de l'EF9365 non émulées (p=279823). Écrit dans les images .mfm et .mfi, pas dans les .imd (p=276852).
- **dcsquale** (Daniel Coulom, Windows) : repris en 2025, versions jointes à p=274798 et p=276581. Ni disquette ni cassette (p=275179).

## Catalogue annoncé par Apollo 7

Fiche commerciale reproduite par Vieux Ordis (page 5). Annoncer n'est pas sortir : seuls SBASIC, un Forth et SQTEL (« Minitel ») sont attestés par ailleurs.

- **Langages** : SBASIC et Logo, en cartouche ou cassette, « disquette » ajouté à la main ; assembleur et éditeur ; Forth et Lisp, ajoutés à la main.
- **Applications**, sur les trois supports : traitement de texte, ARI Volume 3 D, ARI Color, gestion de fichiers, agenda, Minitel.
- **Arcade**, cartouche et cassette : Apocalypse, Space Force, Shark, Sub Marine, Car Crash, Exocet, Fantome, Space Crash, Ricer, Star Shoot, Olympiade, Tennis, Astéroïde, Mad Max, Titanic, Panique, Alunissage.
- **Éducatifs** : Othello, Pendu, Tour de Babel, Échecs. **Aventure** : Calixto, Sanctum, Sagor, Requin, Sous marin, Mordorak.
- **Hatier** : orthographe, économie, allemand, sciences physiques, maths appliquées à la physique, chimie, exercices de bac.
