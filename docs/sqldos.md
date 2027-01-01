# SQLDOS, mode d'emploi

SQLDOS range des fichiers sur des disquettes : des textes, des programmes, des jeux. Il est compatible avec FLEX, le système d'époque.

## Commencer

```sh
make travail      # SQLDOS, avec une disquette à soi dans le lecteur 1 (disquettes/travail.imd, créée la première fois)
```

À la question de la date, taper par exemple `28/12/26`, ou seulement Ret. SQLDOS attend un ordre après `+++` ; chaque ordre se termine par Ret.
Le lecteur **0** contient SQLDOS et les programmes, le lecteur **1** la disquette à soi. Un nom de fichier s'écrit `1.LETTRE.TXT` : lecteur, nom de 8 lettres au plus, sorte de fichier.
Les disquettes sont enregistrées sur le PC quand on **quitte Phosquale** (F10). Dans le menu F1, « Protéger les disquettes » doit être sur non.

## Ordres courants

| Pour | Taper |
|---|---|
| voir les fichiers | `CAT 0` ou `CAT 1` |
| écrire un texte | `BUILD 1.LETTRE`, puis les lignes ; `#` seul sur une ligne termine |
| lire un texte | `LIST 1.LETTRE` |
| copier un fichier sur l'autre disquette | `COPY LISEZMOI.TXT,1` |
| copier sous un autre nom | `COPY 1.LETTRE.TXT,1.DOUBLE.TXT` |
| copier toute une disquette | `COPY 0,1` |
| changer un nom | `RENAME 1.LETTRE.TXT,COURRIER` |
| effacer | `DELETE 1.LETTRE.TXT`, puis la touche O pour oui |
| lancer un programme | son nom, par exemple `XBASIC` |
| l'aide-mémoire complet | `LIST LISEZMOI` |

À une question (O/N), appuyer sur **O seulement, sans Ret**.

Dans XBASIC : `SAVE "1.PROG"` enregistre le programme sur sa disquette, `LOAD "1.PROG"` le reprend, `FLEX` revient à SQLDOS.

## Écrire avec Dynastar

Dynastar 2.2 est un éditeur plein écran de 1982, en anglais. Le catalogue Prophet en a une disquette prête, `dynastar.imd` (`make dist-dynastar`), qui marche avec un seul lecteur. Pour la faire soi-même, mettre `DS.CMD`, `DYNASTAR.SYS` et `INTERP15.SYS`, extraits d'une [copie saine](squale/logiciels.md#logiciels-flex-dépoque-sous-sqldos), dans `roms/dynastar`, puis :

```sh
make dynastar     # SQLDOS et Dynastar, avec disquettes/travail.imd dans le lecteur 1
```

1. `ASN,W=1`, puis `DS LETTRE.TXT`. Attendre la règle `!----!`, une vingtaine de secondes, avant d'écrire.
2. **Ctrl+N** ouvre le menu : `X` enregistre et quitte, `E` revient au texte, `H` montre ou cache l'aide, faite pour 64 colonnes et mal coupée à 40.
3. « Can't open scratch file » : un brouillon reste d'une séance interrompue. Échap, quitter, puis garder ce texte par `RENAME 1.SCRATCH.TXT,REPRISE`, ou l'effacer par `DELETE 1.SCRATCH.TXT`.

## La disquette « atelier »

Le catalogue Prophet a aussi `atelier.imd` (`make dist-atelier`) : Dynastar, le compilateur Dynasoft Pascal 1.5 et DynaForm, qui met en page et imprime. `LIST ATELIER` y donne le résumé des commandes.

## Imprimer

`PRINT.SYS`, sur la disquette système, est le pilote de l'imprimante. Les programmes FLEX qui impriment le chargent seuls ; les commandes de SQLDOS n'impriment pas. Avec Phosquale, choisir l'imprimante dans le menu F1 ou par `--printer FICHIER` ; sans imprimante, un programme qui imprime attend.

## N:, le disque du réseau

`NET` branche un lecteur de plus, **N:**, dont la disquette est sur un serveur : par défaut, le catalogue Prophet, avec SQLBASIC, Dynastar, Dynasoft Pascal et DynaForm. Il faut la carte Wi-Fi : `--wifi`, ou le menu F1 ; la version pour navigateur l'a toujours.

| Pour | Taper |
|---|---|
| brancher N: | `NET`, ou **F1, « Disque N: du réseau », Entrée**, qui branche aussi la carte |
| voir ses fichiers, son aide | `CAT N:`, `LIST N:LISEZMOI` |
| copier un programme | `COPY N:SQLBASIC.CMD,0` |
| tout copier sur le lecteur 1 | `COPY N:,1` |
| lancer sans copier | `N:SQLBASIC` |
| débrancher | `NET OFF`, ou la même ligne du menu |

La ligne du menu ne marche qu'à l'invite `+++` ; ailleurs, elle le dit et ne tape rien.

- **Lecture seule.** Rien ne part vers le serveur, sauf les demandes de lecture. La liaison n'est pas chiffrée.
- N: est le lecteur 3 : `CAT 3` convient aussi. Il est débranché au redémarrage.
- Les programmes en plusieurs fichiers, comme Dynastar ou Pascal, cherchent les autres sur le lecteur des commandes : les copier d'abord.
- « SERVEUR INJOIGNABLE » : réseau absent, ou mauvaise adresse. « PAS D'IMAGE DE DISQUETTE » : le serveur répond, mais pas avec une disquette.
- **Ses propres disquettes** : `make serveur` prête celles de `disquettes/` (ou `DOSSIER=...`) et montre les lignes à taper, par exemple `NET 127.0.0.1:8090/travail.imd`. Lecture seule, ce PC seulement ; `python3 tools/serveur.py DOSSIER --reseau` les ouvre aux autres machines du réseau, sans mot de passe.
- **Sans NET** : F1, « Disquette 2 », « Disquette de Prophet, par Internet » télécharge la même disquette et la met dans le lecteur : `CAT 1`. La copie reste dans `disquettes/prophet.imd` et sert sans réseau ; elle est protégée.
- **Un autre serveur** : `NET hôte[:port]/chemin/image.dsk`, sur une ligne à part ; hôte et port 37 caractères, chemin 43 au plus. Le serveur doit accepter les demandes partielles (`Range`). L'image se fait avec `build/dos/disque brut image.imd image.dsk`.
- Dans un navigateur, seul le site de la page est joignable.

## Préparer une disquette neuve

**FORMAT efface tout ce que contient la disquette.** Il refuse celle d'où vient la commande.

1. `FORMAT 1,NOM`, puis O, sans Ret.
2. Taper `FORMAT` en entier, puis Ret. Toute autre réponse abandonne. Compter deux minutes.
3. Pour qu'elle démarre seule : `COPY 0,1`, puis `LINK 1.SQLDOS`.

## Après une coupure

`RECUP 1` contrôle la disquette du lecteur 1, ce qui prend d'une demi-minute à trois minutes, puis demande s'il faut rendre libre la place perdue : O, sans Ret. Les fichiers ne sont pas touchés.
S'il répond « FICHIER ABIME », il ne change rien : copier les bons fichiers sur une autre disquette.
RECUP emploie la mémoire des programmes : enregistrer d'abord un programme en cours.

## Limites connues

- Essayé dans l'émulateur seulement, avec le moniteur libre et celui d'origine ; **jamais sur un vrai Squale**.
- Une coupure de courant pendant une écriture peut perdre un peu de place, que `RECUP` rend, ou le fichier en cours. Les autres fichiers sont restés intacts dans les 149 coupures essayées.
- Avec le moniteur d'origine, le démarrage prend environ quatre secondes de plus. Copier une centaine de secteurs prend une bonne minute.
- Un fichier qu'un programme agrandissait au moment d'une coupure peut être signalé « FICHIER ABIME » par `RECUP` : son ancien contenu se lit encore, le copier.
- Les programmes d'époque essayés, et ceux qui ne marchent pas : [liste](squale/logiciels.md#logiciels-flex-dépoque-sous-sqldos).
- FORMAT, si la première piste après le répertoire est abîmée, peut laisser une disquette utilisable que l'outil de contrôle déclare pourtant mauvaise.

Détails techniques : [`dos/SPEC.md`](../dos/SPEC.md) et [`dos/JOURNAL.md`](../dos/JOURNAL.md).

## Disquettes faites avec SQDOS

SQDOS est l'ancien nom de SQLDOS. Ses disquettes marchent toujours et n'ont pas à être refaites. Le fichier du système s'y appelle encore `SQDOS.SYS` : taper `LINK 1.SQDOS` pour elles.
